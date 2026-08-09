"""Patch the head's texture-less materials so every shader sampler is bound.

Root cause: three head materials have no main texture in the Unity source data
(MatTest eye-socket shell, MatTeeth, MatTongue), but the ported shaders always
sample u_texture. The exporter emitted no u_texture property for them, leaving
the sampler unbound — undefined readback: all-white on some GPUs (the "pure
white, no iris" report), dark garbage on others. The MatTest shell spans the
whole eye region and draws last, so it blanketed the iris/white layers.

Fixes applied here (kept in sync with export_hs_model.py:build_material):
  MatTest   -> white fallback texture + u_color alpha 0 (fully transparent;
               the shell is the Unity eye-socket interior, already covered by
               the opaque-textured eye-white layer in this simplified stack)
  MatTeeth  -> white fallback texture (albedo = u_color off-white)
  MatTongue -> white fallback texture (albedo = u_color red)

Run:  python3 patch_head_materials.py
Idempotent: re-running produces the same files.
"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import viry3d_format as vf  # noqa: E402

ASSETS = os.path.join(HERE, "..", "..", "app", "bin", "Assets")
ASSET_DIR = "Resources/res/model/hs"
OUT_DIR = os.path.join(ASSETS, ASSET_DIR)


def white_texture():
    """A 4x4 opaque white PNG + .tex sidecar; albedo source for tint-only materials."""
    from PIL import Image
    png = os.path.join(OUT_DIR, "white.png")
    if not os.path.isfile(png):
        Image.new("RGB", (4, 4), (255, 255, 255)).save(png)
    tex = os.path.join(OUT_DIR, "white.png.tex")
    if not os.path.isfile(tex):
        vf.write_texture_info(tex, "white", 4, 4, "%s/white.png" % ASSET_DIR)
    return "%s/white.png.tex" % ASSET_DIR


def patch_material(name, mutate):
    path = os.path.join(OUT_DIR, name + ".mat")
    if not os.path.isfile(path):
        print("  !! %s not found, skipped" % path)
        return

    # parse existing properties
    data = open(path, "rb").read()
    pos = [0]

    def i32():
        v = int.from_bytes(data[pos[0]:pos[0] + 4], "little", signed=True)
        pos[0] += 4
        return v

    def s():
        n = i32()
        v = data[pos[0]:pos[0] + n].decode("utf-8")
        pos[0] += n
        return v

    mat_name = s()
    shader = s()
    props = []
    for _ in range(i32()):
        pname = s()
        ptype = i32()
        if ptype == vf.PROP_COLOR:
            value = tuple(b / 255.0 for b in data[pos[0]:pos[0] + 4])
            pos[0] += 4
        elif ptype == vf.PROP_VECTOR:
            import struct
            value = struct.unpack("<4f", data[pos[0]:pos[0] + 16])
            pos[0] += 16
        elif ptype in (vf.PROP_FLOAT, vf.PROP_RANGE):
            import struct
            value = struct.unpack("<f", data[pos[0]:pos[0] + 4])[0]
            pos[0] += 4
        elif ptype == vf.PROP_TEXTURE:
            pos[0] += 16  # uv scale/offset, re-emitted as default by the writer
            value = s()
        else:
            raise ValueError("%s: unknown property type %d" % (name, ptype))
        props.append([pname, ptype, value])

    mutate(props)

    vf.write_material(path, mat_name, shader, [tuple(p) for p in props])
    print("  patched %s (%s)" % (name, shader))


def main():
    white = white_texture()

    def has_texture(props, pname):
        return any(p[0] == pname and p[1] == vf.PROP_TEXTURE for p in props)

    def set_texture(props, pname, rel):
        for p in props:
            if p[0] == pname:
                p[1], p[2] = vf.PROP_TEXTURE, rel
                return
        props.append([pname, vf.PROP_TEXTURE, rel])

    def set_color_alpha(props, alpha):
        for p in props:
            if p[0] == "u_color" and p[1] == vf.PROP_COLOR:
                p[2] = (p[2][0], p[2][1], p[2][2], alpha)
                return

    def fix_tint_only(props):
        if not has_texture(props, "u_texture"):
            set_texture(props, "u_texture", white)

    def fix_mattest(props):
        fix_tint_only(props)
        set_color_alpha(props, 0.0)

    patch_material("MatTeeth", fix_tint_only)
    patch_material("MatTongue", fix_tint_only)
    patch_material("MatTest", fix_mattest)


if __name__ == "__main__":
    main()
