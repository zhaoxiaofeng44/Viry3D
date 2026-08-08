#!/usr/bin/env python3
"""Parse the HoneySelect Unity project's prefabs / scene / materials into JSON
reference data. This is the ground truth for the offline Viry3D exporter:
Unity-space node trees (names + local TRS), SkinnedMeshRenderer bone lists,
mesh asset guids, and the scene-level attach information (head -> body bone,
hair -> head, clothes -> player root).

No Unity Editor involved: prefab/scene/mat files are YAML, .meta files give
guid -> asset path.

Outputs into tool/fbx_export/reference/:
  <prefab>.json   one per prefab: node tree + renderer info
  attach.json     scene instance placement / parenting
  materials.json  guid -> parsed material (shader, textures, colors, floats)
"""

import json
import os
import re
import sys
import yaml

HS_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", "..", "HoneySelect"))
OUT_DIR = os.path.join(os.path.dirname(__file__), "reference")

DOC_RE = re.compile(r"^--- !u!(\d+) &(\d+)( stripped)?\s*$", re.M)

# Unity class ids we care about
CID_GAMEOBJECT = 1
CID_TRANSFORM = 4
CID_PREFAB_INSTANCE = 1001
CID_SKINNED_MESH_RENDERER = 137
CID_MATERIAL = 21


def parse_unity_yaml(path):
    """Return dict fileID -> {class_id, stripped, type_name, data}."""
    with open(path, encoding="utf-8") as f:
        text = f.read()
    docs = {}
    matches = list(DOC_RE.finditer(text))
    for i, m in enumerate(matches):
        class_id = int(m.group(1))
        file_id = int(m.group(2))
        stripped = bool(m.group(3))
        end = matches[i + 1].start() if i + 1 < len(matches) else len(text)
        body = text[m.end():end]
        try:
            data = yaml.safe_load(body)
        except yaml.YAMLError as e:
            raise RuntimeError("YAML parse failed in %s doc %d: %s" % (path, file_id, e))
        if not isinstance(data, dict) or len(data) != 1:
            continue
        type_name = next(iter(data))
        docs[file_id] = {
            "class_id": class_id,
            "stripped": stripped,
            "type": type_name,
            "data": data[type_name],
        }
    return docs


def build_guid_map(assets_root):
    """guid -> project-relative asset path, from .meta files."""
    guid_map = {}
    for dirpath, _dirs, files in os.walk(assets_root):
        for fn in files:
            if not fn.endswith(".meta"):
                continue
            meta = os.path.join(dirpath, fn)
            with open(meta, encoding="utf-8", errors="replace") as f:
                for line in f:
                    if line.startswith("guid:"):
                        guid = line.split(":", 1)[1].strip()
                        rel = os.path.relpath(meta[: -len(".meta")], assets_root)
                        guid_map[guid] = rel
                        break
    return guid_map


def v3(d):
    return [float(d["x"]), float(d["y"]), float(d["z"])]


def v4(d):
    return [float(d["x"]), float(d["y"]), float(d["z"]), float(d["w"])]


