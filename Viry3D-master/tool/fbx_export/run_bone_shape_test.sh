#!/bin/bash
# Build and run the bone shape pipeline test against the real data tables.
#
# This links only the sources the pipeline needs, so it runs without a window,
# a GPU or the prebuilt libViry3D.a (which is x86_64 while this machine is
# arm64 and has no Rosetta).
#
# Note: binaries are SIGKILLed when executed from /tmp on this machine, so the
# output lands in a build directory under the repo instead.

set -e

cd "$(dirname "$0")/../.."
ROOT="$PWD"
OUT="$ROOT/build_avatar_test"
mkdir -p "$OUT"

ARCH="$(uname -m)"
DEFINES="-DVR_MAC -DVR_VULKAN=0 -DVR_GLES=1 -DVR_METAL=1 -DVR_USE_METAL=1"

# minizip is C, so it cannot share the C++ command line.
clang -arch "$ARCH" -Ilib/src -c lib/src/zlib/unzip.c -o "$OUT/unzip.o"
clang -arch "$ARCH" -Ilib/src -c lib/src/zlib/ioapi.c -o "$OUT/ioapi.o"

# Debug.cpp pulls in Foundation, so it needs the Objective-C++ frontend.
clang++ -std=c++17 -arch "$ARCH" $DEFINES -Ilib/src -o "$OUT/test_bone_shape" \
    -x objective-c++ lib/src/Debug.cpp \
    -x c++ \
    tool/fbx_export/test_bone_shape.cpp \
    lib/src/avatar/BoneShapeTable.cpp \
    lib/src/avatar/BoneShapeRules.cpp \
    lib/src/string/String.cpp \
    lib/src/io/File.cpp \
    lib/src/io/Directory.cpp \
    lib/src/memory/ByteBuffer.cpp \
    lib/src/memory/Memory.cpp \
    lib/src/math/Mathf.cpp \
    lib/src/math/Vector3.cpp \
    lib/src/math/Vector2.cpp \
    lib/src/math/Quaternion.cpp \
    lib/src/math/Ray.cpp \
    lib/src/math/Bounds.cpp \
    -x none "$OUT/unzip.o" "$OUT/ioapi.o" \
    -lz -framework Foundation

exec "$OUT/test_bone_shape"
