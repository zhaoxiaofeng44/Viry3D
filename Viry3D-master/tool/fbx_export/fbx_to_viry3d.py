"""Export an FBX to Viry3D .mesh/.go assets using headless Blender.

Usage:
  blender --background --factory-startup --python fbx_to_viry3d.py -- \
      --fbx <input.fbx> --out-dir <Assets root> --asset-dir <relative dir> \
      --texture-dir <dir with source PNGs> [--name <root object name>]

Coordinate handling: Blender's FBX importer is asked for Y-up / -Z-forward, which
is Unity's convention and therefore what the rest of the Viry3D pipeline assumes.
"""

import argparse
import os
import re
import shutil
import struct
import sys

import bpy
from mathutils import Matrix

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import viry3d_format as vf


def parse_args():
    argv = sys.argv
    argv = argv[argv.index("--") + 1:] if "--" in argv else []
    p = argparse.ArgumentParser()
    p.add_argument("--fbx", required=True)
    p.add_argument("--out-dir", required=True, help="Assets root, e.g. app/bin/Assets")
    p.add_argument("--asset-dir", required=True,
                   help="path relative to the Assets root, e.g. Resources/res/model/hs")
    p.add_argument("--name", default=None, help="root GameObject name")
    p.add_argument("--texture-dir", required=True,
                   help="directory holding the source PNG textures")
    return p.parse_args(argv)


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def import_fbx(path):
    bpy.ops.import_scene.fbx(
        filepath=path,
        axis_forward="-Z",
        axis_up="Y",
        use_anim=False,
        ignore_leaf_bones=False,
        automatic_bone_orientation=False,
    )


def gather_armatures():
    return [o for o in bpy.data.objects if o.type == "ARMATURE"]


def transform_of(obj_matrix):
    """Decompose a local matrix into Viry3D's (pos, quat xyzw, scale)."""
    loc, rot, scale = obj_matrix.decompose()
    return (
        (loc.x, loc.y, loc.z),
        (rot.x, rot.y, rot.z, rot.w),
        (scale.x, scale.y, scale.z),
    )


def bone_local_matrix(bone):
    """Bone rest matrix relative to its parent, in armature space."""
    if bone.parent:
        return bone.parent.matrix_local.inverted() @ bone.matrix_local
    return bone.matrix_local.copy()


def matrix_rows(m):
    return [[m[r][c] for c in range(4)] for r in range(4)]


def evaluated_mesh(obj, depsgraph):
    eval_obj = obj.evaluated_get(depsgraph)
    mesh = eval_obj.to_mesh()
    mesh.calc_loop_triangles()
    try:
        mesh.calc_tangents()
        has_tangents = True
    except RuntimeError:
        has_tangents = False
    return eval_obj, mesh, has_tangents


def build_vertices(obj, mesh, has_tangents, bone_index_of):
    """Split by loop so each unique (position, uv, normal) becomes one vertex.

    Viry3D has a single interleaved vertex buffer, so a shared position with
    differing UVs or normals must be duplicated.
    """
    uv_layer = mesh.uv_layers.active.data if mesh.uv_layers.active else None

    # Precompute the four dominant bone influences per Blender vertex.
    skin = {}
    if bone_index_of:
        group_bone = {}
        for g in obj.vertex_groups:
            if g.name in bone_index_of:
                group_bone[g.index] = bone_index_of[g.name]

        for v in mesh.vertices:
            influences = []
            for ge in v.groups:
                bi = group_bone.get(ge.group)
                if bi is not None and ge.weight > 0.0:
                    influences.append((ge.weight, bi))
            influences.sort(reverse=True)
            influences = influences[:4]
            total = sum(w for w, _ in influences)
            if total > 0.0:
                weights = [w / total for w, _ in influences] + [0.0] * (4 - len(influences))
                idx = [b for _, b in influences] + [0] * (4 - len(influences))
            else:
                weights = [1.0, 0.0, 0.0, 0.0]
                idx = [0, 0, 0, 0]
            skin[v.index] = (weights, idx)

    vertices = []
    lookup = {}
    loop_to_vertex = {}

    for tri in mesh.loop_triangles:
        for loop_index in tri.loops:
            loop = mesh.loops[loop_index]
            vi = loop.vertex_index
            co = mesh.vertices[vi].co
            normal = loop.normal
            uv = uv_layer[loop_index].uv if uv_layer else (0.0, 0.0)

            # Unity flips V at import; the exported meshes assume that has happened.
            uv = (uv[0], 1.0 - uv[1])

            key = (
                vi,
                round(uv[0], 6), round(uv[1], 6),
                round(normal.x, 5), round(normal.y, 5), round(normal.z, 5),
            )
            existing = lookup.get(key)
            if existing is None:
                vert = vf.Vertex((co.x, co.y, co.z), uv, (normal.x, normal.y, normal.z))
                if has_tangents:
                    t = loop.tangent
                    vert.tangent = (t.x, t.y, t.z, loop.bitangent_sign)
                if vi in skin:
                    weights, idx = skin[vi]
                    vert.bone_weights = tuple(weights)
                    vert.bone_indices = tuple(idx)
                existing = len(vertices)
                vertices.append(vert)
                lookup[key] = existing
            loop_to_vertex[loop_index] = existing

    # One submesh per material slot, indices grouped so each slot is contiguous.
    slot_count = max(1, len(obj.material_slots))
    per_slot = [[] for _ in range(slot_count)]
    for tri in mesh.loop_triangles:
        slot = min(tri.material_index, slot_count - 1)
        a, b, c = (loop_to_vertex[l] for l in tri.loops)
        # Reverse winding to match the exporter's Unity-side convention.
        per_slot[slot] += [a, c, b]

    indices = []
    submeshes = []
    for slot_indices in per_slot:
        submeshes.append((len(indices), len(slot_indices)))
        indices += slot_indices

    return vertices, indices, submeshes