class PrefabModel:
    def __init__(self, docs):
        self.docs = docs
        self.transforms = {fid: d for fid, d in docs.items()
                           if d["class_id"] == CID_TRANSFORM and not d["stripped"]}
        self.gameobjects = {fid: d for fid, d in docs.items()
                            if d["class_id"] == CID_GAMEOBJECT}
        self.smrs = {fid: d for fid, d in docs.items()
                     if d["class_id"] == CID_SKINNED_MESH_RENDERER}

    def go_name(self, go_fid):
        go = self.gameobjects.get(go_fid)
        return go["data"]["m_Name"] if go else "<unknown>"

    def transform_go(self, t_fid):
        t = self.transforms.get(t_fid)
        if not t:
            return None
        return t["data"]["m_GameObject"]["fileID"]

    def node_path(self, t_fid):
        """Slash path from the prefab root, root name included (matches .go convention)."""
        names = []
        fid = t_fid
        while fid:
            t = self.transforms.get(fid)
            if not t:
                break
            names.append(self.go_name(t["data"]["m_GameObject"]["fileID"]))
            fid = t["data"]["m_Father"]["fileID"]
        return "/".join(reversed(names))

    def node_tree(self, t_fid=None):
        if t_fid is None:
            roots = [fid for fid, t in self.transforms.items()
                     if t["data"]["m_Father"]["fileID"] == 0]
            if len(roots) != 1:
                raise RuntimeError("expected exactly 1 root transform, got %d" % len(roots))
            t_fid = roots[0]
        t = self.transforms[t_fid]["data"]
        node = {
            "name": self.go_name(t["m_GameObject"]["fileID"]),
            "pos": v3(t["m_LocalPosition"]),
            "rot": v4(t["m_LocalRotation"]),
            "scale": v3(t["m_LocalScale"]),
            "fileID": t_fid,
            "children": [],
        }
        for child in t["m_Children"]:
            node["children"].append(self.node_tree(child["fileID"]))
        return node

    def renderer_info(self, guid_map):
        out = []
        for _fid, smr in self.smrs.items():
            d = smr["data"]
            go_fid = d["m_GameObject"]["fileID"]
            # transform of this gameobject
            t_fid = None
            for tfid, t in self.transforms.items():
                if t["data"]["m_GameObject"]["fileID"] == go_fid:
                    t_fid = tfid
                    break
            mesh_ref = d["m_Mesh"]
            mesh_guid = mesh_ref.get("guid", "")
            bones = []
            for b in d["m_Bones"]:
                bfid = b["fileID"]
                bones.append({
                    "fileID": bfid,
                    "name": self.go_name(self.transform_go(bfid)),
                    "path": self.node_path(bfid),
                })
            mats = []
            for mref in d["m_Materials"]:
                mguid = mref.get("guid", "")
                mats.append({"guid": mguid, "asset": guid_map.get(mguid, "")})
            out.append({
                "node_path": self.node_path(t_fid) if t_fid else "",
                "node_name": self.go_name(go_fid),
                "mesh_fileID": mesh_ref.get("fileID", 0),
                "mesh_guid": mesh_guid,
                "mesh_asset": guid_map.get(mesh_guid, ""),
                "bones": bones,
                "materials": mats,
            })
        return out


def parse_material(path, guid_map, shader_names):
    docs = parse_unity_yaml(path)
    for _fid, d in docs.items():
        if d["class_id"] != CID_MATERIAL:
            continue
        m = d["data"]
        shader_guid = m.get("m_Shader", {}).get("guid", "")
        props = m.get("m_SavedProperties", {})
        textures = {}
        for entry in props.get("m_TexEnvs", []) or []:
            for slot, val in entry.items():
                tex = val.get("m_Texture", {})
                if tex.get("guid"):
                    textures[slot] = {"guid": tex["guid"],
                                      "asset": guid_map.get(tex["guid"], "")}
        floats = {}
        for entry in props.get("m_Floats", []) or []:
            floats.update({k: float(v) for k, v in entry.items()})
        colors = {}
        for entry in props.get("m_Colors", []) or []:
            colors.update({k: [float(v["r"]), float(v["g"]), float(v["b"]), float(v["a"])]
                           for k, v in entry.items()})
        return {
            "name": m.get("m_Name", ""),
            "shader_guid": shader_guid,
            "shader_name": shader_names.get(shader_guid, shader_guid),
            "keywords": m.get("m_ShaderKeywords", "") or "",
            "textures": textures,
            "floats": floats,
            "colors": colors,
        }
    return None


