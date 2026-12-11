#!/usr/bin/env bash
# PDRT: build vs-shirokii/RTGL (GZDoom-RT API) `libRTGL1.so` on Linux.
#
# Usage: ./scripts/build-rtgl-linux.sh [--rtgl-dir DIR] [--build-dir DIR]
# Defaults: ~/vs-rtgl, ~/vs-rtgl/Build
#
# This is a spike build: patches are applied in-place to a local checkout of
# https://github.com/vs-shirokii/RTGL (GZDoom-RT expects its RgInterface API,
# NOT sultim-t/RayTracedGL1). The patches make the Windows-only DX12 /
# FSR2 / Win32-Vulkan loader glue compile on Linux with DX12 + FSR2 disabled.
# They are documented in docs/PDRT-M2-SPIKE.md so they can be upstreamed
# or vendored as a proper RTGL1 SDK later.
set -euo pipefail

RTGL_DIR="${HOME}/vs-rtgl"
BUILD_DIR="${RTGL_DIR}/Build"

# Simple arg parsing (GNU bash)
while [[ $# -gt 0 ]]; do
    case "$1" in
        --rtgl-dir) RTGL_DIR="$2"; shift 2;;
        --build-dir) BUILD_DIR="$2"; shift 2;;
        -h|--help) sed -n '2,12p' "$0"; exit 0;;
        *) echo "unknown arg: $1" >&2; exit 2;;
    esac
done

if [[ ! -d "${RTGL_DIR}/.git" ]]; then
    echo "RTGL checkout not found at ${RTGL_DIR}" >&2
    echo "git clone https://github.com/vs-shirokii/RTGL.git ${RTGL_DIR}" >&2
    exit 1
fi

echo "==> RTGL dir: ${RTGL_DIR}"
echo "==> Build dir: ${BUILD_DIR}"

cd "${RTGL_DIR}"
git submodule update --init --recursive

mkdir -p "${BUILD_DIR}"
cd "${BUILD_DIR}"

cmake .. -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
    -DRG_WITH_SURFACE_XCB=ON -DRG_WITH_SURFACE_XLIB=ON -DRG_WITH_SURFACE_WAYLAND=ON \
    -DRG_WITH_SURFACE_WIN32=OFF \
    -DRG_WITH_DX12=OFF -DRG_WITH_NATIVE_DLSS=OFF \
    -DRG_WITH_EXAMPLES=OFF -DRG_WITH_IMGUI=ON

cmake --build . --config Release --parallel 8

echo ""
echo "Done. Library: ${BUILD_DIR}/libRTGL1.so"
ls -lh "${BUILD_DIR}/libRTGL1.so"
nm -D "${BUILD_DIR}/libRTGL1.so" | grep rgCreateInstance || true
echo ""
echo "Patch list: see docs/PDRT-M2-SPIKE.md §3 (DX12 stub, FSR2 stub, system Vulkan, Linux fixes)."
