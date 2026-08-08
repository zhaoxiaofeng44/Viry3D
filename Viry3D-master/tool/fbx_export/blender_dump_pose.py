"""Runs INSIDE Blender headless: dump an animation FBX's rest pose and posed
bone worlds for a given frame.

Usage:
  blender -b --factory-startup -noaudio --python blender_dump_pose.py -- <ani.fbx> <out.json> [frame]

Output JSON: { "rest": {bone: world rows}, "pose": {bone: world rows} } in
Blender world space; downstream solves the axis change-of-basis into Unity
space (solve_pose.py).
"""

import json
import sys

import bpy


def mat_rows(m):
    return [[round(c, 9) for c in row] for row in m]


def main():
    argv = sys.argv[sys.argv.index("--") + 1:]
    fbx_path, out_path = argv[0], argv[1]
    frame = int(argv[2]) if len(argv) > 2 else 0

    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=fbx_path)

    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    aw = arm.matrix_world

    rest = {}
    for b in arm.data.bones:
        rest[b.name] = mat_rows(aw @ b.matrix_local)

    scene = bpy.context.scene
    scene.frame_set(frame)
    dg = bpy.context.evaluated_depsgraph_get()
    arm_eval = arm.evaluated_get(dg)
    pose = {}
    for pb in arm_eval.pose.bones:
        pose[pb.name] = mat_rows(arm_eval.matrix_world @ pb.matrix)

    with open(out_path, "w", encoding="utf-8") as f:
        json.dump({"frame": frame, "rest": rest, "pose": pose}, f)
    print("POSE DUMP %s frame=%d: %d bones" % (fbx_path, frame, len(pose)))


main()
