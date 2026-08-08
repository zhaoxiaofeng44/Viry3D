"""Shared reference-data loading: prefab tree with scene-instance overrides applied.

The scene (Export.unity) re-poses some prefab-internal nodes (e.g. head's
p_cf_head_01 skeleton root, shoe's Root_F scale). Every consumer (axis solver,
exporter, verifier) must work against the SAME effective tree, or mesh and
skeleton diverge by exactly the override delta.
"""

import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))


def load_json(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def apply_inner_overrides(node, inner_overrides):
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


def load_effective_ref(name):
    """Return (ref, instance): prefab JSON with the scene instance's inner TRS
    overrides applied to the node tree, and the scene instance itself (or None).
    """
    ref = load_json(os.path.join(HERE, "reference", name + ".json"))
    normalize_root(ref)
    attach = load_json(os.path.join(HERE, "reference", "attach.json"))
    inst = next((i for i in attach["instances"] if i["prefab"] == name), None)
    if inst:
        apply_inner_overrides(ref["root"], inst["inner_overrides"])
    return ref, inst


def load_raw_ref(name):
    """Prefab JSON exactly as parsed (no scene overrides), with the root node's
    baked scene placement stripped for garments."""
    ref = load_json(os.path.join(HERE, "reference", name + ".json"))
    normalize_root(ref)
    return ref


# These prefabs were authored with the scene placement baked into the prefab
# ROOT node (top/bot carry pos(-0.326,-0.945,0.064) + rot +90degY). All parts
# must share the body's frame, so the root is normalized to identity.
NORMALIZE_ROOT = ("top", "bot")


def normalize_root(ref):
    if ref["name"] in NORMALIZE_ROOT:
        root = ref["root"]
        root["pos"] = [0.0, 0.0, 0.0]
        root["rot"] = [0.0, 0.0, 0.0, 1.0]
        root["scale"] = [1.0, 1.0, 1.0]


def override_delta(ref_raw, ref_eff):
    """Rigid transform mapping the RAW skeleton onto the override-applied
    (display) skeleton: T = world_eff(root bone) @ inv(world_raw(root bone)).

    Valid only when the scene overrides touch skeleton-root ancestors, i.e. the
    per-bone delta is constant; returns (T, max_deviation). Callers must check
    max_deviation is tiny, otherwise the mesh correction is not a single rigid
    transform and this pipeline needs per-bone handling.
    """
    import umath
    raw = umath.node_world_matrices(ref_raw["root"])
    eff = umath.node_world_matrices(ref_eff["root"])
    bones = ref_raw["renderers"][0]["bones"]
    T = None
    max_dev = 0.0
    for b in bones:
        name = b["name"]
        if name not in raw or name not in eff:
            continue
        d = umath.mat_mul(eff[name][0], umath.mat_inverse(raw[name][0]))
        if T is None:
            T = d
        else:
            for i in range(4):
                for j in range(4):
                    max_dev = max(max_dev, abs(d[i][j] - T[i][j]))
    if T is None:
        T = umath.identity()
    return T, max_dev


def dump_path_for(ref):
    mesh_asset = ref["renderers"][0]["mesh_asset"]  # e.g. Cosmetic/hair_f.fbx
    dump_name = os.path.splitext(os.path.basename(mesh_asset))[0]
    return os.path.join(HERE, "dump", dump_name + ".json")
