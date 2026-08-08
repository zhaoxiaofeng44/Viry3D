"""Check root node transforms and compute world-space model bounds."""

import struct
import sys
import os

sys.path.insert(0, os.path.dirname(__file__))
from viry3d_verify import Reader, read_game_object, read_mesh


def print_node_tree(nodes, max_depth=3):
    """Print the first few levels of the node tree with transforms."""
    for n in nodes:
        if n["depth"] <= max_depth:
            indent = "  " * n["depth"]
            print("%s%s  pos=(%.3f, %.3f, %.3f)  scale=(%.3f, %.3f, %.3f)  renderers=%d" % (
                indent, n["name"],
                n["local_pos"][0], n["local_pos"][1], n["local_pos"][2],
                n["local_scale"][0], n["local_scale"][1], n["local_scale"][2],
                len(n["renderers"])))


def check_root_transforms(path):
    print("=" * 70)
    print("FILE: %s" % path)
    nodes, trailing = read_game_object(path)
    print("  total nodes: %d" % len(nodes))
    print()
    print("  Node tree (depth <= 3):")
    print_node_tree(nodes, max_depth=3)

    # Find renderers and their mesh bounds
    print()
    for n in nodes:
        for rd in n["renderers"]:
            if rd["type"] == "SkinnedMeshRenderer":
                mesh_path = rd["mesh"]
                full_mesh = os.path.join("app/bin/Assets", mesh_path)
                if os.path.exists(full_mesh):
                    mi = read_mesh(full_mesh)
                    bc = mi["bounds_center"]
                    bs = mi["bounds_size"]
                    print("  %s -> %s" % (n["name"], os.path.basename(mesh_path)))
                    print("    node pos: (%.3f, %.3f, %.3f)  scale: (%.3f, %.3f, %.3f)" % (
                        n["local_pos"][0], n["local_pos"][1], n["local_pos"][2],
                        n["local_scale"][0], n["local_scale"][1], n["local_scale"][2]))
                    print("    mesh bounds center: (%.3f, %.3f, %.3f)" % (bc[0], bc[1], bc[2]))
                    print("    mesh bounds size:   (%.3f, %.3f, %.3f)" % (bs[0], bs[1], bs[2]))

                    # Min/max corners
                    mn = (bc[0] - bs[0]/2, bc[1] - bs[1]/2, bc[2] - bs[2]/2)
                    mx = (bc[0] + bs[0]/2, bc[1] + bs[1]/2, bc[2] + bs[2]/2)
                    print("    min corner: (%.3f, %.3f, %.3f)" % mn)
                    print("    max corner: (%.3f, %.3f, %.3f)" % mx)

                    # Check bone path count vs bindpose count
                    print("    bone_paths: %d  bindposes: %d  match: %s" % (
                        len(rd["bones"]), mi["bindpose_count"],
                        "YES" if len(rd["bones"]) == mi["bindpose_count"] else "NO"))

    # Check if bone paths resolve through the hierarchy
    print()
    print("  Bone path resolution check:")
    all_names = set(n["name"] for n in nodes)
    for n in nodes:
        for rd in n["renderers"]:
            if rd["type"] == "SkinnedMeshRenderer":
                # Bone paths are slash-separated full paths starting with root name
                # The engine strips the root name prefix and uses Find() on the rest
                root_name = nodes[0]["name"]  # root node name
                resolved = 0
                unresolved = []
                for bp in rd["bones"]:
                    # Check if path starts with root name
                    if bp.startswith(root_name + "/"):
                        # The remaining path components should exist as node names
                        remaining = bp[len(root_name)+1:]
                        parts = remaining.split("/")
                        # Check that all parts exist as node names
                        all_found = all(p in all_names for p in parts)
                        if all_found:
                            resolved += 1
                        else:
                            missing_parts = [p for p in parts if p not in all_names]
                            unresolved.append((bp, missing_parts))
                    else:
                        unresolved.append((bp, ["path doesn't start with root '%s'" % root_name]))

                print("    %s: %d/%d bone paths resolvable (%d unresolved)" % (
                    n["name"], resolved, len(rd["bones"]), len(unresolved)))
                if unresolved:
                    for bp, reason in unresolved[:3]:
                        print("      UNRESOLVED: %s -> missing: %s" % (bp, reason))
                    if len(unresolved) > 3:
                        print("      ... and %d more" % (len(unresolved) - 3))

    return nodes


def main():
    os.chdir(os.path.join(os.path.dirname(__file__), "..", ".."))

    hs_dir = "app/bin/Assets/Resources/res/model/hs"
    head_nodes = check_root_transforms(os.path.join(hs_dir, "head.go"))
    body_nodes = check_root_transforms(os.path.join(hs_dir, "body.go"))

    # Compute overall model bounds
    print()
    print("=" * 70)
    print("MODEL SCALE ANALYSIS")

    all_bounds = []
    for nodes in [head_nodes, body_nodes]:
        for n in nodes:
            for rd in n["renderers"]:
                if rd["type"] == "SkinnedMeshRenderer":
                    full_mesh = os.path.join("app/bin/Assets", rd["mesh"])
                    if os.path.exists(full_mesh):
                        mi = read_mesh(full_mesh)
                        bc = mi["bounds_center"]
                        bs = mi["bounds_size"]
                        mn = [bc[i] - bs[i]/2 for i in range(3)]
                        mx = [bc[i] + bs[i]/2 for i in range(3)]
                        all_bounds.append((mn, mx, n["name"]))

    if all_bounds:
        overall_min = [min(b[0][i] for b in all_bounds) for i in range(3)]
        overall_max = [max(b[1][i] for b in all_bounds) for i in range(3)]
        overall_size = [overall_max[i] - overall_min[i] for i in range(3)]
        overall_center = [(overall_max[i] + overall_min[i])/2 for i in range(3)]
        print("  Overall model bounds (mesh local space):")
        print("    min:    (%.1f, %.1f, %.1f)" % tuple(overall_min))
        print("    max:    (%.1f, %.1f, %.1f)" % tuple(overall_max))
        print("    center: (%.1f, %.1f, %.1f)" % tuple(overall_center))
        print("    size:   (%.1f, %.1f, %.1f)" % tuple(overall_size))
        print()
        print("  Current camera config in AppAvatarDemo.h:")
        print("    target:   (0, 0.85, 0)")
        print("    distance: 2.0")
        print("    near:     0.03")
        print("    far:      100")
        print()
        diag = (overall_size[0]**2 + overall_size[1]**2 + overall_size[2]**2) ** 0.5
        print("  Model diagonal: %.1f units" % diag)
        print("  Camera distance should be ~%.1f to see whole model" % (diag * 1.5))
        print("  Camera far should be ~%.1f" % (diag * 3))
        print("  Camera target should be ~(%d, %d, %d)" % (
            int(overall_center[0]), int(overall_center[1]), int(overall_center[2])))


if __name__ == "__main__":
    main()