def parse_scene(scene_path, prefab_models, guid_map):
    docs = parse_unity_yaml(scene_path)

    # stripped transforms: stripped fileID -> (prefab guid, source transform fileID)
    stripped = {}
    for fid, d in docs.items():
        if d["class_id"] == CID_TRANSFORM and d["stripped"]:
            cso = d["data"]["m_CorrespondingSourceObject"]
            stripped[fid] = (cso.get("guid", ""), cso.get("fileID", 0))

    # scene gameobjects / transforms for regular objects (e.g. Player)
    scene_transforms = {fid: d for fid, d in docs.items()
                        if d["class_id"] == CID_TRANSFORM and not d["stripped"]}
    scene_gos = {fid: d for fid, d in docs.items() if d["class_id"] == CID_GAMEOBJECT}

    def scene_go_name(go_fid):
        go = scene_gos.get(go_fid)
        return go["data"]["m_Name"] if go else "<unknown>"

    def transform_name(tfid):
        if tfid in stripped:
            guid, src_fid = stripped[tfid]
            model = prefab_models.get(guid)
            if model:
                return "%s:%s" % (model.prefab_name, model.go_name(model.transform_go(src_fid)))
            return "<stripped>"
        t = scene_transforms.get(tfid)
        return scene_go_name(t["data"]["m_GameObject"]["fileID"]) if t else "<none>"

    # guid -> prefab name for instances
    guid_to_name = {g: m.prefab_name for g, m in prefab_models.items()}

    instances = []
    for fid, d in docs.items():
        if d["class_id"] != CID_PREFAB_INSTANCE:
            continue
        data = d["data"]
        mod = data["m_Modification"]
        src_guid = data["m_SourcePrefab"].get("guid", "")
        name = guid_to_name.get(src_guid, src_guid)
        parent_fid = mod["m_TransformParent"]["fileID"]

        props = {}
        for m in mod["m_Modifications"]:
            props.setdefault(m["target"].get("fileID", 0), {})[m["propertyPath"]] = m.get("value", "")

        # root transform TRS: only mods targeting the prefab's ROOT transform
        model = prefab_models.get(src_guid)
        root_tfid = model.node_tree()["fileID"] if model else None
        root_kv = props.get(root_tfid, {})
        trs = {"pos": [0, 0, 0], "rot": [0, 0, 0, 1], "scale": [1, 1, 1]}
        for p, val in root_kv.items():
            if p.startswith("m_LocalPosition."):
                trs["pos"]["xyz".index(p[-1])] = float(val)
            elif p.startswith("m_LocalRotation."):
                trs["rot"]["xyzw".index(p[-1])] = float(val)
            elif p.startswith("m_LocalScale."):
                trs["scale"]["xyz".index(p[-1])] = float(val)

        # non-root local TRS overrides (e.g. hair offsets inside the prefab),
        # keyed by source transform fileID to survive duplicate node names
        inner_overrides = {}
        for target, kv in props.items():
            if target == root_tfid:
                continue
            node_trs = {}
            for p, val in kv.items():
                if p.startswith(("m_LocalPosition.", "m_LocalRotation.", "m_LocalScale.")):
                    node_trs[p] = float(val)
            if node_trs:
                node_name = model.go_name(model.transform_go(target)) if model else ""
                inner_overrides[str(target)] = {"name": node_name, "mods": node_trs}

        # material overrides: need objectReference, re-walk modifications
        mat_overrides = {}
        for m in mod["m_Modifications"]:
            p = m["propertyPath"]
            if p.startswith("m_Materials.Array.data["):
                idx = int(p[len("m_Materials.Array.data["):-1])
                oguid = m.get("objectReference", {}).get("guid", "")
                if oguid:
                    mat_overrides[idx] = {"guid": oguid, "asset": guid_map.get(oguid, "")}

        # parent bone path when parented inside another prefab (e.g. head -> cf_J_Head_s)
        parent_path = ""
        if parent_fid in stripped:
            pguid, src_fid = stripped[parent_fid]
            pmodel = prefab_models.get(pguid)
            if pmodel:
                parent_path = pmodel.node_path(src_fid)

        instances.append({
            "prefab": name,
            "prefab_guid": src_guid,
            "parent_fileID": parent_fid,
            "parent": transform_name(parent_fid),
            "parent_path": parent_path,
            "pos": trs["pos"], "rot": trs["rot"], "scale": trs["scale"],
            "inner_overrides": inner_overrides,
            "material_overrides": mat_overrides,
        })

    # regular scene objects of interest (Player, lights)
    scene_objects = []
    for fid, t in scene_transforms.items():
        go_fid = t["data"]["m_GameObject"]["fileID"]
        name = scene_go_name(go_fid)
        if name in ("Player", "MainLight", "Spot", "Point1", "Point2", "Background"):
            scene_objects.append({
                "name": name,
                "pos": v3(t["data"]["m_LocalPosition"]),
                "rot": v4(t["data"]["m_LocalRotation"]),
                "scale": v3(t["data"]["m_LocalScale"]),
            })

    return {"instances": instances, "scene_objects": scene_objects}