def compute_bounds(vertices):
    if not vertices:
        return ((0.0, 0.0, 0.0), (0.0, 0.0, 0.0))
    xs = [v.pos[0] for v in vertices]
    ys = [v.pos[1] for v in vertices]
    zs = [v.pos[2] for v in vertices]
    lo = (min(xs), min(ys), min(zs))
    hi = (max(xs), max(ys), max(zs))
    center = tuple((lo[i] + hi[i]) * 0.5 for i in range(3))
    size = tuple(hi[i] - lo[i] for i in range(3))
    return (center, size)


def used_bone_names(obj, armature):
    """Bones that actually carry weight on this mesh, in armature order."""
    group_names = {g.name for g in obj.vertex_groups}
    return [b.name for b in armature.data.bones if b.name in group_names]


def bindpose_for(armature, bone_name, mesh_obj):
    """Inverse bind matrix: armature-space bone rest inverted, times the mesh's own transform."""
    bone = armature.data.bones[bone_name]
    world_bone = armature.matrix_world @ bone.matrix_local
    return matrix_rows(world_bone.inverted() @ mesh_obj.matrix_world)


def split_by_bone_limit(vertices, indices, submeshes, bone_names):
    """Yield (vertices, indices, submeshes, bone_names) chunks within the 70-bone cap.

    Triangles are grouped so that every chunk references at most 70 bones, which
    is what SkinnedMeshRendererUniforms allows (210 vec4 == 70 bones x 3).
    """
    if len(bone_names) <= vf.MAX_BONES_PER_RENDERER:
        yield vertices, indices, submeshes, bone_names
        return

    # Walk triangles, opening a new chunk whenever the bone set would overflow.
    chunks = []
    current_tris = []
    current_bones = set()

    def tri_bones(tri):
        s = set()
        for vi in tri:
            v = vertices[vi]
            if v.bone_weights:
                for w, b in zip(v.bone_weights, v.bone_indices):
                    if w > 0.0:
                        s.add(b)
        return s

    # Keep submesh identity so materials stay correct after splitting.
    tris = []
    for slot, (first, count) in enumerate(submeshes):
        for i in range(first, first + count, 3):
            tris.append((slot, (indices[i], indices[i + 1], indices[i + 2])))

    for slot, tri in tris:
        needed = tri_bones(tri)
        if len(current_bones | needed) > vf.MAX_BONES_PER_RENDERER and current_tris:
            chunks.append((current_tris, current_bones))
            current_tris = []
            current_bones = set()
        current_bones |= needed
        current_tris.append((slot, tri))
    if current_tris:
        chunks.append((current_tris, current_bones))

    slot_count = len(submeshes)
    for chunk_tris, chunk_bones in chunks:
        local_bones = sorted(chunk_bones)
        remap = {old: new for new, old in enumerate(local_bones)}

        new_vertices = []
        vertex_remap = {}
        per_slot = [[] for _ in range(slot_count)]

        for slot, tri in chunk_tris:
            for vi in tri:
                if vi not in vertex_remap:
                    src = vertices[vi]
                    v = vf.Vertex(src.pos, src.uv, src.normal)
                    v.uv2 = src.uv2
                    v.tangent = src.tangent
                    if src.bone_weights:
                        v.bone_weights = src.bone_weights
                        v.bone_indices = tuple(
                            remap.get(b, 0) for b in src.bone_indices
                        )
                    vertex_remap[vi] = len(new_vertices)
                    new_vertices.append(v)
                per_slot[slot].append(vertex_remap[vi])

        new_indices = []
        new_submeshes = []
        for slot_indices in per_slot:
            new_submeshes.append((len(new_indices), len(slot_indices)))
            new_indices += slot_indices

        yield (new_vertices, new_indices, new_submeshes,
               [bone_names[b] for b in local_bones])


