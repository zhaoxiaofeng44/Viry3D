"""Read Viry3D .mesh and .go files back using the exact order the C++ readers use.

Any layout mistake shows up here as a struct error or as leftover bytes, which is
the same desync that would silently corrupt the scene at runtime.
"""

import struct
import sys


class Reader:
    def __init__(self, data):
        self.data = data
        self.pos = 0

    def _take(self, n):
        if self.pos + n > len(self.data):
            raise EOFError(
                "read past end: need %d at offset %d, size %d" % (n, self.pos, len(self.data))
            )
        chunk = self.data[self.pos:self.pos + n]
        self.pos += n
        return chunk

    def i32(self):
        return struct.unpack("<i", self._take(4))[0]

    def u16(self):
        return struct.unpack("<H", self._take(2))[0]

    def u8(self):
        return struct.unpack("<B", self._take(1))[0]

    def f32(self):
        return struct.unpack("<f", self._take(4))[0]

    def vec2(self):
        return struct.unpack("<2f", self._take(8))

    def vec3(self):
        return struct.unpack("<3f", self._take(12))

    def vec4(self):
        return struct.unpack("<4f", self._take(16))

    def string(self):
        return self._take(self.i32()).decode("utf-8")

    def remaining(self):
        return len(self.data) - self.pos


def read_mesh(path):
    r = Reader(open(path, "rb").read())

    info = {"name": r.string()}

    vertex_count = r.i32()
    info["vertex_count"] = vertex_count
    for _ in range(vertex_count):
        r.vec3()

    info["color_count"] = r.i32()
    for _ in range(info["color_count"]):
        r._take(4)

    info["uv_count"] = r.i32()
    for _ in range(info["uv_count"]):
        r.vec2()

    info["uv2_count"] = r.i32()
    for _ in range(info["uv2_count"]):
        r.vec2()

    info["normal_count"] = r.i32()
    for _ in range(info["normal_count"]):
        r.vec3()

    info["tangent_count"] = r.i32()
    for _ in range(info["tangent_count"]):
        r.vec4()

    info["bone_weight_count"] = r.i32()
    for _ in range(info["bone_weight_count"]):
        r.vec4()
        r._take(4)

    index_count = r.i32()
    info["index_count"] = index_count
    max_index = -1
    for _ in range(index_count):
        max_index = max(max_index, r.u16())
    info["max_index"] = max_index

    submesh_count = r.i32()
    info["submeshes"] = [(r.i32(), r.i32()) for _ in range(submesh_count)]

    bindpose_count = r.i32()
    info["bindpose_count"] = bindpose_count
    for _ in range(bindpose_count):
        r._take(64)

    blend_shape_count = r.i32()
    info["blend_shape_count"] = blend_shape_count
    for _ in range(blend_shape_count):
        r.string()
        frame_count = r.i32()
        for _ in range(frame_count):
            r.f32()
            for _ in range(vertex_count):
                r.vec3()
            for _ in range(info["normal_count"]):
                r.vec3()
            for _ in range(info["tangent_count"]):
                r.vec3()

    info["bounds_center"] = r.vec3()
    info["bounds_size"] = r.vec3()
    info["trailing_bytes"] = r.remaining()
    return info


def _read_animation_curve(r):
    for _ in range(r.i32()):
        r.f32()  # time
        r.f32()  # value
        r.f32()  # in tangent
        r.f32()  # out tangent


def _read_renderer_common(r):
    r.i32()   # lightmap index
    r.vec4()  # lightmap scale/offset
    r.u8()    # cast shadow
    r.u8()    # receive shadow
    keywords = [r.string() for _ in range(r.i32())]
    materials = [r.string() for _ in range(r.i32())]
    return keywords, materials


def _read_node(r, out, depth):
    node = {
        "name": r.string(),
        "layer": r.i32(),
        "active": r.u8() == 1,
        "local_pos": r.vec3(),
        "local_rot": r.vec4(),
        "local_scale": r.vec3(),
        "depth": depth,
        "renderers": [],
    }

    for _ in range(r.i32()):
        com_name = r.string()
        if com_name == "MeshRenderer":
            keywords, materials = _read_renderer_common(r)
            node["renderers"].append({
                "type": com_name, "keywords": keywords,
                "materials": materials, "mesh": r.string(), "bones": [],
            })
        elif com_name == "SkinnedMeshRenderer":
            keywords, materials = _read_renderer_common(r)
            mesh = r.string()
            bones = [r.string() for _ in range(r.i32())]
            node["renderers"].append({
                "type": com_name, "keywords": keywords,
                "materials": materials, "mesh": mesh, "bones": bones,
            })
        elif com_name == "Animation":
            clips = [r.string() for _ in range(r.i32())]
            node["renderers"].append({
                "type": com_name, "keywords": [], "materials": [],
                "mesh": "%d clip(s)" % len(clips), "bones": [],
            })
        elif com_name == "SpringBone":
            r.string()  # child name
            for _ in range(4):
                r.f32()  # radius, stiffness, drag, threshold
            r.vec3()  # bone axis
            r.vec3()  # spring force
            for _ in range(r.i32()):
                r.string()  # collider paths
        elif com_name == "SpringCollider":
            r.f32()  # radius
        elif com_name == "SpringManager":
            r.f32()  # dynamic ratio
            r.f32()  # stiffness force
            _read_animation_curve(r)
            r.f32()  # drag force
            _read_animation_curve(r)
            for _ in range(r.i32()):
                r.string()  # bone paths
        else:
            # The C++ reader has no else branch, so this is fatal in practice.
            raise ValueError(
                "unknown component '%s' at offset %d would desync the stream"
                % (com_name, r.pos)
            )

    out.append(node)
    for _ in range(r.i32()):
        _read_node(r, out, depth + 1)
    return node


def read_game_object(path):
    r = Reader(open(path, "rb").read())
    nodes = []
    _read_node(r, nodes, 0)
    return nodes, r.remaining()


if __name__ == "__main__":
    for path in sys.argv[1:]:
        if path.endswith(".mesh"):
            info = read_mesh(path)
            print(path)
            for k, v in info.items():
                if k == "submeshes":
                    print("  submeshes: %d %s" % (len(v), v[:4]))
                else:
                    print("  %s: %s" % (k, v))
        elif path.endswith(".go"):
            nodes, trailing = read_game_object(path)
            print("%s\n  nodes: %d  trailing_bytes: %d" % (path, len(nodes), trailing))
            for n in nodes:
                for rd in n["renderers"]:
                    print("  %s%s [%s] mesh=%s bones=%d mats=%s" % (
                        "  " * n["depth"], n["name"], rd["type"],
                        rd["mesh"], len(rd["bones"]), rd["materials"]))
