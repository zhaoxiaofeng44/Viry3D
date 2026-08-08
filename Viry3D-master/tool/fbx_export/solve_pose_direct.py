#!/usr/bin/env python3
"""Independent pose extraction straight from tachi_pose06.fbx animation curves
(no Blender involved), to validate the Blender-derived pose bake.

For every bone Model: local TRS at frame 0 from AnimationCurveNodes
(Lcl Translation / Lcl Rotation / Lcl Scaling), composed up the Model
hierarchy with PreRotation. Prints world positions of key bones for direct
comparison with solve_pose.py's output.
"""

import json
import math
import os
import sys

import umath
from fbx_bind_parse import parse_fbx, find_all, child, euler_xyz_to_mat

HERE = os.path.dirname(os.path.abspath(__file__))
FBX = os.path.abspath(os.path.join(HERE, "..", "..", "..", "HoneySelect",
                                   "Assets", "Cosmetic", "Animation", "tachi_pose06.fbx"))


def compose_local(t, r, s, pre):
    """FBX local matrix: T @ Rpre @ R @ S (euler degrees XYZ)."""
    rot = euler_xyz_to_mat(*r)
    rot_pre = euler_xyz_to_mat(*pre)
    def m3(a, b):
        return [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
    rl = m3(rot_pre, rot)
    m = umath.identity()
    for i in range(3):
        for j in range(3):
            m[i][j] = rl[i][j] * s[j]
        m[i][3] = t[i]
    return m


def main():
    top = parse_fbx(FBX)
    objects = next(n for n in top if n.name == "Objects")
    conns = next(n for n in top if n.name == "Connections")

    # models: id -> name, and local defaults from Properties70
    model_name = {}
    model_defaults = {}   # id -> {prop: (t or r or s values)}
    model_parent = {}
    for n in find_all(objects.children, "Model"):
        nid = n.props[0]
        name = n.props[1].decode("utf-8", "replace").split("\x00")[0]
        model_name[nid] = name
        props = {"T": [0.0, 0.0, 0.0], "R": [0.0, 0.0, 0.0], "S": [1.0, 1.0, 1.0], "PRE": [0.0, 0.0, 0.0]}
        p70 = child(n, "Properties70")
        if p70:
            for p in p70.children:
                pname = p.props[0].decode()
                vals = [float(v) for v in p.props[4:7]]
                if pname == "Lcl Translation":
                    props["T"] = vals
                elif pname == "Lcl Rotation":
                    props["R"] = vals
                elif pname == "Lcl Scaling":
                    props["S"] = vals
                elif pname == "PreRotation":
                    props["PRE"] = vals
        model_defaults[nid] = props

    # model hierarchy: C "OO" (child -> parent)
    for c in find_all(conns.children, "C"):
        if len(c.props) >= 3 and c.props[0] == b"OO":
            src, dst = c.props[1], c.props[2]
            if src in model_name and (dst in model_name or dst == 0):
                model_parent[src] = dst

    # curves: curve id -> values at frame 0 (first key)
    curve_value = {}
    for cv in find_all(objects.children, "AnimationCurve"):
        cid = cv.props[0]
        kv = child(cv, "KeyValueFloat")
        if kv is not None and len(kv.props[0]) > 0:
            curve_value[cid] = float(kv.props[0][0])

    # curve nodes: id -> (channel kind, axis values)
    cn_channel = {}   # cn id -> ("T"|"R"|"S", [x,y,z])
    for cn in find_all(objects.children, "AnimationCurveNode"):
        cid = cn.props[0]
        p70 = child(cn, "Properties70")
        vals = {"d|X": 0.0, "d|Y": 0.0, "d|Z": 0.0}
        if p70:
            for p in p70.children:
                pname = p.props[0].decode()
                if pname in ("d|X", "d|Y", "d|Z"):
                    vals[pname] = float(p.props[4])
        cn_channel[cid] = vals

    # connections: curve -> curveNode ("OP", props[3] = "d|X"), curveNode -> Model ("OP", props[3]="Lcl ...")
    cn_axis_value = {}  # cn id -> {"d|X": value}
    for c in find_all(conns.children, "C"):
        if len(c.props) >= 4 and c.props[0] == b"OP":
            src, dst, prop = c.props[1], c.props[2], c.props[3]
            if src in curve_value and dst in cn_channel and isinstance(prop, bytes) and prop.startswith(b"d|"):
                cn_axis_value.setdefault(dst, {})[prop.decode()] = curve_value[src]

    # fill curve node axis values from curves (fall back to defaults)
    cn_vals = {}
    for cid, vals in cn_channel.items():
        axes = cn_axis_value.get(cid, {})
        cn_vals[cid] = [axes.get("d|X", vals["d|X"]), axes.get("d|Y", vals["d|Y"]), axes.get("d|Z", vals["d|Z"])]

    # curveNode -> model with property
    model_channels = {}  # model id -> {"T": [x,y,z], "R": [x,y,z], "S": [x,y,z]}
    for c in find_all(conns.children, "C"):
        if len(c.props) >= 4 and c.props[0] == b"OP":
            src, dst, prop = c.props[1], c.props[2], c.props[3]
            if src in cn_vals and dst in model_name and isinstance(prop, bytes):
                if prop == b"Lcl Translation":
                    model_channels.setdefault(dst, {})["T"] = cn_vals[src]
                elif prop == b"Lcl Rotation":
                    model_channels.setdefault(dst, {})["R"] = cn_vals[src]
                elif prop == b"Lcl Scaling":
                    model_channels.setdefault(dst, {})["S"] = cn_vals[src]

    # compose frame-0 local matrices and worlds
    local = {}
    for nid, name in model_name.items():
        d = model_defaults[nid]
        ch = model_channels.get(nid, {})
        t = ch.get("T", d["T"])
        r = ch.get("R", d["R"])
        s = ch.get("S", d["S"])
        local[nid] = compose_local(t, r, s, d["PRE"])

    world = {}
    def compute_world(nid):
        if nid in world:
            return world[nid]
        parent = model_parent.get(nid, 0)
        pw = compute_world(parent) if parent else umath.identity()
        world[nid] = umath.mat_mul(pw, local[nid])
        return world[nid]

    for nid in model_name:
        compute_world(nid)

    by_name = {}
    for nid, name in model_name.items():
        by_name[name] = world[nid]

    print("DIRECT-FBX frame 0 world positions:")
    for name in ("cf_J_Hips", "cf_J_Spine03", "cf_J_Neck", "cf_J_Head", "cf_J_Head_s"):
        m = by_name.get(name)
        if m:
            print("  %-14s (%.5f, %.5f, %.5f)" % (name, m[0][3], m[1][3], m[2][3]))

    # rest worlds: same hierarchy with the models' static Lcl (no animation)
    rest_world = {}
    def compute_rest(nid):
        if nid in rest_world:
            return rest_world[nid]
        parent = model_parent.get(nid, 0)
        pw = compute_rest(parent) if parent else umath.identity()
        d = model_defaults[nid]
        rest_world[nid] = umath.mat_mul(pw, compose_local(d["T"], d["R"], d["S"], d["PRE"]))
        return rest_world[nid]
    for nid in model_name:
        compute_rest(nid)

    out = {
        "pose": {name: [[m[i][j] for j in range(4)] for i in range(4)] for name, m in by_name.items()},
        "rest": {name: [[rest_world[nid][i][j] for j in range(4)] for i in range(4)]
                 for nid, name in model_name.items()},
    }
    out_path = os.path.join(HERE, "dump", "tachi_direct.json")
    with open(out_path, "w") as f:
        json.dump(out, f)
    print("saved %s (%d nodes)" % (out_path, len(by_name)))


if __name__ == "__main__":
    main()
