#!/usr/bin/env python3
"""Bake an animation FBX's pose into Unity-space bone local TRS.

The reference Unity scene plays tachi_pose06 on the character; the head/neck
junction is artist-tuned for that stance, so the exporter bakes the pose into
the .go skeleton (bindposes stay anchored to the raw bind skeleton, which is
what makes rest-pose skinning reproduce the mesh).

Chain per bone:
  posed world (Blender) --A (fitted change of basis)--> posed world (Unity)
  local = inv(world(parent)) @ world(bone)   [parent from the raw prefab tree]

A is fitted from the animation FBX's REST bone positions to the raw prefab
bone worlds, so no assumptions about the file's axis conventions are needed.

Usage: python3 solve_pose.py          # writes reference/pose_locals.json
"""

import json
import os
import sys

import umath
import ref_common

HERE = os.path.dirname(os.path.abspath(__file__))
POSE_DUMP = os.path.join(HERE, "dump", "tachi_pose06.pose.json")
OUT = os.path.join(HERE, "reference", "pose_locals.json")


def decompose(m):
    """4x4 TRS -> (pos, quat xyzw, scale). Rotation via Shepperd's method."""
    pos = [m[0][3], m[1][3], m[2][3]]
    import math
    sx = math.sqrt(m[0][0] ** 2 + m[1][0] ** 2 + m[2][0] ** 2)
    sy = math.sqrt(m[0][1] ** 2 + m[1][1] ** 2 + m[2][1] ** 2)
    sz = math.sqrt(m[0][2] ** 2 + m[1][2] ** 2 + m[2][2] ** 2)
    r = [[m[i][j] / (sx, sy, sz)[j] for j in range(3)] for i in range(3)]
    tr = r[0][0] + r[1][1] + r[2][2]
    if tr > 0:
        s = math.sqrt(tr + 1.0) * 2
        qw, qx, qy, qz = 0.25 * s, (r[2][1] - r[1][2]) / s, (r[0][2] - r[2][0]) / s, (r[1][0] - r[0][1]) / s
    elif r[0][0] > r[1][1] and r[0][0] > r[2][2]:
        s = math.sqrt(1.0 + r[0][0] - r[1][1] - r[2][2]) * 2
        qw, qx, qy, qz = (r[2][1] - r[1][2]) / s, 0.25 * s, (r[0][1] + r[1][0]) / s, (r[0][2] + r[2][0]) / s
    elif r[1][1] > r[2][2]:
        s = math.sqrt(1.0 + r[1][1] - r[0][0] - r[2][2]) * 2
        qw, qx, qy, qz = (r[0][2] - r[2][0]) / s, (r[0][1] + r[1][0]) / s, 0.25 * s, (r[1][2] + r[2][1]) / s
    else:
        s = math.sqrt(1.0 + r[2][2] - r[0][0] - r[1][1]) * 2
        qw, qx, qy, qz = (r[1][0] - r[0][1]) / s, (r[0][2] + r[2][0]) / s, (r[1][2] + r[2][1]) / s, 0.25 * s
    return pos, [qx, qy, qz, qw], [sx, sy, sz]


def main():
    dump = json.load(open(os.path.join(HERE, "dump", "tachi_direct.json")))
    ref = ref_common.load_raw_ref("body")

    # unity raw bone worlds + parents
    worlds = {}
    parents = {}
    node_scales = {}
    def walk(node, parent_m, parent_name):
        m = umath.mat_mul(parent_m, umath.trs(node["pos"], node["rot"], node["scale"]))
        worlds[node["name"]] = m
        parents[node["name"]] = parent_name
        node_scales[node["name"]] = node["scale"]
        for c in node["children"]:
            walk(c, m, node["name"])
    walk(ref["root"], umath.identity(), "")

    # fit A: animation rest positions (Blender world) -> unity bone worlds
    pairs = sorted(set(dump["rest"]) & set(worlds))
    bp = []
    up = []
    for n in pairs:
        bp.append([dump["rest"][n][i][3] for i in range(3)])
        up.append(umath.transform_point(worlds[n], [0, 0, 0]))
    fit = umath.solve_axis(bp, up)
    print("pose axis fit: scale=%g det=%+d rms=%.6g pairs=%d"
          % (fit["scale"], fit["det"], fit["rms"], fit["pairs"]))
    # pose delta in Blender space mapped into the Unity regime:
    #   delta_u = A @ pose_b @ inv(rest_b) @ inv(A)
    #   posed_world_u = delta_u @ rest_world_u        (YAML tree regime: Root_F
    #   scale 100 and 1/100-unit bone locals are preserved automatically)
    A = umath.axis_matrix4(fit["C"], fit["scale"], fit["translate"])
    Ainv = umath.mat_inverse(A)

    posed_world = {}
    for name, rows in dump["pose"].items():
        if name not in worlds or name not in dump["rest"]:
            continue
        delta_b = umath.mat_mul(rows, umath.mat_inverse(dump["rest"][name]))
        delta_u = umath.mat_mul(A, umath.mat_mul(delta_b, Ainv))
        posed_world[name] = umath.mat_mul(delta_u, worlds[name])

    posed_locals = {}
    for name, w_u in posed_world.items():
        parent = parents.get(name)
        if parent in posed_world:
            pw_u = posed_world[parent]
        elif parent in worlds:
            pw_u = worlds[parent]
        else:
            pw_u = umath.identity()
        local = umath.mat_mul(umath.mat_inverse(pw_u), w_u)
        pos, rot, scale = decompose(local)
        # keep the prefab's local scale: the pose is rotation/translation only;
        # decomposed scale picks up axis-basis artifacts (e.g. cf_J_Root 0.01,
        # which would shrink the whole chain a hundredfold)
        node_scale = node_scales.get(name)
        if node_scale is not None:
            scale = node_scale
        posed_locals[name] = {"pos": pos, "rot": rot, "scale": scale}

    with open(OUT, "w", encoding="utf-8") as f:
        json.dump({"frame": 0, "bones": posed_locals}, f)
    print("posed locals for %d bones -> %s" % (len(posed_locals), os.path.basename(OUT)))


if __name__ == "__main__":
    main()
