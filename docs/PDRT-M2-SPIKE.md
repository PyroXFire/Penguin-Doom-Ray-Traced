# PDRT M2 spike — RTGL1 on Linux (Dec 2026)

Goal: prove Vulkan RT on this host, then map every Windows-only edge in
`src/common/rendering/rt/*` before touching PDRT code.

## 1. Host Vulkan RT — PROVEN

- Loader: `libvulkan.so.1` 1.4.309 (`libvulkan-dev`), Mesa 26.1.4, Ubuntu/Debian trixie,
  GCC 14.2 default, `gcc-12` also installed for GZDoom raster.
- GPU: AMD RX 9070 XT (`deviceID 0x7550`, `GFX1201` / RADV) plus AMDVLK 2025.Q2.1
  (default ICD). Both expose:
  - `VK_KHR_acceleration_structure` r13
  - `VK_KHR_ray_query` r1
  - `VK_KHR_ray_tracing_pipeline` r1 (+ `maintenance1` / `position_fetch`)
- `vulkaninfo --summary` (RADV): `AMD Radeon Graphics (RADV GFX1201)`,
  `apiVersion 1.4.354`, `driverVersion 26.1.4`.
- Conclusion: no driver/loader blocker. Blocker is application glue, not Vulkan.

## 2. sultim-t/RayTracedGL1 (hl1, 2457acc) — BUILDS on Linux (with patches)

Built `~/RayTracedGL1/Build/libRayTracedGL1.so` (4.2 MB) + `RtglExample` (615 KB)
with:

```bash
git submodule update --init --recursive
cmake .. -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DRG_WITH_EXPORTS=OFF \
  -DRG_WITH_SURFACE_XCB=ON -DRG_WITH_SURFACE_XLIB=ON -DRG_WITH_SURFACE_WAYLAND=ON \
  -DRG_WITH_SURFACE_WIN32=OFF \
  -DRG_WITH_AMD_FSR2=OFF -DRG_WITH_NVIDIA_DLSS=OFF \
  -DRG_WITH_SHADERS=ON -DRG_WITH_EXAMPLES=ON -DRG_WITH_IMGUI=ON
cmake --build . --config Release --parallel 8
```

`RtglExample` under `xvfb-run` creates a Vulkan instance (only complaints are missing
art: blue-noise `.ktx2` — copy `Tools/BlueNoise_LDR_RGBA_128.ktx2` to repo root,
shaders `../shaders/*.spv` via `GenerateShaders.py`, and Sponza `.gltf`). No
`RG_RESULT_CANT_FIND_SUPPORTED_PHYSICAL_DEVICE` / `NO_VULKAN_EXTENSION` failure.
This is the Xlib/XCB path that dates to `cf5d95e - linux compilation / run` (2022).

5 Linux patches required (all MSVC-latent, all on both sultim + vs forks):

1. `Source/DebugPrint.h:66` — `std::make_format_args(std::forward<Args>(args)...)`
   fails on GCC14 (`make_format_args(_Args&...)` takes lvalues). Drop `forward`:
   `make_format_args(args...)`.
2. `Source/VulkanDevice_Init.cpp:99` — `r = (instance, &wlInfo, nullptr, &surface);`
   (function name missing). Must be
   `r = vkCreateWaylandSurfaceKHR(instance, &wlInfo, nullptr, &surface);`
3. `Source/Utils.h` — glibc defines `M_PI` macro; `#ifndef M_PI` + `Utils::M_PI`
   expands to `Utils::3.14159…`. `#undef M_PI` then define constant.
4. X11 macros — `Source/Common.h` after `<vulkan/vulkan.h>` must `#undef None`
   (X.h), `Success` (X.h), `Bool`/`True`/`False`/`Status` (Xlib.h).
   Without it `VulkanDevice_Dev.h` enum `None` and `TextureExporter.cpp`
   `PrepareResult::Success` become `0`. `VulkanDevice_Dev.h` also needs
   `<cstdint> <deque> <optional> <string> <tuple> <vector>` (libstdc++ IWYU).
5. `Source/GltfExporter.cpp` — GCC14 `std::span(_Range&&)` deduction guide makes
   `rgl::span_counted(std::span(...))` ambiguous. Use explicit
   `span_counted<std::string>` / `<cgltf_image>` / `<cgltf_texture>`.
   Also `IFileDependency.h` needs `<algorithm> <cctype>` for
   `std::ranges::transform`, `ImageComposition.h` needs `<cfloat>` for `FLT_MAX`.

Notes: `RG_WITH_AMD_FSR2=OFF` is mandatory (stock `FATAL_ERROR` on non-Windows;
`Source/FSR2/win32/*.lib` only). CMake 4.4 needs
`-DCMAKE_POLICY_VERSION_MINIMUM=3.5` for vendored `glaze`/GLFW.