def bone_path(armature, bone_name, root_name):
    """Slash-joined path from the .go root down to the bone, as FindBones expects."""
    bone = armature.data.bones[bone_name]
    parts = [bone.name]
    parent = bone.parent
    while parent:
        parts.append(parent.name)
        parent = parent.parent
    parts.append(armature.name)
    parts.append(root_name)
    parts.reverse()
    return "/".join(parts)


def build_bone_nodes(armature):
    """Mirror the armature rest pose as a GameObjectNode tree."""
    nodes = {}
    for bone in armature.data.bones:
        pos, rot, scale = transform_of(bone_local_matrix(bone))
        nodes[bone.name] = vf.GameObjectNode(bone.name, pos, rot, scale)

    roots = []
    for bone in armature.data.bones:
        if bone.parent:
            nodes[bone.parent.name].children.append(nodes[bone.name])
        else:
            roots.append(nodes[bone.name])
    return nodes, roots


# Maps a lowercase substring of the FBX material name to the Viry3D shader, the
# base texture and the u_skin_params vector. The FBX texture links point at dead
# Windows paths, so the mapping is driven by material name instead.
#   u_skin_params = (scatter radius, shininess, specular strength, unused)
MATERIAL_RULES = [
    ("face",    "HS/Skin",        "face_d.png",                    (0.45, 40.0, 0.12, 0.0)),
    ("body",    "HS/Skin",        "body_d.png",                    (0.35, 30.0, 0.10, 0.0)),
    ("skin",    "HS/Skin",        "body_d.png",                    (0.35, 30.0, 0.10, 0.0)),
    ("jiemao",  "HS/Transparent", "eyelash.png",                   (0.0, 1.0, 0.0, 0.0)),
    ("eyelash", "HS/Transparent", "eyelash.png",                   (0.0, 1.0, 0.0, 0.0)),
    ("meimao",  "HS/Transparent", "cf_m_eyebrow_00_00_00-DXT5.png", (0.0, 1.0, 0.0, 0.0)),
    ("eyebrow", "HS/Transparent", "cf_m_eyebrow_00_00_00-DXT5.png", (0.0, 1.0, 0.0, 0.0)),
    ("outeye",  "HS/Transparent", "cf_t_eyekage-DXT5.png",         (0.0, 1.0, 0.0, 0.0)),
    ("eye",     "HS/Transparent", "cf_t_eyekage-DXT5.png",         (0.0, 1.0, 0.0, 0.0)),
    ("hair_b",  "HS/Hair",        "cf_t_hairback_00_01-DXT5.png",  (0.0, 1.0, 0.0, 0.0)),
    ("hair",    "HS/Hair",        "cf_t_hairfront_03_01-DXT5.png", (0.0, 1.0, 0.0, 0.0)),
]

DEFAULT_RULE = ("HS/Skin", "body_d.png", (0.35, 30.0, 0.10, 0.0))
SKIN_LUT = "skin_lut.png"


