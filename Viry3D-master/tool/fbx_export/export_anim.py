#!/usr/bin/env python3
"""Export an animation FBX to a Viry3D .clip, offline.

Reads AnimationCurveNodes directly from the FBX binary (no Blender — its bone
re-orientation corrupts animation data), evaluates per-bone local TRS at a
fixed sample rate, changes basis into the Unity prefab frame, and writes
local-rotation (+ local-position for translated bones) curves keyed by the
.go bone path relative to the part root (e.g. "Root_F/cf_J_Root/...").

Usage: python3 export_anim.py <ani_fbx> <clip_name>   e.g. .../ani01.fbx ani01
Output: app/bin/Assets/Resources/res/anim/<clip_name>.clip
"""

import json
import math
import os
import sys

import umath
import ref_common
from fbx_bind_parse import parse_fbx, find_all, child, euler_xyz_to_mat

HERE = os.path.dirname(os.path.abspath(__file__))
VIRY3D_ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
OUT_DIR = os.path.join(VIRY3D_ROOT, "app", "bin", "Assets", "Resources", "res", "anim")

FBX_TIME_UNIT = 46186158000.0  # FBX KTime ticks per second
SAMPLE_FPS = 30.0

# .clip property type ids (AnimationCurvePropertyType)
PT_POS_X, PT_POS_Y, PT_POS_Z = 1, 2, 3
PT_ROT_X, PT_ROT_Y, PT_ROT_Z, PT_ROT_W = 4, 5, 6, 7
WRAP_LOOP = 2


def compose_local(t, r, s, pre):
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


def decompose_rot(m):
    """rotation matrix -> quaternion (x,y,z,w), scale-normalized."""
    sx = math.sqrt(m[0][0] ** 2 + m[1][0] ** 2 + m[2][0] ** 2)
    sy = math.sqrt(m[0][1] ** 2 + m[1][1] ** 2 + m[2][1] ** 2)
    sz = math.sqrt(m[0][2] ** 2 + m[1][2] ** 2 + m[2][2] ** 2)
    r = [[m[i][j] / (sx, sy, sz)[j] for j in range(3)] for i in range(3)]
    tr = r[0][0] + r[1][1] + r[2][2]
    if tr > 0:
        s = math.sqrt(tr + 1.0) * 2
        return [(r[2][1] - r[1][2]) / s, (r[0][2] - r[2][0]) / s, (r[1][0] - r[0][1]) / s, 0.25 * s]
    if r[0][0] > r[1][1] and r[0][0] > r[2][2]:
        s = math.sqrt(1.0 + r[0][0] - r[1][1] - r[2][2]) * 2
        return [0.25 * s, (r[0][1] + r[1][0]) / s, (r[0][2] + r[2][0]) / s, (r[2][1] - r[1][2]) / s]
    if r[1][1] > r[2][2]:
        s = math.sqrt(1.0 + r[1][1] - r[0][0] - r[2][2]) * 2
        return [(r[0][1] + r[1][0]) / s, 0.25 * s, (r[1][2] + r[2][1]) / s, (r[0][2] - r[2][0]) / s]
    s = math.sqrt(1.0 + r[2][2] - r[0][0] - r[1][1]) * 2
    return [(r[0][2] + r[2][0]) / s, (r[1][2] + r[2][1]) / s, 0.25 * s, (r[1][0] - r[0][1]) / s]


class CurveSet:
    """Per-bone animation curves with keyframe evaluation."""
    def __init__(self):
        self.times = {}   # (channel, axis) -> key times (seconds)
        self.values = {}  # (channel, axis) -> key values

    def set(self, channel, axis, times, values):
        self.times[(channel, axis)] = times
        self.values[(channel, axis)] = values

    def eval(self, channel, axis, t, default):
        times = self.times.get((channel, axis))
        if not times:
            return default
        values = self.values[(channel, axis)]
        if t <= times[0]:
            return values[0]
        if t >= times[-1]:
            return values[-1]
        import bisect
        i = bisect.bisect_right(times, t) - 1
        i = max(0, min(i, len(times) - 2))
        t0, t1 = times[i], times[i + 1]
        f = 0.0 if t1 <= t0 else (t - t0) / (t1 - t0)
        return values[i] + (values[i + 1] - values[i]) * f

    def duration(self):
        return max((ts[-1] for ts in self.times.values() if ts), default=0.0)


