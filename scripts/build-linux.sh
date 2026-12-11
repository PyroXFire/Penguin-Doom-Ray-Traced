#!/usr/bin/env bash
# PDRT (Penguin Doom Ray Traced) — Linux raster build (M1).
# Mirrors .github/workflows/continuous_integration.yml Linux jobs.
# WITHOUT -DHAVE_RT=OFF, CMake configure fails at the RTGL1_SDK_PATH check
# (src/CMakeLists.txt). RT on Linux is M2 work; raster is HAVE_RT=OFF.
set -euo pipefail
cd "$(dirname "$0")/.."

BUILD_DIR="${BUILD_DIR:-build}"
# Allow: BUILD_TYPE=Release ./scripts/build-linux.sh
BUILD_TYPE="${BUILD_TYPE:-RelWithDebInfo}"
# Set SKIP_APT=1 if deps are already installed.
SKIP_APT="${SKIP_APT:-0}"
# Allow overriding the compiler (CI uses gcc-12 / clang-15 per job).
CC="${CC:-gcc-12}"
CXX="${CXX:-g++-12}"
# ZMusic version pinned to match upstream CI (coelckers/gzdoom ci_deps).
ZMUSIC_PACKAGE="zmusic-1.1.9-linux.tar.xz"
ZMUSIC_URL="https://github.com/coelckers/gzdoom/releases/download/ci_deps/${ZMUSIC_PACKAGE}"

if [[ "$(uname -s)" != "Linux" ]]; then
  echo "error: this script is Linux-only (PDRT M1). For Windows use auto-setup-windows.cmd." >&2
  exit 1
fi

if [[ "${SKIP_APT}" != "1" ]]; then
  echo "==> Installing Linux deps (needs sudo)…"
  sudo apt-get update
  sudo apt-get install -y \
    "${CC}" "${CXX}" \
    cmake git \
    libsdl2-dev libvpx-dev libwebp-dev libopenal-dev libgtk-3-dev
fi

# compilers must exist (apt gcc-12 package provides gcc-12/g++-12).
if ! command -v "${CC}" >/dev/null 2>&1; then
  echo "error: compiler '${CC}' not found. Install gcc-12 (sudo apt install gcc-12 g++-12) or set CC/CXX." >&2
  exit 1
fi
if ! command -v cmake >/dev/null 2>&1; then
  echo "error: cmake not found (sudo apt install cmake)." >&2
  exit 1
fi

mkdir -p "${BUILD_DIR}"
# Fetch ZMusic prebuilt (same tar as CI) if not present.
if [[ ! -d "${BUILD_DIR}/zmusic" ]]; then
  echo "==> Fetching ${ZMUSIC_PACKAGE}…"
  ( cd "${BUILD_DIR}" && wget -q "${ZMUSIC_URL}" && tar -xf "${ZMUSIC_PACKAGE}" )
fi

echo "==> Configuring (HAVE_RT=OFF, ${BUILD_TYPE}, ${CC})…"
# NOTE: have to cd out of BUILD_DIR because configure uses `pwd`/build/zmusic prefix style in CI.
# Here we pass an absolute prefix path, same effect, but stays in the source root.
cmake -B "${BUILD_DIR}" \
  -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" \
  -DCMAKE_PREFIX_PATH="$(pwd)/${BUILD_DIR}/zmusic" \
  -DPK3_QUIET_ZIPDIR=ON \
  -DHAVE_RT=OFF \
  -DCMAKE_C_COMPILER="${CC}" \
  -DCMAKE_CXX_COMPILER="${CXX}" \
  .

echo "==> Building…"
cmake --build "${BUILD_DIR}" --config "${BUILD_TYPE}" --parallel "$(nproc)"

echo "==> Done. Binary:"
ls -lh "${BUILD_DIR}"/gzdoom-rt 2>/dev/null || ls -lh "${BUILD_DIR}"/gzdoom 2>/dev/null || find "${BUILD_DIR}" -maxdepth 2 -type f -name 'gzdoom*' | head -20
echo
echo "Run (supply your own IWAD — commercial data is not bundled):"
echo "  ./${BUILD_DIR}/gzdoom-rt -iwad /path/to/DOOM2.WAD"
echo "  ./${BUILD_DIR}/gzdoom-rt -iwad /path/to/DOOM.WAD -nomusic +map E1M1"
echo
echo "RT on Linux? See docs/PDRT-ROADMAP.md — M2 spike not merged yet."
