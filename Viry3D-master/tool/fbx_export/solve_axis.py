#!/usr/bin/env python3
"""Solve the Blender->Unity axis conversion per FBX, against the prefab-YAML
ground-truth skeleton.

Pairs bones by name (FBX dump bone world positions vs YAML node tree world
positions), fits (signed permutation C, uniform scale s, translation t) by
brute force over all 48 signed permutations x candidate scales. The residual
IS the correctness proof: a good fit means geometry converted with (C, s, t)
will land exactly on the Unity skeleton.

Usage: python3 solve_axis.py <model> [<model> ...]   e.g. body head
Reads:  reference/<model>.json, dump/<model>.json
Writes: reference/<model>.axis.json
"""

import json
import os
import sys

import umath

HERE = os.path.dirname(os.path.abspath(__file__))


def load_json(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def solve_mesh_fix(dump, min_verts=30):
    """Solve the rigid correction X (Blender world space) that puts the mesh
    back onto the skeleton. UE-exported FBX files carry a bind-time mesh
    transform that differs from the mesh object's current transform; the
    per-bone vertex centroids vs bone heads reveal the difference exactly.

    Returns (X as 3x3, translation, stats) or None when underdetermined.
    """
    arm = dump["armatures"][0]
    aw = arm["world"]
    head_world = {b["name"]: umath.mat_vec_mul(aw, b["head_local"] + [1.0])[:3]
                  for b in arm["bones"]}

    mesh = dump["meshes"][0]
    mw = mesh["world"]
    pos = mesh["positions"]
    weights = mesh["weights"]

    sums = {}   # bone -> [sx, sy, sz, wsum, count]
    for i in range(mesh["vertex_count"]):
        p = umath.mat_vec_mul(mw, pos[i * 3: i * 3 + 3] + [1.0])[:3]
        for gname, w in weights[i]:
            if gname not in head_world:
                continue
            s = sums.setdefault(gname, [0.0, 0.0, 0.0, 0.0, 0])
            s[0] += p[0] * w
            s[1] += p[1] * w
            s[2] += p[2] * w
            s[3] += w
            s[4] += 1

    bones = []
    cents = []
    for bname, s in sums.items():
        if s[4] < min_verts or s[3] <= 0:
            continue
        bones.append(bname)
        cents.append([s[0] / s[3], s[1] / s[3], s[2] / s[3]])
    if len(bones) < 3:
        return None

    pts = [head_world[b] for b in bones]
    result = umath.solve_axis(cents, pts, scales=(1.0,))
    return result["C"], result["translate"], {
        "bones_used": len(bones), "rms": result["rms"], "worst": result["worst"],
        "det": result["det"],
    }


def solve_mesh_direct(dump, unity_pos):
    """Direct mesh-local -> unity-prefab-space fit.

    For every mesh vertex, its rest-pose position must equal the weight-blended
    sum of its bones' unity world positions (bind == rest for these assets).
    Fitting (signed permutation, scale, translation) over thousands of vertices
    is far more robust than the bone-centroid fit (solve_mesh_fix), which
    mis-rotated garments with few bones (top/bot ended up turned 90 deg).

    Requires dump bone-group names to exist in unity_pos. Returns the same
    dict shape as umath.solve_axis.
    """
    mesh = dump["meshes"][0]
    pos = mesh["positions"]
    weights = mesh["weights"]
    n = mesh["vertex_count"]

    pts = []
    tgts = []
    for i in range(n):
        acc = [0.0, 0.0, 0.0]
        wsum = 0.0
        for gname, w in weights[i]:
            up = unity_pos.get(gname)
            if up is None:
                continue
            for j in range(3):
                acc[j] += w * up[j]
            wsum += w
        if wsum <= 0:
            continue
        pts.append(pos[i * 3: i * 3 + 3])
        tgts.append([c / wsum for c in acc])
    if len(pts) < 10:
        return None
    result = umath.solve_axis(pts, tgts, scales=(0.01, 0.1, 1.0, 10.0, 100.0))
    n = len(pts)
    result["centroid_points"] = [sum(p[i] for p in pts) / n for i in range(3)]
    result["centroid_targets"] = [sum(p[i] for p in tgts) / n for i in range(3)]
    return result


def solve_model(name):
    import ref_common
    # The bone fit goes against the RAW prefab tree: that is the skeleton pose
    # the FBX actually carries. Scene overrides are applied separately by the
    # exporter via ref_common.override_delta.
    ref = ref_common.load_raw_ref(name)
    dump = load_json(ref_common.dump_path_for(ref))

    worlds = umath.node_world_matrices(ref["root"])  # name -> (mat, path)
    unity_pos = {n: umath.mat_vec_mul(m, [0, 0, 0, 1])[:3] for n, (m, _p) in worlds.items()}

    blender_pos = {}
    for arm in dump["armatures"]:
        aw = arm["world"]
        for b in arm["bones"]:
            p = umath.mat_vec_mul(aw, b["head_local"] + [1.0])
            blender_pos[b["name"]] = p[:3]

    pairs = sorted(set(blender_pos) & set(unity_pos))
    missing_in_dump = sorted(set(unity_pos) - set(blender_pos))
    if len(pairs) < 3:
        raise RuntimeError("%s: only %d bone name pairs; cannot solve" % (name, len(pairs)))

    bp = [blender_pos[n] for n in pairs]
    up = [unity_pos[n] for n in pairs]
    result = umath.solve_axis(bp, up)

    # per-bone worst offenders for the report
    C, s, t = result["C"], result["scale"], result["translate"]
    M = umath.axis_matrix4(C, s, t)
    offenders = []
    for n in pairs:
        d = [a - b for a, b in zip(umath.transform_point(M, blender_pos[n]), unity_pos[n])]
        err = max(abs(c) for c in d)
        if err > max(1e-4, result["rms"] * 3):
            offenders.append((n, err))
    offenders.sort(key=lambda x: -x[1])

    out = {
        "model": name,
        "C": C, "scale": s, "translate": t, "det": result["det"],
        "rms": result["rms"], "worst": result["worst"], "pairs": result["pairs"],
        "bones_missing_in_fbx": missing_in_dump,
    }
    out_path = os.path.join(HERE, "reference", name + ".axis.json")

    # mesh-local -> unity direct fit: per-vertex targets are the weight-blended
    # unity bone positions; thousands of points, exact. Only the BODY fit is
    # trusted as the shared mesh map (10k verts, 104 bones): all FBX files come
    # from the same UE export batch, so one conversion applies to every model;
    # per-garment fits are unstable (top/bot have too few bones and mis-fit).
    direct = solve_mesh_direct(dump, unity_pos)
    if direct is None:
        raise RuntimeError("%s: mesh direct solve failed (too few points)" % name)
    out["mesh_direct"] = direct
    print("         mesh_direct: scale=%-5g det=%+d rms=%.6g worst=%.6g (%d verts)  C rows: %s"
          % (direct["scale"], direct["det"], direct["rms"], direct["worst"],
             direct["pairs"], direct["C"]))
    if name == "body":
        shared_path = os.path.join(HERE, "reference", "mesh_map.json")
        with open(shared_path, "w", encoding="utf-8") as f:
            json.dump(direct, f, indent=1)
        print("         -> shared mesh map written (reference/mesh_map.json)")

    # Rotation/scale are shared across the FBX batch (fitted on the body, the
    # most stable), but the translation is per-model: it absorbs each model's
    # authored mesh-vs-skeleton offset (flesh bias). A shared translation
    # misplaced head/shoes/hair by 1-9cm (visible as the neck seam).
    shared = load_json(os.path.join(HERE, "reference", "mesh_map.json"))
    Cs, ss = shared["C"], shared["scale"]
    cb = direct["centroid_points"]
    cu = direct["centroid_targets"]
    mt = [cu[i] - ss * sum(Cs[i][k] * cb[k] for k in range(3)) for i in range(3)]
    out["mesh_translate"] = mt
    print("         mesh_translate (shared rot): %s" % [round(c, 4) for c in mt])

    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(out, f, indent=1)

    print("%-8s pairs=%3d  scale=%-5g det=%+d  rms=%.6g  worst=%.6g  -> %s"
          % (name, result["pairs"], s, result["det"], result["rms"],
             result["worst"], os.path.basename(out_path)))
    print("         C rows: %s" % C)
    if missing_in_dump:
        print("         bones in YAML but not FBX (%d): %s"
              % (len(missing_in_dump), ", ".join(missing_in_dump[:8])))
    if offenders[:5]:
        print("         worst bones: %s" % ", ".join("%s(%.4g)" % o for o in offenders[:5]))
    return out


def main():
    names = sys.argv[1:] or ["body", "head"]
    bad = 0
    for n in names:
        r = solve_model(n)
        # tolerance: YAML is in cm for rigs (Root_F scale 100) so allow 0.05 units rms
        if r["rms"] > 5e-2:
            print("!! %s: residual too large, axis solve NOT trustworthy" % n)
            bad += 1
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