def parse_animation(top_nodes):
    objects = next(n for n in top_nodes if n.name == "Objects")
    conns = next(n for n in top_nodes if n.name == "Connections")

    model_name = {}
    model_defaults = {}
    model_parent = {}
    for n in find_all(objects.children, "Model"):
        nid = n.props[0]
        model_name[nid] = n.props[1].decode("utf-8", "replace").split("\x00")[0]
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
    for c in find_all(conns.children, "C"):
        if len(c.props) >= 3 and c.props[0] == b"OO":
            src, dst = c.props[1], c.props[2]
            if src in model_name and (dst in model_name or dst == 0):
                model_parent[src] = dst

    # curves with full key lists
    curve_keys = {}  # curve id -> (times, values)
    for cv in find_all(objects.children, "AnimationCurve"):
        cid = cv.props[0]
        kt = child(cv, "KeyTime")
        kvv = child(cv, "KeyValueFloat")
        if kt is not None and kvv is not None:
            times = [x / FBX_TIME_UNIT for x in kt.props[0]]
            curve_keys[cid] = (times, [float(v) for v in kvv.props[0]])

    # curveNode -> axis -> curve keys
    cn_curves = {}
    for c in find_all(conns.children, "C"):
        if len(c.props) >= 4 and c.props[0] == b"OP":
            src, dst, prop = c.props[1], c.props[2], c.props[3]
            if src in curve_keys and isinstance(prop, bytes) and prop.startswith(b"d|"):
                cn_curves.setdefault(dst, {})[prop.decode()] = curve_keys[src]

    # curveNode -> model + channel
    CH = {b"Lcl Translation": "T", b"Lcl Rotation": "R", b"Lcl Scaling": "S"}
    model_curves = {}  # model id -> CurveSet
    for c in find_all(conns.children, "C"):
        if len(c.props) >= 4 and c.props[0] == b"OP":
            src, dst, prop = c.props[1], c.props[2], c.props[3]
            if src in cn_curves and dst in model_name and prop in CH:
                cs = model_curves.setdefault(dst, CurveSet())
                for axis, keys in cn_curves[src].items():
                    cs.set(CH[prop], axis[-1], keys[0], keys[1])

    return model_name, model_defaults, model_parent, model_curves


