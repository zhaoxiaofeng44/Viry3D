"""Runs INSIDE Blender headless: dump one FBX's armatures + skinned meshes to JSON.

Usage:
  blender -b --factory-startup -noaudio --python blender_dump.py -- <in.fbx> <out.json>

Geometry is dumped in each mesh object's LOCAL space, world matrix alongside;
downstream (solve_axis.py / export_hs_model.py) performs the axis conversion.
Bone positions are armature-space head positions + armature world matrix.
"""

import json
import sys

import bpy


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def mat_rows(m):
    return [[round(c, 9) for c in row] for row in m]


def main():
    argv = sys.argv[sys.argv.index("--") + 1:]
    fbx_path, out_path = argv[0], argv[1]

    reset_scene()
    bpy.ops.import_scene.fbx(filepath=fbx_path)

    data = {"fbx": fbx_path, "armatures": [], "meshes": []}

    for obj in bpy.data.objects:
        if obj.type == "ARMATURE":
            bones = []
            for b in obj.data.bones:
                bones.append({
                    "name": b.name,
                    "parent": b.parent.name if b.parent else "",
                    "head_local": [round(c, 9) for c in b.head_local],
                })
            data["armatures"].append({
                "name": obj.name,
                "world": mat_rows(obj.matrix_world),
                "bones": bones,
            })

    for obj in bpy.data.objects:
        if obj.type != "MESH":
            continue
        if not obj.vertex_groups:
            continue  # skip non-skinned helper meshes

        mesh = obj.data  # base mesh; armature is at rest pose so this IS the bind geometry
        mesh.calc_loop_triangles()

        uv_layer = mesh.uv_layers.active
        has_tangent = False
        if uv_layer is not None:
            try:
                mesh.calc_tangents(uvmap=uv_layer.name)
                has_tangent = True
            except Exception:
                has_tangent = False

        # split-vertex build: one output vertex per unique (vertex, uv, normal)
        verts = []          # flat position xyz
        normals = []        # flat xyz per output vertex
        uvs = []            # flat uv per output vertex
        tangents = []       # flat xyzw
        weights = []        # per output vertex [(group_name, w), ...]
        tris = []           # per material: flat output indices
        vmap = {}

        group_names = [g.name for g in obj.vertex_groups]
        src_weights = []
        for v in mesh.vertices:
            src_weights.append([(group_names[g.group], g.weight) for g in v.groups])

        corner_normals = None
        if hasattr(mesh, "corner_normals") and uv_layer is not None:
            try:
                corner_normals = mesh.corner_normals
            except Exception:
                corner_normals = None

        def loop_normal(li, vi):
            if corner_normals is not None and len(corner_normals) > li:
                n = corner_normals[li].vector
                return (n.x, n.y, n.z)
            n = mesh.vertices[vi].normal
            return (n.x, n.y, n.z)

        def loop_uv(li):
            if uv_layer is None:
                return (0.0, 0.0)
            uv = uv_layer.data[li].uv
            return (uv.x, uv.y)

        def loop_tangent(li):
            if not has_tangent:
                return None
            t = mesh.loops[li].tangent
            s = mesh.loops[li].bitangent_sign
            return (t.x, t.y, t.z, s)

        tris_by_mat = {}
        for tri in mesh.loop_triangles:
            for li, vi in zip(tri.loops, tri.vertices):
                uv = loop_uv(li)
                nrm = loop_normal(li, vi)
                key = (vi, round(uv[0], 6), round(uv[1], 6),
                       round(nrm[0], 4), round(nrm[1], 4), round(nrm[2], 4))
                oi = vmap.get(key)
                if oi is None:
                    oi = len(vmap)
                    vmap[key] = oi
                    p = mesh.vertices[vi].co
                    verts.extend((round(p.x, 7), round(p.y, 7), round(p.z, 7)))
                    uvs.extend((round(uv[0], 6), round(uv[1], 6)))
                    normals.extend((round(nrm[0], 6), round(nrm[1], 6), round(nrm[2], 6)))
                    t = loop_tangent(li)
                    if t:
                        tangents.extend((round(t[0], 6), round(t[1], 6), round(t[2], 6), round(t[3], 1)))
                    weights.append(src_weights[vi])
                tris_by_mat.setdefault(tri.material_index, []).append(oi)

        entry = {
            "name": obj.name,
            "world": mat_rows(obj.matrix_world),
            "vertex_count": len(vmap),
            "positions": verts,
            "normals": normals,
            "uvs": uvs,
            "tangents": tangents,
            "weights": weights,
            "materials": [ms.material.name if ms.material else "" for ms in obj.material_slots],
            "tris_by_material": {str(k): v for k, v in sorted(tris_by_mat.items())},
        }
        data["meshes"].append(entry)

    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(data, f)
    print("DUMPED %s: %d armatures, %d skinned meshes"
          % (fbx_path, len(data["armatures"]), len(data["meshes"])))


main()
