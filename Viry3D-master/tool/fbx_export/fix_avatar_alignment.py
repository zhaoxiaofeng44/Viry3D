"""Fix the head/body separation by removing the bogus outer axis-conversion
rotation Blender's FBX importer baked onto each armature object, and recomputing
bindposes so each mesh wraps its now-upright skeleton.

Root cause: fbx_to_viry3d.py exported armature.matrix_world verbatim. After FBX
import the body armature carried a 180deg-X rotation (skeleton flipped upside
down, mesh left lying along -Z) and the head armature a 90deg-X rotation
(skeleton tilted). Setting both to identity makes the skeletons stand upright;
the bindposes must be recomputed because they embed the old armature world.
"""

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import viry3d_format as vf
import viry3d_verify as v


# --- matrix math (row-major 4x4, column-vector convention: M @ v) ---

def mat_identity():
    return [[1.0 if r == c else 0.0 for c in range(4)] for r in range(4)]


def mat_mul(a, b):
    return [[sum(a[r][k] * b[k][c] for k in range(4)) for c in range(4)]
            for r in range(4)]


def mat_inv(m):
    """4x4 inverse via Gauss-Jordan elimination."""
    a = [row[:] for row in m]
    inv = mat_identity()
    for i in range(4):
        pivot = a[i][i]
        if abs(pivot) < 1e-12:
            raise ValueError("singular matrix")
        for j in range(4):
            a[i][j] /= pivot
            inv[i][j] /= pivot
        for k in range(4):
            if k != i:
                factor = a[k][i]
                for j in range(4):
                    a[k][j] -= factor * a[i][j]
                    inv[k][j] -= factor * inv[i][j]
    return inv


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


# -90deg about X: (x,y,z) -> (x, z, -y). Maps Z-up to Y-up.
RX_NEG90 = quat_to_mat((-0.7071067811865476, 0.0, 0.0, 0.7071067811865476))
SCALE_001 = [[0.01 if r == c else 0.0 for c in range(4)] for r in range(4)]
SCALE_001[3][3] = 1.0
MESH_WORLD_BODY = mat_mul(RX_NEG90, SCALE_001)   # Z-up cm -> Y-up m
MESH_WORLD_HEAD = SCALE_001                        # Y-up cm -> Y-up m


# --- .go tree reader mirroring _write_node ---

def read_go_tree(path):
    r = v.Reader(open(path, "rb").read())

    def read_node():
        node = vf.GameObjectNode(r.string())
        node.layer = r.i32()
        node.active = r.u8() == 1
        node.local_pos = r.vec3()
        node.local_rot = r.vec4()
        node.local_scale = r.vec3()
        for _ in range(r.i32()):
            com_name = r.string()
            assert com_name == "SkinnedMeshRenderer", "unexpected component " + com_name
            r.i32()              # lightmap index
            r.vec4()             # lightmap scale/offset
            r.u8()               # cast shadow
            r.u8()               # receive shadow
            keywords = [r.string() for _ in range(r.i32())]
            materials = [r.string() for _ in range(r.i32())]
            mesh = r.string()
            bones = [r.string() for _ in range(r.i32())]
            rd = vf.SkinnedMeshRendererData(mesh, materials, bones)
            rd.keywords = keywords
            node.renderers.append(rd)
        for _ in range(r.i32()):
            node.children.append(read_node())
        return node

    return read_node()


def write_go_tree(path, root):
    w = vf.Writer()

    def write_node(node):
        w.string(node.name)
        w.i32(node.layer)
        w.u8(1 if node.active else 0)
        w.vec3(node.local_pos)
        w.vec4(node.local_rot)
        w.vec3(node.local_scale)
        w.i32(len(node.renderers))
        for rd in node.renderers:
            w.string("SkinnedMeshRenderer")
            w.i32(-1)
            w.vec4((1.0, 1.0, 0.0, 0.0))
            w.u8(0)
            w.u8(0)
            kws = getattr(rd, "keywords", ["SKIN_ON"]) or ["SKIN_ON"]
            w.i32(len(kws))
            for k in kws:
                w.string(k)
            w.i32(len(rd.material_paths))
            for m in rd.material_paths:
                w.string(m)
            w.string(rd.mesh_path)
            w.i32(len(rd.bone_paths))
            for b in rd.bone_paths:
                w.string(b)
        w.i32(len(node.children))
        for c in node.children:
            write_node(c)

    write_node(root)
    w.save(path)