def main():
    fbx_path = sys.argv[1]
    clip_name = sys.argv[2]
    top = parse_fbx(fbx_path)
    model_name, model_defaults, model_parent, model_curves = parse_animation(top)

    # rest (static Lcl) worlds for the axis fit
    rest_local = {nid: compose_local(d["T"], d["R"], d["S"], d["PRE"]) for nid, d in model_defaults.items()}
    rest_world = {}
    def cw(nid):
        if nid in rest_world:
            return rest_world[nid]
        parent = model_parent.get(nid, 0)
        rest_world[nid] = umath.mat_mul(cw(parent), rest_local[nid]) if parent else rest_local[nid]
        return rest_world[nid]
    for nid in model_name:
        cw(nid)

    # axis fit: animation rest positions -> unity raw body bone worlds
    ref = ref_common.load_raw_ref("body")
    unity_worlds = {}
    def walk(n, pm):
        m = umath.mat_mul(pm, umath.trs(n["pos"], n["rot"], n["scale"]))
        unity_worlds[n["name"]] = m
        for c in n["children"]:
            walk(c, m)
    walk(ref["root"], umath.identity())
    pairs = []
    for nid, name in model_name.items():
        if name in unity_worlds:
            pairs.append(([rest_world[nid][i][3] for i in range(3)],
                          umath.transform_point(unity_worlds[name], [0, 0, 0])))
    fit = umath.solve_axis([p[0] for p in pairs], [p[1] for p in pairs])
    A = umath.axis_matrix4(fit["C"], fit["scale"], fit["translate"])
    Ainv = umath.mat_inverse(A)
    print("axis fit: scale=%g det=%+d rms=%.6g pairs=%d" % (fit["scale"], fit["det"], fit["rms"], fit["pairs"]))

    # unity-frame parent map by bone name
    parent_name = {}
    for nid, name in model_name.items():
        parent_name[name] = model_name.get(model_parent.get(nid), "")

    duration = max((cs.duration() for cs in model_curves.values()), default=0.0)
    n_frames = max(2, int(duration * SAMPLE_FPS) + 1)
    print("duration %.3fs -> %d frames @ %dfps" % (duration, n_frames, SAMPLE_FPS))

    # sample every bone that has any animation curves
    animated = [nid for nid in model_curves if nid in model_name and model_name[nid].startswith("cf_")]
    # per-frame unity local TRS per bone
    bone_series = {}  # name -> list of (pos, quat)
    for fi in range(n_frames):
        t = min(duration, fi / SAMPLE_FPS)
        # unity worlds for this frame
        world_u = {}
        order = sorted(model_name.keys(), key=lambda nid: 0)  # compute via recursion anyway
        world_fbx = {}
        def cwf(nid):
            if nid in world_fbx:
                return world_fbx[nid]
            cs = model_curves.get(nid)
            d = model_defaults[nid]
            if cs:
                tr = [cs.eval("T", a, t, d["T"][i]) for i, a in enumerate("XYZ")]
                ro = [cs.eval("R", a, t, d["R"][i]) for i, a in enumerate("XYZ")]
                sc = [cs.eval("S", a, t, d["S"][i]) for i, a in enumerate("XYZ")]
            else:
                tr, ro, sc = d["T"], d["R"], d["S"]
            lm = compose_local(tr, ro, sc, d["PRE"])
            parent = model_parent.get(nid, 0)
            world_fbx[nid] = umath.mat_mul(cwf(parent), lm) if parent else lm
            return world_fbx[nid]
        for nid in model_name:
            cwf(nid)
        # change of basis via the REST-anchored delta method (same as
        # solve_pose.py): the raw A@world@Ainv lands in a rotated frame (the
        # y/z-swapped hips proved it), so anchor to the YAML rest worlds:
        #   delta = pose_world_fbx @ inv(rest_world_fbx)
        #   posed_world_u = (A @ delta @ Ainv) @ rest_world_u
        uw = {}
        for nid, wm in world_fbx.items():
            rest_m = rest_world.get(nid)
            if rest_m is None:
                continue
            delta = umath.mat_mul(wm, umath.mat_inverse(rest_m))
            uw[nid] = umath.mat_mul(umath.mat_mul(A, umath.mat_mul(delta, Ainv)),
                                    unity_worlds.get(model_name[nid], rest_m))
        for nid in animated:
            name = model_name[nid]
            parent = model_parent.get(nid, 0)
            pw = uw.get(parent) if parent else umath.identity()
            local = umath.mat_mul(umath.mat_inverse(pw), uw[nid])
            pos = [local[0][3], local[1][3], local[2][3]]
            quat = decompose_rot(local)
            bone_series.setdefault(name, []).append((pos, quat))

    # bone paths from the body reference tree (Root_F/... relative to part root)
    bone_path = {}
    def walk_path(n, path):
        pth = (path + "/" + n["name"]) if path else n["name"]
        bone_path[n["name"]] = pth.split("/", 1)[1] if "/" in pth else n["name"]
        for c in n["children"]:
            walk_path(c, pth)
    walk_path(ref["root"], "")

    # write .clip
    import struct
    buf = bytearray()
    def i32(v): buf.extend(struct.pack("<i", int(v)))
    def f32(v): buf.extend(struct.pack("<f", float(v)))
    def s(x):
        b = x.encode("utf-8"); i32(len(b)); buf.extend(b)

    curves = []  # (path, property_type, property_name, [(t, value)])
    for name, series in bone_series.items():
        path = bone_path.get(name)
        if not path:
            continue
        rot_keys = [[], [], [], []]
        pos_keys = [[], [], []]
        for fi, (pos, quat) in enumerate(series):
            t = min(duration, fi / SAMPLE_FPS)
            for k in range(4):
                rot_keys[k].append((t, quat[k]))
            for k in range(3):
                pos_keys[k].append((t, pos[k]))
        for axis, keys in enumerate(rot_keys):
            curves.append((path, PT_ROT_X + axis, "m_LocalRotation", keys))
        # only emit positions when the bone actually translates
        pmin = [min(v for _, v in pos_keys[k]) for k in range(3)]
        pmax = [max(v for _, v in pos_keys[k]) for k in range(3)]
        if any(abs(pmax[k] - pmin[k]) > 1e-5 for k in range(3)):
            for axis, keys in enumerate(pos_keys):
                curves.append((path, PT_POS_X + axis, "m_LocalPosition", keys))

    s(clip_name)
    f32(duration)
    f32(SAMPLE_FPS)
    i32(WRAP_LOOP)
    i32(len(curves))
    for path, ptype, pname, keys in curves:
        s(path)
        i32(ptype)
        s(pname)
        i32(len(keys))
        for t, v in keys:
            f32(t); f32(v); f32(0.0); f32(0.0)  # flat tangents

    os.makedirs(OUT_DIR, exist_ok=True)
    out_path = os.path.join(OUT_DIR, clip_name + ".clip")
    with open(out_path, "wb") as f:
        f.write(buf)
    print("wrote %s: %d curves, %d bones, %.2fs" % (out_path, len(curves), len(bone_series), duration))


if __name__ == "__main__":
    main()