## 3. vs-shirokii/RTGL (GZDoom-RT API) — BUILDS on Linux (Dec 2026)

GZDoom-RT does **not** use the sultim API. It uses the vs fork's `RgInterface`
function table + `rgLoadLibraryAndCreate()` (Windows-only inline in
`Include/RTGL1/RTGL1.h:1235+`, `LoadLibraryA("rt/bin/RTGL1.dll")`).

Fork facts (`vs-shirokii/RTGL`, `main`):
- Output name `RTGL1` → `libRTGL1.so` (not `libRayTracedGL1.so`). Only export
  is `rgCreateInstance`; all other `rg*` calls go through the `RgInterface`
  function-pointer table it fills (version + `sizeOfRgInterface` checks).
- Vendored Vulkan SDK 1.3.280 headers (not system 1.4) — replaced with system
  Vulkan on Linux (see below); vendored `vulkan-1.lib` is Windows-only.
- `RG_WITH_DX12` default ON (DLSS3/FSR3 frame-gen via D3D12).

**Result: `libRTGL1.so` (4.8 MB) builds on Linux** (`~/vs-rtgl/Build/libRTGL1.so`,
links `libvulkan.so.1` 1.4, exports `rgCreateInstance`). Build wrapper:
`scripts/build-rtgl-linux.sh` (see repo). Configure:

```bash
cmake .. -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DRG_WITH_SURFACE_XCB=ON -DRG_WITH_SURFACE_XLIB=ON -DRG_WITH_SURFACE_WAYLAND=ON \
  -DRG_WITH_SURFACE_WIN32=OFF \
  -DRG_WITH_DX12=OFF -DRG_WITH_NATIVE_DLSS=OFF \
  -DRG_WITH_EXAMPLES=OFF -DRG_WITH_IMGUI=ON
cmake --build . --config Release --parallel 8
```

(`RG_WITH_EXAMPLES=OFF`: `Tests/RtglTest.cpp` uses the Windows-only
`RG_D3D12CORE_HELPER` / `rgLoadLibraryAndCreate` and does not compile on Linux.
The library is the deliverable; the test app is not needed for PDRT.)

Excision done (all in the RTGL checkout, not in PDRT):

- **DX12 stubs** (`Source/DX12_Interop_Stub.cpp` + `Source/DX12Stub/d3d12.h`):
  all `dxgi::*` + `DLSS3_DX12` / `FSR3_DX12` methods as no-ops
  (`DX12Supported()` / `HasDX12Instance()` → false; real `DX12_*` cpps excluded).
  Stub `d3d12.h` provides only `ID3D12*` forward types + `Wait/Signal/Close/
  CopyResource/ResourceBarrier` + `CD3DX12_RESOURCE_BARRIER::Transition` used
  by `VulkanDevice.cpp`. CMake: `if (NOT WIN32) set(RG_WITH_DX12 OFF FORCE)`,
  swap sources, `target_include DirectXStub` + link `${CMAKE_DL_LIBS}`.
- **FSR2 stub** (`Source/FSR2_Stub.cpp`): `FSR2.cpp` is Windows-only
  (`HMODULE`, `LoadLibraryW`, `GetProcAddress`). Stub `MakeInstance` returns
  empty (FSR2 disabled; other upscalers unaffected). Swapped in CMake.
- **System Vulkan**: vendored `vulkan-1.lib` link fails on Linux
  (`R_AMD64_IMAGEBASE`). `find_package(Vulkan REQUIRED)` + link
  `${Vulkan_LIBRARIES}` when `NOT WIN32`.
- **Win32 funcs**: `VK_DEVICE_WIN32_FUNCTION_LIST` + `InitDeviceExtension-
  Functions_Win32` guarded with `#ifdef _WIN32` (`Common.h` / `Common.cpp`).
- **Init**: `info->pWin32SurfaceInfo->hwnd` access guarded with
  `#ifdef RG_USE_SURFACE_WIN32` (`VulkanDevice_Init.cpp`).
- **`iostream`/`span` fixes**: same 5 patches as §2 plus:
  `Const.h` `<cstdint>`; `GltfExporter` lambda capture `&makeSampler`,
  `<ranges>`, `<list>/<memory>/<utility>` in `DebugWindows_Swapchain.h`,
  `forceEmpty` → dropped, `RTGL1::debug::Warning`; `VulkanDevice_Dev.cpp`
  `strong_ordering::equal` + enum underlying `unsigned int` check;
  `ShaderManager.cpp` `<iterator>` + brace init + `istreambuf_iterator<char>`;
  `Utils.cpp` `dladdr(FindBinFolder)`; `TextureManager.cpp` `fs.rfind("vx_")`;
  `GltfImporter.cpp` `.string()` + narrow junction constant;
  `IFileDependency.h` `<algorithm>/<cctype>`, `ImageComposition.h` `<cfloat>`.

