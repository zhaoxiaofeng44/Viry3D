#!/usr/bin/env python3
"""Export HoneySelect character models to Viry3D format — Unity-faithful offline pipeline.

Replaces the Blender-skeleton pipeline (fbx_to_viry3d.py). The skeleton (node
names, hierarchy, local TRS) comes from the Unity prefab YAML ground truth
(reference/<name>.json, unity_prefab_parse.py); only mesh geometry comes from
the Blender FBX dump (dump/<name>.json, blender_dump.py), converted with the
solved axis transform (reference/<name>.axis.json, solve_axis.py). Bindposes
are recomputed analytically from the YAML skeleton, so bones, weights and
bindposes are consistent by construction and shape tables apply in the exact
bone-local frames they were authored in.

Usage: python3 export_hs_model.py body [head top bot shoe hair_f_1 hair_b]
       python3 export_hs_model.py --all
Outputs into app/bin/Assets/Resources/res/model/hs/ (plus attach.json).
"""

import json
import os
import re
import shutil
import sys

import umath
import viry3d_format as vf

HERE = os.path.dirname(os.path.abspath(__file__))
VIRY3D_ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
HS_ROOT = os.path.abspath(os.path.join(HERE, "..", "..", "..", "HoneySelect"))
OUT_ASSETS = os.path.join(VIRY3D_ROOT, "app", "bin", "Assets")
ASSET_DIR = "Resources/res/model/hs"  # relative to app/bin/Assets

MAX_BONES = vf.MAX_BONES_PER_RENDERER

# The tachi stance is baked into these models' skeletons (see the comment in
# export_model): the reference scene plays it and the neck junction needs it.
POSE_MODELS = ("body", "top", "bot", "shoe")
POSE_LOCALS = os.path.join(HERE, "reference", "pose_locals.json")

# Unity shader name -> Viry3D shader; u_skin_params by material name heuristic
SHADER_MAP = {
    "Skin": "HS/Skin",
    "Kajiya": "HS/Hair",
    "Eyes": "HS/Transparent",
    "URP/Lit": "Diffuse",  # plain lit, not skin shading (shoes/UE-port garment mats)
    "8d2bb70cbf9db8d4da26e15b26e74248": "HS/Transparent",  # unlit transparent (eyes/brows/lashes)
    "0000000000000000f000000000000000": "HS/Skin",          # builtin (teeth/tongue)
}

SKIN_PARAMS = [
    ("face", (0.45, 40.0, 0.12, 0.0)),
    ("eye", (0.0, 1.0, 0.0, 0.0)),
    ("hair", (0.0, 1.0, 0.0, 0.0)),
]
DEFAULT_SKIN_PARAMS = (0.35, 30.0, 0.10, 0.0)

SKIN_LUT_SRC = os.path.join("Shader", "PILUT.png")


