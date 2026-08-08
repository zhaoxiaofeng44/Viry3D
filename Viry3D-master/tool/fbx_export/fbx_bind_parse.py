#!/usr/bin/env python3
"""Parse FBX 7.x binary skin-cluster bind matrices (TransformLink / Transform).

Blender does not expose these, and they are the exact ground truth of how the
mesh was bound to the skeleton — the centroid-fit "mesh_fix" in solve_axis.py
is only a noisy approximation (it mis-rotated top/bot by 90 degrees because
those garments have too few bones for a stable centroid fit).

Outputs reference/<model>.fbxbind.json:
  bone_bind: bone name -> bind world matrix (from cluster TransformLink)
  mesh_bind: the shared mesh bind world matrix (cluster Transform)
Both in FBX file space (row-major 4x4, translation in row 3 as stored).
"""

import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


class FbxNode:
    __slots__ = ("name", "props", "children", "id")

    def __init__(self, name, props, children):
        self.name = name
        self.props = props
        self.children = children
        self.id = None


def parse_fbx(path):
    with open(path, "rb") as f:
        data = f.read()
    assert data[:20] == b"Kaydara FBX Binary  ", "not a binary FBX"
    version = struct.unpack("<I", data[23:27])[0]
    wide = version >= 7500  # 64-bit offsets from 7.5

    def read_record(pos):
        if wide:
            end, nprops, plen = struct.unpack("<QQQ", data[pos:pos + 24])
            pos += 24
        else:
            end, nprops, plen = struct.unpack("<III", data[pos:pos + 12])
            pos += 12
        nlen = data[pos]
        pos += 1
        if end == 0:
            return None, pos
        name = data[pos:pos + nlen].decode("ascii", "replace")
        pos += nlen

        props = []
        for _ in range(nprops):
            t = chr(data[pos]); pos += 1
            if t == "Y": props.append(struct.unpack("<h", data[pos:pos+2])[0]); pos += 2
            elif t == "C": props.append(bool(data[pos])); pos += 1
            elif t == "I": props.append(struct.unpack("<i", data[pos:pos+4])[0]); pos += 4
            elif t == "F": props.append(struct.unpack("<f", data[pos:pos+4])[0]); pos += 4
            elif t == "D": props.append(struct.unpack("<d", data[pos:pos+8])[0]); pos += 8
            elif t == "L": props.append(struct.unpack("<q", data[pos:pos+8])[0]); pos += 8
            elif t in "SR":
                n = struct.unpack("<I", data[pos:pos+4])[0]; pos += 4
                props.append(data[pos:pos+n]); pos += n
            elif t in "fdilb":
                alen, enc, clen = struct.unpack("<III", data[pos:pos+12]); pos += 12
                raw = data[pos:pos+clen]; pos += clen
                if enc == 1:
                    import zlib
                    raw = zlib.decompress(raw)
                fmt = {"f": "f", "d": "d", "i": "i", "l": "q", "b": "b"}[t]
                props.append(list(struct.unpack("<%d%s" % (alen, fmt), raw)))
            else:
                raise ValueError("unknown prop type %r at %d" % (t, pos))

        children = []
        while pos < end:
            child, pos = read_record(pos)
            if child is None:
                break
            children.append(child)
        pos = end
        return FbxNode(name, props, children), pos

    top = []
    pos = 27
    while pos < len(data):
        node, pos = read_record(pos)
        if node is None:
            break
        top.append(node)
    return top


def find_all(nodes, name):
    out = []
    for n in nodes:
        if n.name == name:
            out.append(n)
        out.extend(find_all(n.children, name))
    return out


def child(node, name):
    for c in node.children:
        if c.name == name:
            return c
    return None


def to_mat(props16):
    """FBX stores 4x4 row-major with translation in row 3; convert to our
    row-major with translation in column 3 (m[i][3])."""
    m = props16
    return [
        [m[0], m[4], m[8], m[12]],
        [m[1], m[5], m[9], m[13]],
        [m[2], m[6], m[10], m[14]],
        [m[3], m[7], m[11], m[15]],
    ]


def extract_bind(top_nodes):
    top = top_nodes
    objects = next(n for n in top if n.name == "Objects")
    connections = next(n for n in top if n.name == "Connections")

    models = {}   # id -> name
    for n in find_all(objects.children, "Model"):
        nid = n.props[0]
        name = n.props[1]
        if isinstance(name, bytes):
            name = name.decode("utf-8", "replace")
        # name looks like "Model::cf_J_Hips" or "cf_J_Hips\x00\x01Model"
        name = name.split("::")[-1].split("\x00")[0]
        models[nid] = name

    clusters = {}  # id -> {transform_link, transform}
    for n in find_all(objects.children, "Deformer"):
        if len(n.props) < 3 or n.props[2] != b"Cluster":
            continue
        nid = n.props[0]
        tl = child(n, "TransformLink")
        tr = child(n, "Transform")
        if tl is None:
            continue
        clusters[nid] = {
            "transform_link": to_mat(tl.props[0]),
            "transform": to_mat(tr.props[0]) if tr is not None else None,
        }

    # connections: bone model -> cluster is stored as (model_id, cluster_id)
    bone_of_cluster = {}
    for n in find_all(connections.children, "C"):
        if len(n.props) >= 3 and n.props[0] == b"OO":
            src, dst = n.props[1], n.props[2]
            if dst in clusters and src in models:
                bone_of_cluster[dst] = models[src]

    bone_bind = {}
    for cid, c in clusters.items():
        bone = bone_of_cluster.get(cid)
        if bone:
            bone_bind[bone] = c["transform_link"]
    return bone_bind


