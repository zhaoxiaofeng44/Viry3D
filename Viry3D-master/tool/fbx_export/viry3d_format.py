"""Binary writers for Viry3D asset formats.

Byte layout mirrors the readers exactly:
  .mesh -> lib/src/graphics/Mesh.cpp  Mesh::LoadFromFile
  .go   -> lib/src/Resources.cpp      ReadGameObject / ReadSkinnedMeshRenderer
  .mat  -> lib/src/Resources.cpp      ReadMaterial
  .tex  -> lib/src/Resources.cpp      ParseTextureInfo
"""

import json
import struct

# Mirrors MaterialProperty::Type in lib/src/graphics/Material.h
PROP_COLOR = 0
PROP_VECTOR = 1
PROP_FLOAT = 2
PROP_RANGE = 3
PROP_TEXTURE = 4

MAX_BONES_PER_RENDERER = 70


class Writer:
    def __init__(self):
        self.buf = bytearray()

    def i32(self, v):
        self.buf += struct.pack("<i", int(v))

    def u16(self, v):
        self.buf += struct.pack("<H", int(v))

    def u8(self, v):
        self.buf += struct.pack("<B", int(v))

    def f32(self, v):
        self.buf += struct.pack("<f", float(v))

    def vec2(self, v):
        self.buf += struct.pack("<2f", float(v[0]), float(v[1]))

    def vec3(self, v):
        self.buf += struct.pack("<3f", float(v[0]), float(v[1]), float(v[2]))

    def vec4(self, v):
        self.buf += struct.pack("<4f", *(float(c) for c in v[:4]))

    def string(self, s):
        """int32 byte length followed by raw UTF-8, no null terminator."""
        raw = s.encode("utf-8")
        self.i32(len(raw))
        self.buf += raw

    def matrix4x4(self, m):
        """Row-major, matching Viry3D's Matrix4x4 memory layout."""
        for row in m:
            self.buf += struct.pack("<4f", *(float(c) for c in row))

    def save(self, path):
        with open(path, "wb") as f:
            f.write(self.buf)


class Vertex:
    __slots__ = ("pos", "uv", "uv2", "normal", "tangent", "bone_weights", "bone_indices")

    def __init__(self, pos, uv=(0.0, 0.0), normal=(0.0, 0.0, 1.0)):
        self.pos = pos
        self.uv = uv
        self.uv2 = None
        self.normal = normal
        self.tangent = None
        self.bone_weights = None
        self.bone_indices = None


def write_mesh(path, name, vertices, indices, submeshes, bindposes, bounds):
    """Write a .mesh file.

    indices are read back as unsigned short, so vertex count must stay <= 65535.
    submeshes is a list of (index_first, index_count).
    bounds is (center_xyz, size_xyz).
    """
    if len(vertices) > 65535:
        raise ValueError(
            "%s: %d vertices exceeds the uint16 index limit" % (name, len(vertices))
        )

    w = Writer()
    w.string(name)

    w.i32(len(vertices))
    for v in vertices:
        w.vec3(v.pos)

    w.i32(0)  # colors

    w.i32(len(vertices))
    for v in vertices:
        w.vec2(v.uv)

    has_uv2 = any(v.uv2 is not None for v in vertices)
    w.i32(len(vertices) if has_uv2 else 0)
    if has_uv2:
        for v in vertices:
            w.vec2(v.uv2 or (0.0, 0.0))

    w.i32(len(vertices))
    for v in vertices:
        w.vec3(v.normal)

    has_tangent = any(v.tangent is not None for v in vertices)
    w.i32(len(vertices) if has_tangent else 0)
    if has_tangent:
        for v in vertices:
            w.vec4(v.tangent or (1.0, 0.0, 0.0, 1.0))

    has_skin = any(v.bone_weights is not None for v in vertices)
    w.i32(len(vertices) if has_skin else 0)
    if has_skin:
        for v in vertices:
            w.vec4(v.bone_weights or (1.0, 0.0, 0.0, 0.0))
            idx = v.bone_indices or (0, 0, 0, 0)
            for i in range(4):
                w.u8(idx[i])

    w.i32(len(indices))
    for i in indices:
        w.u16(i)

    w.i32(len(submeshes))
    for first, count in submeshes:
        w.i32(first)
        w.i32(count)

    w.i32(len(bindposes))
    for m in bindposes:
        w.matrix4x4(m)

    w.i32(0)  # blend shapes

    center, size = bounds
    w.vec3(center)
    w.vec3(size)

    w.save(path)


