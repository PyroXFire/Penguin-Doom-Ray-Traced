# Penguin Doom Ray Traced (PDRT) — Linux roadmap

Fork of [TuinDOOMRT](https://github.com/tuin-boop/TuinDOOMRT) (`PyroXFire/Penguin-Doom-Ray-Traced`),
itself GZDoom 4.12pre + [RTGL1](https://github.com/sultim-t/RayTracedGL1) path tracer
(`vs-shirokii/gzdoom-rt` lineage). GPLv3, same as upstream — do not relicense.

**Current claim (M1):** Linux *raster* build works with `-DHAVE_RT=OFF` → `gzdoom-rt`.
Path tracing on Linux (M2) is **not** done yet. Do not advertise RT on Linux until M2 lands.

## Why Linux is broken upstream (verified against this tree)

1. `CMakeLists.txt` option `HAVE_RT` defaults to `ON`, but the non-MSVC branch hard-codes
   `/DHAVE_RT=0` (preprocessor) while `src/CMakeLists.txt` *still* compiles
   `common/rendering/rt/rt_main.cpp` (which `#include "win32rtvideo.h"` and
   `#define RG_USE_SURFACE_WIN32`, `<shellapi.h>`) and `FATAL_ERROR`s without
   `RTGL1_SDK_PATH`. Pass `-DHAVE_RT=OFF` on Linux. (Also fixed `/D` → `-D`:
   `/D` is MSVC-only; GCC/Clang treat it as a file, “linker input file not found”.)
2. `continuous_integration.yml` built Linux jobs but gated `Create/Upload Package` behind
   `if: runner.os == 'Windows'` — Linux binaries were discarded.
3. `appimage.yml` pinned `clang-12` / `libgdk-pixbuf2.0-dev` / `imagemagick-6.q16hdri`
   (gone on modern runners) and never passed `-DHAVE_RT=OFF`, so its CMake configure
   also hits the RTGL1 `FATAL_ERROR` above.
4. `AppImageBuilder.yml` was generic GZDoom (`com.GZDoom.app`, `./gzdoom`), not PDRT.
5. `HAVE_RT=0` compile bit-rot: unguarded `rtstate`/`RtPrim` in `hw_portal.cpp`,
   unguarded `RT_CanOmitUploadOfStaticExportable` (`hw_bsp.cpp`) and
   `RT_FirstStartDone` (`d_main.cpp`), wrong-guarded `stairs_usespecials`
   (`p_lnspec.cpp`), and `D_PageDrawer` using `y` only defined in the RT branch —
   plus missing natives `A_RtShowTitle` / `IsRtxRemix2` that `gzdoom.pk3` ZScript
   declares unconditionally (2 script errors on the raster build). M1 guards the
   helpers and stubs the two natives as no-ops when `!HAVE_RT`.

Fixes for M1 live in those three files plus a warning in top-level `CMakeLists.txt`.

## Milestones

### M0 — fork & hygiene (done)
- Fork `tuin-boop/TuinDOOMRT` → this repo. Keep `main` as upstream sync; dev on `linux-rt`.
- Binary name stays `gzdoom-rt` for Linux raster (`HAVE_RT=OFF`) to match upstream
  (Windows RT is `gzdoom.exe` with `HAVE_RT=ON`). Do not rename until M2 if ever.

### M1 — Linux raster parity (this branch)
- CI: Linux jobs use `-DHAVE_RT=OFF`, modern compilers (`gcc-12` / `clang-15` on
  `ubuntu-22.04`), `libopenal-dev` added, and **upload artifacts on every OS**.
- AppImage: `com.PDRT.app` / `PDRT`, `./gzdoom-rt`, `clang-15`, EOL test envs removed.
- Local: `scripts/build-linux.sh` mirrors CI (ZMusic 1.1.9 tar + CMake).
- Acceptance: CI produces a Linux artifact containing `gzdoom-rt` + `*.pk3` + ZMusic
  `.so*`, and `gzdoom-rt -iwad /path/to/DOOM2.WAD` boots into E1M1 on X11/Wayland.

### M2 — RTGL1 on Linux (spike — see `docs/PDRT-M2-SPIKE.md`)
- Host Vulkan RT **proven** (RADV Mesa 26.1.4 + AMDVLK, `VK_KHR_ray_query` /
  `ray_tracing_pipeline` present).
- sultim-t `RayTracedGL1` (hl1) builds as `libRayTracedGL1.so` + `RtglExample`
  on Linux with 5 patches (DebugPrint `forward`, Wayland typo, `M_PI` macro,
  X11 `None`/`Success` macros, span CTAD). Proves the Vulkan path, **not**
  GZDoom-RT API compat.
- Real target is `vs-shirokii/RTGL` (`RgInterface` + `rgLoadLibraryAndCreate`):
  needs DX12 excision (`RG_WITH_DX12=OFF` currently still compiles DX12),
  `VK_DEVICE_WIN32_FUNCTION_LIST` guard, and a Linux `dlopen` loader.
- Replace `win32rtvideo` / Win32 swapchain with posix/SDL video
  (`src/common/platform/posix/sdl/*`); RTGL1 owns the Vulkan surface.
  (`rt_main.cpp` Xlib branch is dead — `wmInfo` undefined.)
- Stub Remix (`remix_launcher.cpp` `dwmapi.dll`), DXGI, D3D12 framegen behind
  `#if` / `HAVE_RT && WIN32`.
- Ship `rt/` data + blue-noise `.ktx2` + `.so` (not copied Windows DLLs); verify
  scene loading (TuinDOOM 1.4.7.10 fixed “custom music and RT scene loading” —
  replicate on case/path-sensitive Linux).
- Acceptance: Doom II E1M1 first frame path-traced on X11, `vulkaninfo` shows
  `VK_KHR_ray_query` + `VK_KHR_ray_tracing_pipeline`.

### M3 — data pipeline
- `.ktx2` PBR overrides: keep authoring on Windows, ship baked files. Verify
  `rt_autoexport` (map → glTF) works on Linux without Windows path assumptions.
- Per-WAD scenes (TuinDOOM realistic E1/E2/E3 lighting) — verify, don’t re-author yet.

### M4 — packaging
- AppImage: bundle RTGL1 `.so` + shaders; decide whether `libvulkan.so.1` ships or
  comes from the distro (RADV whitelisting may need `RADV_PERFTEST=rt` until
  Mesa DriConf covers RTGL1).
- Optionally: flatpak/tarball with `gzdoom-rt`, pk3s, and ZMusic libs.

### M5 — launcher (last)
- TuinDOOM’s launcher is .NET Framework + Inno Setup (Steam/GOG IWAD discovery).
  Reimplement discovery for `$XDG_DATA_HOME` / `~/.local/share` on Linux.
  Do not block RT on the launcher — get `gzdoom-rt -iwad … +map` working first.

## Building Linux raster (M1)

```bash
sudo apt install libsdl2-dev libvpx-dev libwebp-dev libopenal-dev libgtk-3-dev cmake git
./scripts/build-linux.sh
./build/gzdoom-rt -iwad /path/to/DOOM2.WAD -nomusic
```

Notes:
- ZMusic comes from the `coelckers/gzdoom` `ci_deps` tar (`zmusic-1.1.9-linux.tar.xz`),
  same as upstream CI. If you fork ZMusic, pin the version.
- Without `-DHAVE_RT=OFF`, configure prints the PDRT warning and then fails at
  `src/CMakeLists.txt` RTGL1 check — that failure is expected until M2.
- No IWAD ships with the repo (commercial data).
