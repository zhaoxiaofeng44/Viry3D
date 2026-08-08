"""Simulate Viry3D rest-pose skinning from exported .go/.mesh assets.

Reproduces SkinnedMeshRenderer::Prepare: bone matrix = localToWorld * bindpose,
then blends vertex positions. Used to prove where the head and body actually
land relative to each other.
"""

import struct
import sys
import os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import viry3d_verify as v


def mat4_mul(a, b):
    out = [[0.0] * 4 for _ in range(4)]
    for r in range(4):
        for c in range(4):
            s = 0.0
            for k in range(4):
                s += a[r][k] * b[k][c]
            out[r][c] = s
    return out


def mat4_vec(m, x, y, z, w):
    return [m[r][0] * x + m[r][1] * y + m[r][2] * z + m[r][3] * w for r in range(4)]


def quat_to_mat(q):
    x, y, z, w = q
    return [
        [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), 0.0],
        [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w), 0.0],
        [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y), 0.0],
        [0.0, 0.0, 0.0, 1.0],
    ]


def compose_trs(pos, quat, scale):
    m = quat_to_mat(quat)
    for r in range(3):
        for c in range(3):
            m[r][c] *= scale[c]
        m[r][3] = pos[r]
    return m


def read_full_mesh(path):
    """Read positions, weights/indices and bindposes from a .mesh file."""
    r = v.Reader(open(path, "rb").read())
    r.string()  # name
    vcount = r.i32()
    pos = [r.vec3() for _ in range(vcount)]
    for _ in range(r.i32()):
        r._take(4)
    for _ in range(r.i32()):
        r.vec2()
    for _ in range(r.i32()):
        r.vec2()
    for _ in range(r.i32()):
        r.vec3()
    for _ in range(r.i32()):
        r.vec4()
    skin_count = r.i32()
    weights = None
    if skin_count == vcount:
        weights = []
        indices = []
        for _ in range(vcount):
            weights.append(r.vec4())
            indices.append([r.u8() for _ in range(4)])
    else:
        for _ in range(skin_count):
            r._take(20)
    icount = r.i32()
    for _ in range(icount):
        r.u16()
    for _ in range(r.i32()):
        r.i32()
        r.i32()
    bcount = r.i32()
    bindposes = []
    for _ in range(bcount):
        bindposes.append([list(struct.unpack("<4f", r._take(16))) for _ in range(4)])
    return pos, weights, indices, bindposes


def world_matrices(go_path):
    """name -> 4x4 localToWorld, recomposed from the stored local TRS."""
    nodes, _ = v.read_game_object(go_path)
    mats = {}

    def walk(node_i, parent):
        n = nodes[node_i]
        local = compose_trs(n["local_pos"], n["local_rot"], n["local_scale"])
        world = mat4_mul(parent, local) if parent else local
        mats[n["name"]] = world
        return world

    # Rebuild parent links from the depth-first flattening order.
    stack = []
    for i, n in enumerate(nodes):
        depth = n["depth"]
        while len(stack) > depth:
            stack.pop()
        parent = stack[-1][1] if stack else None
        world = walk(i, parent)
        stack.append((n, world))
    return mats


def skin_positions(mesh_path, go_path, vertex_ids):
    pos, weights, indices, bindposes = read_full_mesh(mesh_path)
    bones = world_matrices(go_path)

    # Pair bindposes with bone paths the way SkinnedMeshRendererData stores them.
    nodes, _ = v.read_game_object(go_path)
    bone_paths = None
    for n in nodes:
        for rd in n["renderers"]:
            if rd["type"] == "SkinnedMeshRenderer" and rd["mesh"].endswith(os.path.basename(mesh_path)):
                bone_paths = rd["bones"]
    if bone_paths is None:
        raise SystemExit("renderer for %s not found in %s" % (mesh_path, go_path))

    bone_mats = []
    for bp, bind in zip(bone_paths, bindposes):
        name = bp.split("/")[-1]
        bone_mats.append(mat4_mul(bones[name], bind))

    out = []
    for vi in vertex_ids:
        x, y, z = pos[vi]
        acc = [0.0, 0.0, 0.0]
        for w, bi in zip(weights[vi], indices[vi]):
            if w <= 0.0:
                continue
            p = mat4_vec(bone_mats[bi], x, y, z, 1.0)
            acc[0] += p[0] * w
            acc[1] += p[1] * w
            acc[2] += p[2] * w
        out.append(acc)
    return out


def mesh_extremes(mesh_path):
    pos, _, _, _ = read_full_mesh(mesh_path)
    max_y_i = max(range(len(pos)), key=lambda i: pos[i][1])
    return pos, max_y_i


if __name__ == "__main__":
    base = "/Users/tbsg/Viry3D/Viry3D-master/app/bin/Assets/Resources/res/model/hs"

    hpos, _ = mesh_extremes(base + "/head.head.mesh")
    bpos, _ = mesh_extremes(base + "/body.body_split_0.mesh")

    head_pts = skin_positions(base + "/head.head.mesh", base + "/head.go", [0, 100, 500])
    body_pts = skin_positions(base + "/body.body_split_0.mesh", base + "/body.go", [0, 100, 500])

    print("head skinned sample:", [tuple(round(c, 3) for c in p) for p in head_pts])
    print("body skinned sample:", [tuple(round(c, 3) for c in p) for p in body_pts])

    hm = world_matrices(base + "/head.go")
    bm = world_matrices(base + "/body.go")
    for name in ("cf_J_FaceRoot", "cf_J_FaceBase"):
        if name in hm:
            print("head bone world %-14s" % name, tuple(round(hm[name][r][3], 3) for r in range(3)))
    for name in ("cf_J_Head", "cf_J_Neck"):
        if name in bm:
            print("body bone world %-14s" % name, tuple(round(bm[name][r][3], 3) for r in range(3)))