def main():
    assets = os.path.join(HS_ROOT, "Assets")
    os.makedirs(OUT_DIR, exist_ok=True)

    print("building guid map ...")
    guid_map = build_guid_map(assets)
    print("  %d guids" % len(guid_map))

    # shader guid -> shader name (from .shader meta + shader file first line)
    shader_names = {}
    for guid, rel in guid_map.items():
        if rel.endswith(".shader"):
            shader_names[guid] = os.path.splitext(os.path.basename(rel))[0]
    shader_names["933532a4fcc9baf4fa0491de14d08ed7"] = "URP/Lit"

    prefab_names = sorted(
        os.path.splitext(f)[0]
        for f in os.listdir(os.path.join(assets, "Prefabs", "Human"))
        if f.endswith(".prefab"))
    prefab_models = {}
    for name in prefab_names:
        path = os.path.join(assets, "Prefabs", "Human", name + ".prefab")
        if not os.path.exists(path):
            print("  !! missing prefab: %s" % path)
            continue
        docs = parse_unity_yaml(path)
        model = PrefabModel(docs)
        # find this prefab's own guid
        prefab_guid = ""
        meta = path + ".meta"
        with open(meta, encoding="utf-8") as f:
            for line in f:
                if line.startswith("guid:"):
                    prefab_guid = line.split(":", 1)[1].strip()
                    break
        model.prefab_guid = prefab_guid
        model.prefab_name = name
        prefab_models[prefab_guid] = model

        tree = model.node_tree()
        renderers = model.renderer_info(guid_map)
        out = {
            "name": name,
            "prefab": "Assets/Prefabs/Human/%s.prefab" % name,
            "guid": prefab_guid,
            "root": tree,
            "renderers": renderers,
        }
        out_path = os.path.join(OUT_DIR, name + ".json")
        with open(out_path, "w", encoding="utf-8") as f:
            json.dump(out, f, indent=1, ensure_ascii=False)
        n_bones = sum(len(r["bones"]) for r in renderers)
        print("  %s: %d renderers, %d bones, mesh=%s"
              % (name, len(renderers), n_bones,
                 ", ".join(r["mesh_asset"] for r in renderers)))

    # materials: all .mat under Assets
    materials = {}
    for guid, rel in guid_map.items():
        if not rel.endswith(".mat"):
            continue
        parsed = parse_material(os.path.join(assets, rel), guid_map, shader_names)
        if parsed:
            materials[guid] = parsed
    with open(os.path.join(OUT_DIR, "materials.json"), "w", encoding="utf-8") as f:
        json.dump(materials, f, indent=1, ensure_ascii=False)
    print("  materials: %d parsed" % len(materials))

    # scene attach info
    scene = parse_scene(os.path.join(assets, "Export.unity"), prefab_models, guid_map)
    with open(os.path.join(OUT_DIR, "attach.json"), "w", encoding="utf-8") as f:
        json.dump(scene, f, indent=1, ensure_ascii=False)
    print("  scene instances:")
    for inst in scene["instances"]:
        print("    %-8s parent=%-24s pos=%s rot=%s scale=%s mats=%s"
              % (inst["prefab"], inst["parent"], inst["pos"], inst["rot"],
                 inst["scale"], list(inst["material_overrides"].values())))


if __name__ == "__main__":
    main()
