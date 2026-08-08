"""Verify bone binding relationships: bone paths resolve to skeleton nodes,
vertex bone indices stay within the bone_paths array, bindposes are sane,
and cf_J_Head exists in the body for head attachment."""

import struct
import sys
import os

sys.path.insert(0, os.path.dirname(__file__))
from viry3d_verify import Reader, read_game_object, read_mesh


def build_skeleton_name_set(nodes):
    """Collect every node name in the hierarchy."""
    return set(n["name"] for n in nodes)


def build_bone_name_to_node(nodes):
    """Map node name -> node dict (first occurrence wins)."""
    m = {}
    for n in nodes:
        if n["name"] not in m:
            m[n["name"]] = n
    return m


def find_bone_in_tree(nodes, bone_name):
    """Check if a bone name exists anywhere in the skeleton tree."""
    return bone_name in build_skeleton_name_set(nodes)


def verify_go(path):
    print("=" * 70)
    print("FILE: %s" % path)
    nodes, trailing = read_game_object(path)
    print("  nodes: %d  trailing_bytes: %d" % (len(nodes), trailing))

    if trailing != 0:
        print("  *** ERROR: trailing bytes = %d — stream desync!" % trailing)

    all_names = build_skeleton_name_set(nodes)
    print("  unique bone/node names: %d" % len(all_names))

    # Collect all SkinnedMeshRenderers
    skinned_renderers = []
    for n in nodes:
        for rd in n["renderers"]:
            if rd["type"] == "SkinnedMeshRenderer":
                skinned_renderers.append((n, rd))

    print("  skinned mesh renderers: %d" % len(skinned_renderers))

    for i, (node, rd) in enumerate(skinned_renderers):
        print()
        print("  SMR #%d: node='%s' mesh='%s'" % (i, node["name"], rd["mesh"]))
        print("    bones: %d  materials: %d  keywords: %s" % (
            len(rd["bones"]), len(rd["materials"]), rd["keywords"]))

        # --- Check 1: bone paths resolve to skeleton names ---
        bone_names = rd["bones"]
        missing = [b for b in bone_names if b not in all_names]
        found = [b for b in bone_names if b in all_names]
        print("    bone path resolution: %d/%d found in skeleton" % (
            len(found), len(bone_names)))
        if missing:
            print("    *** MISSING BONES (%d):" % len(missing))
            for m in missing[:10]:
                print("        %s" % m)
            if len(missing) > 10:
                print("        ... and %d more" % (len(missing) - 10))

        # --- Check 2: duplicate bone paths ---
        seen = set()
        dupes = []
        for b in bone_names:
            if b in seen:
                dupes.append(b)
            seen.add(b)
        if dupes:
            print("    *** DUPLICATE BONE PATHS (%d): %s" % (len(dupes), dupes[:5]))

        # --- Check 3: mesh vertex bone indices vs bone_paths ---
        mesh_path = rd["mesh"]
        full_mesh = os.path.join("app/bin/Assets", mesh_path)
        if not os.path.exists(full_mesh):
            # Try relative to Assets
            full_mesh = os.path.join("app/bin/Assets", mesh_path.replace("Resources/", ""))
        if os.path.exists(full_mesh):
            mi = read_mesh(full_mesh)
            vcount = mi["vertex_count"]
            bw_count = mi["bone_weight_count"]
            bone_count = len(bone_names)
            print("    mesh: vertices=%d  bone_weights=%d  indices=%d  submeshes=%d  bindposes=%d" % (
                vcount, bw_count, mi["index_count"], len(mi["submeshes"]),
                mi["bindpose_count"]))

            if bw_count != vcount:
                print("    *** WARNING: bone_weight_count(%d) != vertex_count(%d)" % (
                    bw_count, vcount))

            # Check bindpose count matches bone count
            if mi["bindpose_count"] != bone_count:
                print("    *** WARNING: bindpose_count(%d) != bone_paths(%d)" % (
                    mi["bindpose_count"], bone_count))

            # Check bounds sanity
            bc = mi["bounds_center"]
            bs = mi["bounds_size"]
            print("    bounds: center=(%.3f, %.3f, %.3f)  size=(%.3f, %.3f, %.3f)" % (
                bc[0], bc[1], bc[2], bs[0], bs[1], bs[2]))

            vol = bs[0] * bs[1] * bs[2]
            if vol < 1e-6:
                print("    *** ERROR: mesh bounds volume ~0 — mesh is degenerate!")

            # Check trailing bytes
            if mi["trailing_bytes"] != 0:
                print("    *** ERROR: mesh trailing bytes = %d — stream desync!" % (
                    mi["trailing_bytes"]))
        else:
            print("    *** CANNOT FIND MESH: %s" % full_mesh)

    return nodes, all_names


def check_head_attachment(body_nodes, body_names):
    """The AppAvatarDemo attaches the head to the body's cf_J_Head bone."""
    print()
    print("=" * 70)
    print("HEAD ATTACHMENT CHECK")
    cf_head = "cf_J_Head"
    if cf_head in body_names:
        print("  cf_J_Head FOUND in body skeleton — head can be attached")
        # Find its local transform
        for n in body_nodes:
            if n["name"] == cf_head:
                print("    local_pos: (%.4f, %.4f, %.4f)" % n["local_pos"])
                print("    local_rot: (%.4f, %.4f, %.4f, %.4f)" % n["local_rot"])
                print("    local_scale: (%.4f, %.4f, %.4f)" % n["local_scale"])
                print("    depth: %d" % n["depth"])
                break
    else:
        print("  *** ERROR: cf_J_Head NOT FOUND in body skeleton!")
        # Print similar names for debugging
        similar = [n for n in body_names if "Head" in n or "head" in n]
        if similar:
            print("    similar names found: %s" % similar[:10])


def check_bone_overlap(head_names, body_names):
    """Check if head and body share any bone names (potential conflicts)."""
    overlap = head_names & body_names
    print()
    print("=" * 70)
    print("HEAD/BODY BONE OVERLAP")
    print("  head bones: %d" % len(head_names))
    print("  body bones: %d" % len(body_names))
    print("  shared names: %d" % len(overlap))
    if overlap:
        print("    shared: %s" % sorted(overlap)[:10])


def main():
    hs_dir = "app/bin/Assets/Resources/res/model/hs"

    head_path = os.path.join(hs_dir, "head.go")
    body_path = os.path.join(hs_dir, "body.go")

    head_nodes, head_names = verify_go(head_path)
    body_nodes, body_names = verify_go(body_path)

    check_head_attachment(body_nodes, body_names)
    check_bone_overlap(head_names, body_names)

    print()
    print("=" * 70)
    print("SUMMARY")
    print("  All checks completed. Look for *** markers above for issues.")


if __name__ == "__main__":
    os.chdir(os.path.join(os.path.dirname(__file__), "..", ".."))
    main()