def write_material(path, name, shader_name, properties):
    """Write a .mat file. properties is a list of (name, type, value)."""
    w = Writer()
    w.string(name)
    w.string(shader_name)
    w.i32(len(properties))

    for prop_name, prop_type, value in properties:
        w.string(prop_name)
        w.i32(prop_type)
        if prop_type == PROP_COLOR:
            for c in value:
                w.u8(max(0, min(255, round(c * 255))))
        elif prop_type == PROP_VECTOR:
            w.vec4(value)
        elif prop_type in (PROP_FLOAT, PROP_RANGE):
            w.f32(value)
        elif prop_type == PROP_TEXTURE:
            w.vec4((1.0, 1.0, 0.0, 0.0))  # uv scale/offset, discarded by the reader
            w.string(value)
        else:
            raise ValueError("unsupported material property type %d" % prop_type)

    w.save(path)


def write_texture_info(path, name, width, height, png_relative_path,
                       wrap_mode=0, filter_mode=1, mipmap=1):
    info = {
        "name": name,
        "width": width,
        "height": height,
        "wrap_mode": wrap_mode,
        "filter_mode": filter_mode,
        "type": "Texture2D",
        "mipmap": mipmap,
        "path": png_relative_path,
    }
    with open(path, "w", encoding="utf-8") as f:
        json.dump(info, f, indent=2)


class GameObjectNode:
    """Scene-graph node mirroring what ReadGameObject expects."""

    def __init__(self, name, local_pos=(0, 0, 0), local_rot=(0, 0, 0, 1),
                 local_scale=(1, 1, 1), layer=0, active=True):
        self.name = name
        self.local_pos = local_pos
        self.local_rot = local_rot
        self.local_scale = local_scale
        self.layer = layer
        self.active = active
        self.renderers = []
        self.children = []


class SkinnedMeshRendererData:
    def __init__(self, mesh_path, material_paths, bone_paths):
        self.mesh_path = mesh_path
        self.material_paths = material_paths
        self.bone_paths = bone_paths


def _write_renderer_common(w, material_paths, keywords):
    w.i32(-1)  # lightmap index
    w.vec4((1.0, 1.0, 0.0, 0.0))  # lightmap scale/offset
    w.u8(0)  # cast shadow
    w.u8(0)  # receive shadow

    w.i32(len(keywords))
    for k in keywords:
        w.string(k)

    w.i32(len(material_paths))
    for m in material_paths:
        w.string(m)


def _write_node(w, node):
    w.string(node.name)
    w.i32(node.layer)
    w.u8(1 if node.active else 0)
    w.vec3(node.local_pos)
    w.vec4(node.local_rot)
    w.vec3(node.local_scale)

    w.i32(len(node.renderers))
    for r in node.renderers:
        # Component name drives the reader's dispatch chain; it has no else
        # branch, so an unrecognized name would desync the whole stream.
        w.string("SkinnedMeshRenderer")
        _write_renderer_common(w, r.material_paths, ["SKIN_ON"])
        w.string(r.mesh_path)
        w.i32(len(r.bone_paths))
        for b in r.bone_paths:
            w.string(b)

    w.i32(len(node.children))
    for c in node.children:
        _write_node(w, c)


def write_game_object(path, root):
    w = Writer()
    _write_node(w, root)
    w.save(path)