def euler_xyz_to_mat(rx, ry, rz):
    """FBX eEulerXYZ degrees -> rotation matrix (column-vector R = Rz @ Ry @ Rx)."""
    import math
    cx, sx = math.cos(math.radians(rx)), math.sin(math.radians(rx))
    cy, sy = math.cos(math.radians(ry)), math.sin(math.radians(ry))
    cz, sz = math.cos(math.radians(rz)), math.sin(math.radians(rz))
    Rx = [[1, 0, 0], [0, cx, -sx], [0, sx, cx]]
    Ry = [[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]]
    Rz = [[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]]
    def m3(a, b):
        return [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
    return m3(Rz, m3(Ry, Rx))


def mesh_world_fbx(top_nodes, mesh_name):
    """World matrix of the mesh Model node in FBX file space.

    Composes the model parent chain (Lcl TRS + PreRotation). Fails loudly on
    transform features this simple composer does not cover.
    """
    import umath
    objects = next(n for n in top_nodes if n.name == "Objects")
    conns = next(n for n in top_nodes if n.name == "Connections")

    local = {}    # model id -> 4x4 local matrix
    names = {}
    for n in find_all(objects.children, "Model"):
        nid = n.props[0]
        nm = n.props[1].decode("utf-8", "replace").split("\x00")[0]
        names[nid] = nm
        t = [0.0, 0.0, 0.0]
        r = [0.0, 0.0, 0.0]
        s = [1.0, 1.0, 1.0]
        pre = [0.0, 0.0, 0.0]
        p70 = child(n, "Properties70")
        if p70:
            for p in p70.children:
                pname = p.props[0].decode()
                vals = [float(v) for v in p.props[4:7]]
                if pname == "Lcl Translation":
                    t = vals
                elif pname == "Lcl Rotation":
                    r = vals
                elif pname == "Lcl Scaling":
                    s = vals
                elif pname == "PreRotation":
                    pre = vals
                elif pname in ("PostRotation", "RotationPivot", "ScalingPivot",
                               "GeometricTranslation", "GeometricRotation", "GeometricScaling"):
                    if any(abs(v) > 1e-9 for v in vals):
                        raise RuntimeError("%s: unsupported nonzero %s" % (nm, pname))
        # M = T @ Rpre @ R @ S (FBX: pre-rotation applied before local rotation)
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
        local[nid] = m

    parent_of = {}
    for c in find_all(conns.children, "C"):
        if len(c.props) >= 3 and c.props[0] == b"OO":
            src, dst = c.props[1], c.props[2]
            if src in local and (dst in local or dst == 0):
                parent_of[src] = dst

    mesh_id = next(nid for nid, nm in names.items() if nm == mesh_name)
    chain = []
    nid = mesh_id
    while nid in parent_of and parent_of[nid] != 0:
        nid = parent_of[nid]
        chain.append(nid)
    m = umath.identity()
    for nid in reversed(chain):
        m = umath.mat_mul(m, local[nid])
    return m


def main():
    sys.path.insert(0, HERE)
    import ref_common

    for name in sys.argv[1:]:
        ref = ref_common.load_raw_ref(name)
        mesh_asset = ref["renderers"][0]["mesh_asset"]
        mesh_name = ref["renderers"][0]["node_name"]
        fbx_path = os.path.abspath(os.path.join(HERE, "..", "..", "..", "HoneySelect",
                                                "Assets", mesh_asset))
        top_nodes = parse_fbx(fbx_path)
        bone_bind = extract_bind(top_nodes)
        mw = mesh_world_fbx(top_nodes, mesh_name)
        out = {
            "model": name,
            "fbx": mesh_asset,
            "bone_count": len(bone_bind),
            "bone_bind_t": {b: [m[0][3], m[1][3], m[2][3]] for b, m in bone_bind.items()},
            "mesh_world_fbx": mw,
        }
        out_path = os.path.join(HERE, "reference", name + ".fbxbind.json")
        with open(out_path, "w", encoding="utf-8") as f:
            json.dump(out, f)
        print("%-8s bones=%d mesh_world=%s -> %s"
              % (name, len(bone_bind),
                 [[round(c, 4) for c in row] for row in mw[:3]],
                 os.path.basename(out_path)))


if __name__ == "__main__":
    main()