Do not mistake the sultim §2 build for GZDoom-RT compatibility — headers/APIs
differ (`RgInterface`, `sizeOfRgInterface`, `RG_RTGL_VERSION_API` check).

## 4. GZDoom-RT side (`src/common/rendering/rt/rt_main.cpp`) — Win32 map

- `win32rtvideo.h` is only a 11-line `Win32RTVideo : Win32BaseVideo` declaration;
  implementation is `Win32RTVideo::{ctor,CreateFrameBuffer,Shutdown}` at
  `rt_main.cpp:3745/4010/4015`.
- ctor hardcodes Windows: DLL-check loop (`rt/bin/*.dll`, `MessageBoxA`,
  `ShellExecute` to `vs-shirokii/RTGL` releases), `mainwindow.GetHandle()` /
  `GetModuleHandle(NULL)` for `RgWin32SurfaceCreateInfo`, and
  `rgLoadLibraryAndCreate(..., "\\bin_remix\\RTGL1.dll")`.
- An `#else` Xlib branch exists (`3860: .pXlibSurfaceCreateInfo = &x11Info`,
  `3846: x11Info = { .dpy = wmInfo.info.x11.display, .window = ... }`) but
  `wmInfo` is **undefined anywhere in the tree** — dead, non-compiling code.
  POSIX SDL video (`src/common/platform/posix/sdl/sdlglvideo.cpp:273`
  `SDLVideo::CreateFrameBuffer`) has no RT variant; need `PosixRTVideo` or
  `SDLRTVideo` that yields SDL window handles for `RgXlibSurfaceCreateInfo`
  (`display` + `window`) or `RgXcbSurfaceCreateInfo` / `RgWaylandSurfaceCreateInfo`.
- `remix_launcher.cpp:19` does `LoadLibrary(L"dwmapi.dll")` (Remix is Windows-only).
  `RT_ShowWarningMessageBox` / `RT_AskToOpenUrl` call `MessageBoxA`/`ShellExecute`
  on `_WIN32`, `assert(0)` elsewhere.
- `src/CMakeLists.txt:1254` requires `RTGL1_SDK_PATH/Include`. For Linux this must
  point at the vs fork (`~/vs-rtgl`) after §3, or at a vendored SDK.
- Loader for Linux must be written: mirror the Win32 inline loader with
  `dlopen("rt/bin/libRTGL1.so")` + `dlsym("rgCreateInstance")`.

## 5. M2 order (proposed)

1. **DONE (spike):** `libRTGL1.so` builds on Linux (`scripts/build-rtgl-linux.sh`).
2. Posix SDL RT video + `dlopen` loader + Xlib/XCB/Wayland surface (replace
   `wmInfo`). Next firewall: write `rgLoadLibraryAndCreate` Linux equivalent
   (`dlopen("rt/bin/libRTGL1.so")` + `dlsym("rgCreateInstance")`) in PDRT
   `rt_main.cpp`, plus `PosixRTVideo` yielding SDL handles for
   `RgXlibSurfaceCreateInfo` / `RgXcbSurfaceCreateInfo` / `RgWaylandSurfaceCreateInfo`.
3. Runtime `rt/` data: `libRTGL1.so` (shaders are compiled-in, no `.spv` needed);
   verify `rt_autoexport`, `rt_lightlevel_*` path separators on Linux.
4. CI: Linux `HAVE_RT=ON` job (GCC14 + `glslc`), keep `HAVE_RT=OFF` raster job.


## M2 result (2026-12-11, commit 4980eb8)

`HAVE_RT=ON` now configures + builds on Linux (GCC14 — GCC12 rejects
asmjit's template-ctor idiom under C++20) and reaches `rgCreateInstance`
SUCCESS on RADV (`loader result=0`), running to the DOOM II title screen.

Runtime tree required next to the binary:
- `rt/bin/libRTGL1.so` (vs-shirokii/RTGL fork, DX12/FSR2 stubbed)
- `rt/BlueNoise_LDR_RGBA_128.ktx2` (vs-rtgl/Tools/)
- `rt/shaders/*.spv` (65 files; `Source/Shaders/GenerateShaders.py -ps`
  with system `glslc`, GLSLC_EXE patched from vendored `glslc.exe`)
- `rt/wad/` + `rt/scenes/` dirs (PDRT fatals without `rt/wad`)

Stale `gzdoom-rt` process from M1 testing can wedge later runs — kill it.

## M3 result (2026-12-11, DOOM II MAP01)

- `-warp 1` loads MAP01, RT scene exports (`doom2_..._map01`, auto sun
  altitude 15.0 / azimuth 320.3), and plays.
- One flaky `realloc(): invalid pointer` observed on exit; under gdb the
  game stayed alive 25s+ and the user confirmed it loads and plays.
  Exit-path heap corruption is a known-fragile area (RTGL1 destroy on
  Linux) — tracked, not blocking.
