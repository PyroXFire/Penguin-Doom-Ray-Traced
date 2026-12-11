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

## 3. vs-shirokii/RTGL (GZDoom-RT API) — BLOCKED on DX12

GZDoom-RT does **not** use the sultim API. It uses the vs fork's `RgInterface`
function table + `rgLoadLibraryAndCreate()` (Windows-only inline in
`Include/RTGL1/RTGL1.h:1235+`, `LoadLibraryA("rt/bin/RTGL1.dll")`).

Fork facts (`vs-shirokii/RTGL`, `main`):
- Output name `RTGL1` → `libRTGL1.so` (not `libRayTracedGL1.so`).
- Vendored Vulkan SDK 1.3.280 headers (not system 1.4).
- `RG_WITH_DX12` default ON (DLSS3/FSR3 frame-gen via D3D12).
  `find_package(D3D12 REQUIRED)` fails on Linux; `RG_WITH_DX12=OFF` still compiles
  `DLSS3_DX12.cpp` / `FSR3_DX12.cpp` / `DX12_Swapchain.cpp` / `DX12_Vulkan.cpp` and
  unconditionally includes `DX12_Interop.h` (`<d3d12.h>`) from `Swapchain.cpp`,
  `VulkanDevice.cpp`, `VulkanDevice_Init.cpp`, `Framebuffers.cpp`,
  `RenderResolutionHelper.h`, `VulkanDevice.h`. Excision is required —
  files that must be guarded/stubbed:
  `Swapchain.{h,cpp}`, `VulkanDevice.{h,cpp}`, `VulkanDevice_Init.cpp`,
  `Framebuffers.cpp`, `RenderResolutionHelper.h`, `DLSS3_DX12.{h,cpp}`,
  `FSR3_DX12.{h,cpp}`, `DX12_*.{h,cpp}`, `DX12_CopyFramebuf.h`.
  `dxgi::DX12Supported()` / `HasDX12Instance()` need Linux stubs returning false
  (runtime checks already exist at call sites).
- `VK_DEVICE_WIN32_FUNCTION_LIST` (`vkGetMemoryWin32HandleKHR` etc.) undeclared
  on Linux with vendored headers. Guard with `#ifdef _WIN32` in `Common.h/.cpp`;
  `InitDeviceExtensionFunctions_Win32` is a no-op returning true on Linux.
- Same 5 Linux patches as §2 apply (M_PI, Wayland typo, X11 macros, span CTAD,
  `<cfloat>`/`<algorithm>`).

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

1. Vendor/point `RTGL1_SDK_PATH` at vs fork; `HAVE_RT=ON` + `-DRG_WITH_DX12=OFF`
   excision (stub `dxgi::*` to false, exclude DX12 cpp, guard includes).
2. Posix SDL RT video + `dlopen` loader + Xlib surface (replace `wmInfo`).
3. Runtime `rt/` data: `libRTGL1.so`, shaders `.spv`, blue-noise `.ktx2`;
   verify `rt_autoexport`, `rt_lightlevel_*` path separators on Linux.
4. CI: Linux `HAVE_RT=ON` job (GCC14 + `glslc`), keep `HAVE_RT=OFF` raster job.

