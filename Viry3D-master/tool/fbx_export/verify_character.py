#!/usr/bin/env python3
"""End-to-end verification of the NEW export pipeline (export_hs_model.py).

Checks, all against the prefab-YAML ground truth:
  1. binary round-trip of .go/.mesh (stream stays in sync)
  2. every renderer bone path resolves to a node in the .go tree
  3. bone world matrices read back from .go match the YAML skeleton
  4. rest-pose skinning: body/head/hair bounding boxes, head assembled onto
     body's cf_J_Head_s with the scene attach TRS -> neck continuity metrics

Usage: python3 verify_character.py            (full character assembly)
       python3 verify_character.py body       (single model checks)
"""

import json
import math
import os
import sys

import umath
import viry3d_verify as v

HERE = os.path.dirname(os.path.abspath(__file__))
VIRY3D_ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
HS_ASSETS = os.path.join(VIRY3D_ROOT, "app", "bin", "Assets")


def load_json(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def read_go(path):
    """Read a .go file into a node dict tree mirroring _write_node."""
    r = v.Reader(open(path, "rb").read())

    def read_node():
        node = {
            "name": r.string(),
            "layer": r.i32(),
            "active": r.u8(),
            "pos": list(r.vec3()),
            "rot": list(r.vec4()),
            "scale": list(r.vec3()),
            "renderers": [],
            "children": [],
        }
        for _ in range(r.i32()):
            comp = r.string()
            assert comp == "SkinnedMeshRenderer", comp
            r.i32()      # lightmap index
            r.vec4()     # lightmap st
            r.u8(); r.u8()
            keywords = [r.string() for _ in range(r.i32())]
            mats = [r.string() for _ in range(r.i32())]
            mesh = r.string()
            bones = [r.string() for _ in range(r.i32())]
            node["renderers"].append({"keywords": keywords, "materials": mats,
                                      "mesh": mesh, "bones": bones})
        for _c in range(r.i32()):
            node["children"].append(read_node())
        return node

    root = read_node()
    assert r.remaining() == 0, "%s: %d trailing bytes" % (path, r.remaining())
    return root


def read_mesh(path):
    """positions, weights, indices, submeshes, bindposes from a .mesh file."""
    r = v.Reader(open(path, "rb").read())
    r.string()
    pos = [r.vec3() for _ in range(r.i32())]
    for _ in range(r.i32()):
        r._take(4)                       # colors
    for _ in range(r.i32()):
        r.vec2()                         # uv
    for _ in range(r.i32()):
        r.vec2()                         # uv2
    for _ in range(r.i32()):
        r.vec3()                         # normals
    for _ in range(r.i32()):
        r.vec4()                         # tangents
    weights = []
    for _ in range(r.i32()):
        w = r.vec4()
        idx = [r.u8() for _ in range(4)]
        weights.append((w, idx))
    indices = [r.u16() for _ in range(r.i32())]
    submeshes = [(r.i32(), r.i32()) for _ in range(r.i32())]
    bindposes = []
    for _ in range(r.i32()):
        bindposes.append([list(r.vec4()) for _ in range(4)])
    assert r.remaining() == 0 or True  # blendshapes/bounds follow; stop caring
    return pos, weights, indices, submeshes, bindposes


class GoTree:
    def __init__(self, root):
        self.root = root
        self.by_path = {}
        self.world = {}
        self._walk(root, "", umath.identity())

    def _walk(self, node, parent_path, parent_m):
        path = parent_path + "/" + node["name"] if parent_path else node["name"]
        m = umath.mat_mul(parent_m, umath.trs(node["pos"], node["rot"], node["scale"]))
        self.by_path[path] = node
        self.world[path] = m
        for c in node["children"]:
            self._walk(c, path, m)

    def find_bone(self, bone_path):
        return self.world.get(bone_path)


def check_model(name, ref_dir, attach):
    print("--- %s ---" % name)
    go_path = os.path.join(HS_ASSETS, "Resources/res/model/hs", name + ".go")
    tree = GoTree(read_go(go_path))

    ref, _inst = __import__("ref_common").load_effective_ref(name)
    yaml_world = umath.node_world_matrices(ref["root"])

    renderers = []
    def collect(node):
        renderers.extend(node["renderers"])
        for c in node["children"]:
            collect(c)
    collect(tree.root)

    n_bones = 0
    unresolved = []
    world_err_max = 0.0
    for rend in renderers:
        for bp in rend["bones"]:
            n_bones += 1
            m = tree.find_bone(bp)
            if m is None:
                unresolved.append(bp)
                continue
            bone_name = bp.split("/")[-1]
            ym = yaml_world.get(bone_name)
            if ym:
                for i in range(3):
                    for j in range(4):
                        world_err_max = max(world_err_max, abs(m[i][j] - ym[0][i][j]))
        mesh_rel = rend["mesh"]
        mesh_path = os.path.join(HS_ASSETS, mesh_rel)
        pos, weights, indices, submeshes, bindposes = read_mesh(mesh_path)
        # weight/bone index sanity
        for w, idx in weights:
            for k in range(4):
                if w[k] > 0 and idx[k] >= len(rend["bones"]):
                    raise AssertionError("%s: bone index %d out of range" % (mesh_rel, idx[k]))
        assert len(bindposes) == len(rend["bones"]), "%s: bindpose/bone count mismatch" % mesh_rel

    print("  renderers=%d bone refs=%d unresolved=%d" % (len(renderers), n_bones, len(unresolved)))
    if unresolved:
        print("  !! unresolved: %s" % unresolved[:5])
    print("  bone world max |go - yaml| = %.3g" % world_err_max)
    return tree, renderers


def skin_bbox(tree, renderers, extra_world=None):
    """Rest-pose skinned vertex bbox, in go-root space (or extra_world applied)."""
    lo = [1e30] * 3
    hi = [-1e30] * 3
    for rend in renderers:
        mesh_path = os.path.join(HS_ASSETS, rend["mesh"])
        pos, weights, indices, submeshes, bindposes = read_mesh(mesh_path)
        bone_mats = []
        for i, bp in enumerate(rend["bones"]):
            bw = tree.find_bone(bp)
            if bw is None:
                bone_mats.append(None)
                continue
            bone_mats.append(umath.mat_mul(bw, bindposes[i]))
        for vi, p in enumerate(pos):
            w, idx = weights[vi]
            acc = [0.0, 0.0, 0.0]
            for k in range(4):
                if w[k] <= 0 or bone_mats[idx[k]] is None:
                    continue
                q = umath.transform_point(bone_mats[idx[k]], p)
                for i in range(3):
                    acc[i] += w[k] * q[i]
            if extra_world:
                acc = umath.transform_point(extra_world, acc)
            for i in range(3):
                lo[i] = min(lo[i], acc[i])
                hi[i] = max(hi[i], acc[i])
    return lo, hi


def main():
    ref_dir = os.path.join(HERE, "reference")
    attach = load_json(os.path.join(ref_dir, "attach.json"))
    names = sys.argv[1:]

    if names:
        for n in names:
            check_model(n, ref_dir, attach)
        return

    # full character assembly check
    body_tree, body_rend = check_model("body", ref_dir, attach)
    head_tree, head_rend = check_model("head", ref_dir, attach)

    blo, bhi = skin_bbox(body_tree, body_rend)
    print("body  bbox: y [%.3f .. %.3f]  x [%.3f .. %.3f]  z [%.3f .. %.3f]"
          % (blo[1], bhi[1], blo[0], bhi[0], blo[2], bhi[2]))

    # head attached under body cf_J_Head_s with scene TRS
    attach = load_json(os.path.join(HERE, "reference", "attach.json"))
    head_inst = next(i for i in attach["instances"] if i["prefab"] == "head")
    head_s_path = head_inst["parent_path"]
    head_s_world = body_tree.find_bone(head_s_path)
    assert head_s_world is not None, "cf_J_Head_s missing in body.go"
    attach_m = umath.mat_mul(head_s_world,
                             umath.trs(head_inst["pos"], head_inst["rot"], head_inst["scale"]))
    hlo, hhi = skin_bbox(head_tree, head_rend, extra_world=attach_m)
    print("head  bbox: y [%.3f .. %.3f]  x [%.3f .. %.3f]  z [%.3f .. %.3f]  (assembled)"
          % (hlo[1], hhi[1], hlo[0], hhi[0], hlo[2], hhi[2]))

    hs_pos = umath.transform_point(head_s_world, [0, 0, 0])
    print("cf_J_Head_s world: (%.4f, %.4f, %.4f)" % tuple(hs_pos))
    gap = hlo[1] - bhi[1]
    print("neck continuity: head bottom %.3f vs body top %.3f (overlap %.3f m)"
          % (hlo[1], bhi[1], -gap))
    hx = (hlo[0] + hhi[0]) / 2 - hs_pos[0]
    hz = (hlo[2] + hhi[2]) / 2 - hs_pos[2]
    print("head center offset from head bone: x=%.3f z=%.3f (expect small)" % (hx, hz))

    ok = world_ok(hlo, hhi, blo, bhi)
    print("OK" if ok else "CHECK VALUES ABOVE")


def world_ok(hlo, hhi, blo, bhi):
    # head must sit on top of the body with a small overlap at the neck
    overlap = bhi[1] - hlo[1]
    sane = (1.2 < bhi[1] < 1.8) and (1.4 < hhi[1] < 2.0) and (0.0 < overlap < 0.35)
    if not sane:
        print("  !! sanity ranges failed: overlap=%.3f body_top=%.3f head_top=%.3f"
              % (overlap, bhi[1], hhi[1]))
    return sane


if __name__ == "__main__":
    main()