def png_size(path):
    """Read width and height straight from the PNG IHDR chunk."""
    with open(path, "rb") as f:
        header = f.read(24)
    if header[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("%s is not a PNG" % path)
    return struct.unpack(">II", header[16:24])


def copy_texture(texture_dir, out_dir, asset_dir, filename, cache):
    """Copy a PNG next to the assets and write its .tex sidecar.

    Returns the .tex path relative to the Assets root, or None when the source
    image is missing so the material can simply omit that sampler.
    """
    if filename in cache:
        return cache[filename]

    source = os.path.join(texture_dir, filename)
    if not os.path.isfile(source):
        print("  WARNING: texture not found: %s" % source)
        cache[filename] = None
        return None

    png_rel = "%s/%s" % (asset_dir, filename)
    tex_rel = "%s/%s.tex" % (asset_dir, filename)
    shutil.copyfile(source, os.path.join(out_dir, filename))

    width, height = png_size(source)
    vf.write_texture_info(
        os.path.join(out_dir, "%s.tex" % filename),
        os.path.splitext(filename)[0], width, height, png_rel)

    cache[filename] = tex_rel
    return tex_rel


def resolve_rule(material_name):
    lowered = (material_name or "").lower()
    for key, shader, texture, params in MATERIAL_RULES:
        if key in lowered:
            return shader, texture, params
    return DEFAULT_RULE


def build_material(material_name, texture_dir, out_dir, asset_dir, args,
                   material_cache, texture_cache):
    """Emit a .mat for one FBX material slot and return its relative path."""
    if material_name in material_cache:
        return material_cache[material_name]

    shader, texture, params = resolve_rule(material_name)

    properties = [("u_color", vf.PROP_COLOR, (1.0, 1.0, 1.0, 1.0)),
                  ("u_skin_params", vf.PROP_VECTOR, params)]

    base_tex = copy_texture(texture_dir, out_dir, asset_dir, texture, texture_cache)
    if base_tex:
        properties.append(("u_texture", vf.PROP_TEXTURE, base_tex))

    if shader == "HS/Skin":
        lut = copy_texture(texture_dir, out_dir, asset_dir, SKIN_LUT, texture_cache)
        if lut:
            properties.append(("u_lut_texture", vf.PROP_TEXTURE, lut))

    safe_name = re.sub(r"[^A-Za-z0-9_.-]", "_", material_name or "material")
    material_rel = "%s/%s.mat" % (asset_dir, safe_name)
    vf.write_material(os.path.join(out_dir, "%s.mat" % safe_name),
                      material_name, shader, properties)

    print("  material %-28s shader=%-16s tex=%s" % (material_name, shader, texture))
    material_cache[material_name] = material_rel
    return material_rel


def main():
    args = parse_args()

    reset_scene()
    import_fbx(args.fbx)

    armatures = gather_armatures()
    if not armatures:
        raise SystemExit("no armature found in %s" % args.fbx)
    armature = armatures[0]

    root_name = args.name or os.path.splitext(os.path.basename(args.fbx))[0]
    asset_dir = args.asset_dir.strip("/")
    out_dir = os.path.join(args.out_dir, asset_dir)
    os.makedirs(out_dir, exist_ok=True)

    depsgraph = bpy.context.evaluated_depsgraph_get()

    root = vf.GameObjectNode(root_name)
    arm_pos, arm_rot, arm_scale = transform_of(armature.matrix_world)
    arm_node = vf.GameObjectNode(armature.name, arm_pos, arm_rot, arm_scale)
    root.children.append(arm_node)

    bone_nodes, bone_roots = build_bone_nodes(armature)
    arm_node.children.extend(bone_roots)

    material_cache = {}
    texture_cache = {}

    report = []
    for obj in [o for o in bpy.data.objects if o.type == "MESH"]:
        eval_obj, mesh, has_tangents = evaluated_mesh(obj, depsgraph)
        try:
            bone_names = used_bone_names(obj, armature)
            bone_index_of = {n: i for i, n in enumerate(bone_names)}
            vertices, indices, submeshes = build_vertices(
                obj, mesh, has_tangents, bone_index_of)
        finally:
            eval_obj.to_mesh_clear()

        if not vertices or not indices:
            continue

        chunks = list(split_by_bone_limit(vertices, indices, submeshes, bone_names))

        if obj.material_slots:
            slot_materials = [
                build_material(
                    s.material.name if s.material else "default",
                    args.texture_dir, out_dir, asset_dir, args,
                    material_cache, texture_cache)
                for s in obj.material_slots
            ]
        else:
            slot_materials = [build_material(
                "default", args.texture_dir, out_dir, asset_dir, args,
                material_cache, texture_cache)]

        for chunk_i, (cv, ci, cs, cb) in enumerate(chunks):
            suffix = "" if len(chunks) == 1 else "_split_%d" % chunk_i
            mesh_name = "%s%s" % (obj.name, suffix)
            mesh_rel = "%s/%s.%s.mesh" % (asset_dir, root_name, mesh_name)

            vf.write_mesh(
                os.path.join(args.out_dir, mesh_rel),
                mesh_name, cv, ci, cs,
                [bindpose_for(armature, b, obj) for b in cb],
                compute_bounds(cv),
            )

            # The reader pairs materials with submeshes by index, so the list
            # length must match the submesh count exactly.
            materials = [slot_materials[min(i, len(slot_materials) - 1)]
                         for i in range(len(cs))]

            pos, rot, scale = transform_of(obj.matrix_world)
            node = vf.GameObjectNode(mesh_name, pos, rot, scale)
            node.renderers.append(vf.SkinnedMeshRendererData(
                mesh_rel,
                materials,
                [bone_path(armature, b, root_name) for b in cb],
            ))
            root.children.append(node)
            report.append((mesh_name, len(cv), len(ci), len(cb)))

    go_rel = "%s/%s.go" % (asset_dir, root_name)
    vf.write_game_object(os.path.join(args.out_dir, go_rel), root)

    print("=== exported %s ===" % go_rel)
    for name, vcount, icount, bcount in report:
        print("  %-28s verts=%-6d indices=%-6d bones=%d" % (name, vcount, icount, bcount))
    print("  bones in armature: %d" % len(armature.data.bones))


if __name__ == "__main__":
    main()