def load_json(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


# --- geometry helpers -----------------------------------------------------

def linear_part(m):
    return [row[:3] for row in m[:3]]


def det3(l):
    return (l[0][0] * (l[1][1] * l[2][2] - l[1][2] * l[2][1])
            - l[0][1] * (l[1][0] * l[2][2] - l[1][2] * l[2][0])
            + l[0][2] * (l[1][0] * l[2][1] - l[1][1] * l[2][0]))


def normalize3(v):
    n = (v[0] ** 2 + v[1] ** 2 + v[2] ** 2) ** 0.5
    if n == 0:
        return (0.0, 0.0, 1.0)
    return (v[0] / n, v[1] / n, v[2] / n)


def compute_bounds(vertices):
    if not vertices:
        return ((0.0, 0.0, 0.0), (0.0, 0.0, 0.0))
    xs = [v.pos[0] for v in vertices]
    ys = [v.pos[1] for v in vertices]
    zs = [v.pos[2] for v in vertices]
    lo = (min(xs), min(ys), min(zs))
    hi = (max(xs), max(ys), max(zs))
    return (tuple((lo[i] + hi[i]) * 0.5 for i in range(3)),
            tuple(hi[i] - lo[i] for i in range(3)))


def split_by_bone_limit(vertices, indices, submeshes, bone_names):
    """Yield (vertices, indices, submeshes, bone_names) chunks within the 70-bone cap."""
    if len(bone_names) <= MAX_BONES:
        yield vertices, indices, submeshes, bone_names
        return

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

    tris = []
    for slot, (first, count) in enumerate(submeshes):
        for i in range(first, first + count, 3):
            tris.append((slot, (indices[i], indices[i + 1], indices[i + 2])))

    for slot, tri in tris:
        needed = tri_bones(tri)
        if len(current_bones | needed) > MAX_BONES and current_tris:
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
                    v.tangent = src.tangent
                    if src.bone_weights:
                        v.bone_weights = src.bone_weights
                        v.bone_indices = tuple(remap.get(b, 0) for b in src.bone_indices)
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


# --- scene overrides ------------------------------------------------------

def apply_inner_overrides(node, inner_overrides):
    """Apply scene instance TRS overrides onto the prefab tree (in place)."""
    ov = inner_overrides.get(str(node["fileID"]))
    if ov:
        mods = ov["mods"]
        for p, val in mods.items():
            if p.startswith("m_LocalPosition."):
                node["pos"]["xyz".index(p[-1])] = val
            elif p.startswith("m_LocalRotation."):
                node["rot"]["xyzw".index(p[-1])] = val
            elif p.startswith("m_LocalScale."):
                node["scale"]["xyz".index(p[-1])] = val
    for c in node["children"]:
        apply_inner_overrides(c, inner_overrides)


def tree_to_node(node):
    n = vf.GameObjectNode(node["name"],
                          tuple(node["pos"]), tuple(node["rot"]), tuple(node["scale"]))
    for c in node["children"]:
        n.children.append(tree_to_node(c))
    return n


# --- materials / textures ---------------------------------------------------

def png_size(path):
    import struct
    with open(path, "rb") as f:
        head = f.read(24)
    if head[:8] != b"\x89PNG\r\n\x1a\n":
        return (0, 0)
    return struct.unpack(">II", head[16:24])


def copy_texture(asset_rel, out_dir, texture_cache, alias=None):
    """Copy a texture (converting TGA->PNG) next to the assets; write .tex sidecar."""
    if not asset_rel:
        return None
    key = alias or asset_rel
    if key in texture_cache:
        return texture_cache[key]

    src = os.path.join(HS_ROOT, "Assets", asset_rel)
    if not os.path.exists(src):
        print("  !! texture missing: %s" % asset_rel)
        texture_cache[key] = None
        return None

    base = os.path.splitext(os.path.basename(asset_rel))[0]
    if src.lower().endswith(".tga"):
        from PIL import Image
        png_name = (alias or base) + ".png"
        Image.open(src).save(os.path.join(out_dir, png_name))
    else:
        png_name = (alias or base) + os.path.splitext(src)[1]
        shutil.copyfile(src, os.path.join(out_dir, png_name))

    tex_rel = "%s/%s.tex" % (ASSET_DIR, png_name)
    w, h = png_size(os.path.join(out_dir, png_name))
    vf.write_texture_info(os.path.join(out_dir, png_name + ".tex"),
                          base, w, h, "%s/%s" % (ASSET_DIR, png_name))
    texture_cache[key] = tex_rel
    return tex_rel


def flat_normal_texture(out_dir, texture_cache):
    """A 4x4 tangent-space flat normal (128,128,255) PNG + .tex sidecar."""
    if "_flat_normal_" in texture_cache:
        return texture_cache["_flat_normal_"]
    from PIL import Image
    img = Image.new("RGB", (4, 4), (128, 128, 255))
    img.save(os.path.join(out_dir, "flat_normal.png"))
    vf.write_texture_info(os.path.join(out_dir, "flat_normal.png.tex"),
                          "flat_normal", 4, 4, "%s/flat_normal.png" % ASSET_DIR)
    rel = "%s/flat_normal.png.tex" % ASSET_DIR
    texture_cache["_flat_normal_"] = rel
    return rel


def white_texture(out_dir, texture_cache):
    """A 4x4 opaque white PNG + .tex sidecar.

    Fallback albedo for materials that have no main texture in the Unity data
    (teeth/tongue/socket shells): every ported shader samples u_texture, and an
    unbound sampler reads back undefined data — all-white on some GPUs, dark
    garbage on others. White keeps albedo = u_color.
    """
    if "_white_" in texture_cache:
        return texture_cache["_white_"]
    from PIL import Image
    img = Image.new("RGB", (4, 4), (255, 255, 255))
    img.save(os.path.join(out_dir, "white.png"))
    vf.write_texture_info(os.path.join(out_dir, "white.png.tex"),
                          "white", 4, 4, "%s/white.png" % ASSET_DIR)
    rel = "%s/white.png.tex" % ASSET_DIR
    texture_cache["_white_"] = rel
    return rel


def skin_params_for(mat_name):
    lowered = (mat_name or "").lower()
    for key, params in SKIN_PARAMS:
        if key in lowered:
            return params
    return DEFAULT_SKIN_PARAMS


def build_material(mat_guid, materials, out_dir, material_cache, texture_cache):
    """Emit a .mat for one Unity material guid; return its relative path."""
    if mat_guid in material_cache:
        return material_cache[mat_guid]

    um = materials.get(mat_guid)
    if um is None:
        print("  !! unknown material guid %s, using default skin" % mat_guid)
        um = {"name": "default", "shader_name": "Skin", "textures": {}}

    shader = SHADER_MAP.get(um["shader_name"], "HS/Skin")

    # u_color only applies to opaque lit shaders (HS/Skin, Diffuse) where it is a
    # genuine base tint (tongue red, teeth off-white). For decal/hair shaders the
    # texture must dominate and a tinted u_color corrupts them (the Kajiya hair
    # magenta _Color is a sheen param; the MatTest red is a debug placeholder).
    if shader in ("HS/Skin", "Diffuse"):
        base_color = tuple(um.get("colors", {}).get("_Color") or um.get("colors", {}).get("_BaseColor") or [1.0, 1.0, 1.0, 1.0])
    else:
        base_color = (1.0, 1.0, 1.0, 1.0)
    # MatTest is the eye-socket interior shell spanning the whole eye region and
    # drawing last in slot order. The real "Eyes" shader composites the socket
    # with cull-front + parallax; this simplified stack has the opaque-textured
    # eye-white layer covering the same area, so the shell must not be visible —
    # alpha 0 keeps it from blanketing the iris/white layers.
    if um["name"] == "MatTest":
        base_color = (base_color[0], base_color[1], base_color[2], 0.0)
    properties = [("u_color", vf.PROP_COLOR, base_color),
                  ("u_skin_params", vf.PROP_VECTOR, skin_params_for(um["name"]))]

    tex_info = um["textures"].get("_MainTex") or um["textures"].get("_BaseMap") or {}
    tex_rel = copy_texture(tex_info.get("asset", ""), out_dir, texture_cache)
    if not tex_rel:
        # no main texture in the Unity data (teeth/tongue/MatTest): bind white
        # so the shader never samples an unbound u_texture (undefined readback)
        tex_rel = white_texture(out_dir, texture_cache)
    if tex_rel:
        properties.append(("u_texture", vf.PROP_TEXTURE, tex_rel))

    if shader == "HS/Skin":
        lut_rel = copy_texture(SKIN_LUT_SRC, out_dir, texture_cache, alias="skin_lut")
        if lut_rel:
            properties.append(("u_lut_texture", vf.PROP_TEXTURE, lut_rel))
        # normal map for surface detail (Unity _NormalTex); fall back to a
        # flat normal so the shader always has a valid tangent-space source
        nrm_info = um["textures"].get("_NormalTex") or {}
        nrm_rel = copy_texture(nrm_info.get("asset", ""), out_dir, texture_cache)
        if not nrm_rel:
            nrm_rel = flat_normal_texture(out_dir, texture_cache)
        if nrm_rel:
            properties.append(("u_normal_map", vf.PROP_TEXTURE, nrm_rel))

    safe_name = re.sub(r"[^A-Za-z0-9_.-]", "_", um["name"] or "material")
    vf.write_material(os.path.join(out_dir, safe_name + ".mat"),
                      um["name"], shader, properties)
    mat_rel = "%s/%s.mat" % (ASSET_DIR, safe_name)
    print("  material %-16s shader=%-14s tex=%s"
          % (um["name"], shader, os.path.basename(tex_info.get("asset", "") or "-")))
    material_cache[mat_guid] = mat_rel
    return mat_rel


# --- per-model export -------------------------------------------------------

def export_model(name, attach, materials):
    import ref_common
    ref, inst = ref_common.load_effective_ref(name)   # display tree (overrides applied)
    ref_raw = ref_common.load_raw_ref(name)           # raw tree (matches the FBX)
    axis = load_json(os.path.join(HERE, "reference", name + ".axis.json"))
    dump = load_json(ref_common.dump_path_for(ref))

    out_dir = os.path.join(OUT_ASSETS, ASSET_DIR)
    os.makedirs(out_dir, exist_ok=True)

    root_tree = ref["root"]
    mat_override = {int(k): v["guid"] for k, v in (inst["material_overrides"] if inst else {}).items()}

    # raw tree worlds (for mesh placement ground truth)
    raw_worlds = {}
    def walk_raw(node, parent_m, parent_path):
        m = umath.mat_mul(parent_m, umath.trs(node["pos"], node["rot"], node["scale"]))
        path = parent_path + "/" + node["name"] if parent_path else node["name"]
        raw_worlds[path] = m
        for c in node["children"]:
            walk_raw(c, m, path)
    walk_raw(ref_raw["root"], umath.identity(), "")

    # rigid raw->display skeleton delta (identity unless the scene re-poses the rig)
    T, dev = ref_common.override_delta(ref_raw, ref)
    if dev > 1e-3:
        print("  !! override delta not rigid (dev %.4g) — skeleton override hits interior bones" % dev)

    # world matrices from the (override-applied) tree
    worlds = {}  # path -> matrix ; name -> matrix for unique names
    def walk(node, parent_m, parent_path):
        m = umath.mat_mul(parent_m, umath.trs(node["pos"], node["rot"], node["scale"]))
        path = parent_path + "/" + node["name"] if parent_path else node["name"]
        worlds[path] = m
        worlds.setdefault(("name", node["name"]), m)
        for c in node["children"]:
            walk(c, m, path)
    walk(root_tree, umath.identity(), "")

    # Shared rotation/scale + per-model translation (see solve_axis.py).
    md = load_json(os.path.join(HERE, "reference", "mesh_map.json"))
    M_direct = umath.axis_matrix4(md["C"], md["scale"], axis["mesh_translate"])
    go_root = tree_to_node(root_tree)

    texture_cache = {}
    material_cache = {}
    report = []

    for renderer in ref["renderers"]:
        mesh_entry = next((m for m in dump["meshes"] if m["name"] == renderer["node_name"]), None)
        if mesh_entry is None and len(dump["meshes"]) == 1:
            mesh_entry = dump["meshes"][0]
        if mesh_entry is None:
            print("  !! no dump mesh for renderer node %s" % renderer["node_name"])
            continue

        mesh_world_u = worlds.get(renderer["node_path"])
        if mesh_world_u is None:
            raise RuntimeError("renderer path %s not in tree" % renderer["node_path"])
        mesh_world_b = mesh_entry["world"]

        # vertex conversion:
        #   blender mesh-local (== FBX file verts) -> M_direct (unity raw space)
        #   -> T (display space, scene re-pose delta) -> SMR-node local
        conv = umath.mat_mul(umath.mat_inverse(mesh_world_u),
                             umath.mat_mul(T, M_direct))
        L = linear_part(conv)
        det = det3(L)
        flip = det < 0

        bone_names = [b["name"] for b in renderer["bones"]]
        bone_index = {n: i for i, n in enumerate(bone_names)}
        bone_path_of = {b["name"]: b["path"] for b in renderer["bones"]}
        bone_world_of = {}
        for b in renderer["bones"]:
            m = worlds.get(("name", b["name"]))
            if m is None:
                raise RuntimeError("bone %s not in prefab tree" % b["name"])
            bone_world_of[b["name"]] = m

        # build vertices
        n_out = mesh_entry["vertex_count"]
        positions = mesh_entry["positions"]
        normals = mesh_entry["normals"]
        uvs = mesh_entry["uvs"]
        tangents = mesh_entry["tangents"]
        weights = mesh_entry["weights"]

        vertices = []
        unweighted = 0
        for i in range(n_out):
            p = umath.transform_point(conv, positions[i * 3: i * 3 + 3])
            n = normalize3(umath.transform_dir(conv, normals[i * 3: i * 3 + 3]))
            uv = (uvs[i * 2], 1.0 - uvs[i * 2 + 1])
            v = vf.Vertex(p, uv, n)
            if tangents:
                t = tangents[i * 4: i * 4 + 4]
                tn = normalize3(umath.transform_dir(conv, t[:3]))
                v.tangent = (tn[0], tn[1], tn[2], t[3] * (1.0 if det > 0 else -1.0))
            ws = [(bone_index[g], w) for g, w in weights[i] if g in bone_index and w > 0]
            if not ws:
                unweighted += 1
                ws = [(0, 1.0)]
            ws.sort(key=lambda x: -x[1])
            ws = ws[:4]
            total = sum(w for _, w in ws)
            ws = [(b, w / total) for b, w in ws]
            v.bone_weights = tuple([w for _, w in ws] + [0.0] * (4 - len(ws)))
            v.bone_indices = tuple([b for b, _ in ws] + [0] * (4 - len(ws)))
            vertices.append(v)

        # indices per material slot (submesh). Winding rule: the engine's
        # effective front face DISAGREES with the authored vertex normals
        # (proven by the previous working assets: winding flipped w.r.t.
        # normals). Blender source triangles agree with their normals, so the
        # flip decision is the inverse of the reflection sign: flip exactly
        # when det > 0, leaving det < 0 maps unflipped. Getting this backwards
        # renders the mesh inside-out.
        flip_winding = det > 0
        slot_ids = sorted(int(k) for k in mesh_entry["tris_by_material"].keys())
        slot_count = max(1, (max(slot_ids) + 1) if slot_ids else 1)
        per_slot = [[] for _ in range(slot_count)]
        for k, tri_idx in mesh_entry["tris_by_material"].items():
            slot = min(int(k), slot_count - 1)
            for j in range(0, len(tri_idx), 3):
                a, b, c = tri_idx[j], tri_idx[j + 1], tri_idx[j + 2]
                per_slot[slot] += [a, c, b] if flip_winding else [a, b, c]
        indices = []
        submeshes = []
        for slot_indices in per_slot:
            submeshes.append((len(indices), len(slot_indices)))
            indices += slot_indices

        # slot materials: scene override > prefab default
        prefab_mats = [m["guid"] for m in renderer["materials"]]
        slot_guids = []
        for i in range(slot_count):
            slot_guids.append(mat_override.get(i) or (prefab_mats[i] if i < len(prefab_mats) else ""))
        slot_mats = [build_material(g, materials, out_dir, material_cache, texture_cache)
                     for g in slot_guids]

        chunks = list(split_by_bone_limit(vertices, indices, submeshes, bone_names))
        mesh_base = renderer["node_name"]
        for ci, (cv, cidx, cs, cb) in enumerate(chunks):
            suffix = "" if len(chunks) == 1 else "_split_%d" % ci
            mesh_name = mesh_base + suffix
            mesh_rel = "%s/%s.%s.mesh" % (ASSET_DIR, name, mesh_name)
            # bindpose pairs with the display skeleton + the (already T-shifted)
            # stored vertices: skinned rest = MU_d @ inv(MU_d) @ T @ v = T @ v.
            bindposes = []
            for bn in cb:
                bp = umath.mat_mul(umath.mat_inverse(bone_world_of[bn]), mesh_world_u)
                bindposes.append(bp)
            vf.write_mesh(os.path.join(OUT_ASSETS, mesh_rel),
                          mesh_name, cv, cidx, cs, bindposes, compute_bounds(cv))

            mats = [slot_mats[min(i, len(slot_mats) - 1)] for i in range(len(cs))]
            node = vf.GameObjectNode(mesh_name)  # identity; SMR node carries placement
            node.renderers.append(vf.SkinnedMeshRendererData(
                mesh_rel, mats, [bone_path_of[b] for b in cb]))
            # attach chunk under the SMR's own node in the go tree
            smr_node = find_node(go_root, renderer["node_path"])
            smr_node.children.append(node)
            report.append((mesh_name, len(cv), len(cidx), len(cb), len(bindposes)))

        if unweighted:
            print("  !! %d vertices had no weights (bound to bone 0)" % unweighted)

    # Bake the tachi stance into the written skeleton. The reference Unity scene
    # plays tachi_pose06 on the character and the head/neck junction is tuned
    # for that stance. Bindposes were computed above from the DISPLAY (bind)
    # tree, so rest-pose skinning still reproduces the mesh, deformed by the
    # pose — exactly like playing the clip at runtime.
    if name in POSE_MODELS and os.path.exists(POSE_LOCALS):
        pose = json.load(open(POSE_LOCALS))["bones"]
        applied = 0
        def apply_pose(node):
            nonlocal applied
            p = pose.get(node.name)
            if p is not None:
                node.local_pos = tuple(p["pos"])
                node.local_rot = tuple(p["rot"])
                node.local_scale = tuple(p["scale"])
                applied += 1
            for c in node.children:
                apply_pose(c)
        apply_pose(go_root)
        print("  baked tachi pose into %d bones" % applied)

    go_rel = "%s/%s.go" % (ASSET_DIR, name)
    vf.write_game_object(os.path.join(OUT_ASSETS, go_rel), go_root)
    print("=== %s.go ===" % name)
    for name_, vc, ic, bc, bpc in report:
        print("  %-24s verts=%-6d indices=%-7d bones=%d bindposes=%d" % (name_, vc, ic, bc, bpc))


def find_node(root, path):
    parts = path.split("/")
    node = root
    for p in parts[1:]:
        node = next(c for c in node.children if c.name == p)
    return node


def main():
    args = sys.argv[1:]
    if not args or args == ["--all"]:
        args = ["body", "head", "top", "bot", "shoe", "hair_f_1", "hair_b"]

    attach = load_json(os.path.join(HERE, "reference", "attach.json"))
    materials = load_json(os.path.join(HERE, "reference", "materials.json"))

    # backup current assets once
    out_dir = os.path.join(OUT_ASSETS, ASSET_DIR)
    if os.path.isdir(out_dir) and not os.path.isdir(out_dir + ".bak_newpipeline"):
        shutil.copytree(out_dir, out_dir + ".bak_newpipeline")
        print("backed up existing hs assets to %s.bak_newpipeline" % ASSET_DIR)

    for name in args:
        export_model(name, attach, materials)

    # runtime attach info: keep only what the demo needs
    runtime_attach = {"instances": [], "lights": []}
    for inst in attach["instances"]:
        if inst["prefab"] in ("body", "head", "top", "bot", "shoe", "hair_f_1", "hair_b"):
            runtime_attach["instances"].append({
                "prefab": inst["prefab"],
                "parent": inst["parent"],
                "parent_path": inst["parent_path"],
                "pos": inst["pos"], "rot": inst["rot"], "scale": inst["scale"],
            })
    for obj in attach["scene_objects"]:
        if obj["name"] in ("MainLight", "Spot", "Point1", "Point2"):
            runtime_attach["lights"].append(obj)
    with open(os.path.join(out_dir, "attach.json"), "w", encoding="utf-8") as f:
        json.dump(runtime_attach, f, indent=1)
    print("attach.json written")


if __name__ == "__main__":
    main()