def collect_world_matrices(root):
    """name -> world 4x4, walking the tree from root (root world = its local TRS)."""
    mats = {}

    def walk(node, parent_world):
        local = compose_trs(node.local_pos, node.local_rot, node.local_scale)
        world = mat_mul(parent_world, local) if parent_world else local
        mats[node.name] = world
        for c in node.children:
            walk(c, world)

    walk(root, None)
    return mats


def find_node(root, name):
    if root.name == name:
        return root
    for c in root.children:
        found = find_node(c, name)
        if found:
            return found
    return None


def collect_renderers(root):
    """All (node, renderer) pairs in the tree."""
    out = []

    def walk(node):
        for rd in node.renderers:
            out.append((node, rd))
        for c in node.children:
            walk(c)

    walk(root)
    return out


# --- .mesh bindpose rewriter ---

def find_bindpose_section(path):
    """Return (file_bytes, bindpose_offset, bindpose_count)."""
    r = v.Reader(open(path, "rb").read())
    r.string()                       # name
    n = r.i32()
    for _ in range(n):
        r.vec3()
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
    for _ in range(r.i32()):
        r.vec4()
        r._take(4)
    idx_count = r.i32()
    for _ in range(idx_count):
        r.u16()
    sub_count = r.i32()
    for _ in range(sub_count):
        r.i32()
        r.i32()
    bp_count = r.i32()
    return r.data, r.pos, bp_count


def rewrite_bindposes(path, new_bindposes):
    data, offset, count = find_bindpose_section(path)
    assert count == len(new_bindposes), "%s: %d vs %d" % (path, count, len(new_bindposes))
    buf = bytearray(data)
    for i, m in enumerate(new_bindposes):
        chunk = b"".join(struct.pack("<4f", *row) for row in m)
        buf[offset + i * 64: offset + (i + 1) * 64] = chunk
    with open(path, "wb") as f:
        f.write(buf)


# --- main patch ---

def patch_model(go_path, armature_name, mesh_world, mesh_node_rot, mesh_node_scale):
    root = read_go_tree(go_path)

    # 1. Armature outer rotation -> identity (keep pos/scale).
    arm = find_node(root, armature_name)
    assert arm, "armature %s not found in %s" % (armature_name, go_path)
    arm.local_rot = (0.0, 0.0, 0.0, 1.0)

    # 2. Mesh nodes -> canonical transform so culling bounds track the mesh.
    for node, rd in collect_renderers(root):
        node.local_pos = (0.0, 0.0, 0.0)
        node.local_rot = mesh_node_rot
        node.local_scale = mesh_node_scale

    # 3. Recompute bindposes with the upright skeleton.
    world = collect_world_matrices(root)
    for node, rd in collect_renderers(root):
        mesh_full = os.path.join(MESH_ROOT, rd.mesh_path)
        new_bp = []
        for bp_path in rd.bone_paths:
            bname = bp_path.split("/")[-1]
            bone_world = world[bname]
            new_bp.append(mat_mul(mat_inv(bone_world), mesh_world))
        rewrite_bindposes(mesh_full, new_bp)
        print("  patched %d bindposes in %s" % (len(new_bp), os.path.basename(mesh_full)))

    write_go_tree(go_path, root)
    print("  patched %s (armature %s -> identity)" % (os.path.basename(go_path), armature_name))


MESH_ROOT = ""  # set in main


def main():
    global MESH_ROOT
    base = "/Users/tbsg/Viry3D/Viry3D-master/app/bin/Assets"
    MESH_ROOT = base
    hs = base + "/Resources/res/model/hs"

    print("patching body...")
    patch_model(hs + "/body.go", "Root_F", MESH_WORLD_BODY,
                (-0.7071067811865476, 0.0, 0.0, 0.7071067811865476),
                (0.01, 0.01, 0.01))

    print("patching head...")
    patch_model(hs + "/head.go", "p_cf_head_01", MESH_WORLD_HEAD,
                (0.0, 0.0, 0.0, 1.0),
                (0.01, 0.01, 0.01))

    print("done")


if __name__ == "__main__":
    main()
