// PDRT Linux: SDL window-manager info extraction, deliberately isolated
// from GZDoom headers (no dobjgc.h / c_cvars.h). Xlib.h typedefs `GC`,
// which collides with GZDoom's `namespace GC` when both are in the same
// TU (sdlglvideo.cpp / rt_main.cpp). This file is the only place that
// includes SDL_syswm.h + X11/Wayland types, and it only exposes plain
// void*/integer handles to the rest of the engine.
//
// HAVE_RT=1 only; not compiled otherwise (see src/CMakeLists.txt).

#include "sdlrtwm.h"

#define SDL_VIDEO_DRIVER_X11
#define SDL_VIDEO_DRIVER_WAYLAND
#include <SDL2/SDL_syswm.h>

bool SDLRT_GetWMInfo(SDL_Window* window, SDLRTWMInfo& out)
{
    if (window == nullptr)
    {
        return false;
    }

    SDL_SysWMinfo wmInfo;
    SDL_VERSION(&wmInfo.version);
    if (!SDL_GetWindowWMInfo(window, &wmInfo))
    {
        return false;
    }

    out = SDLRTWMInfo{};
    out.subsystem = (int)wmInfo.subsystem;

    switch (wmInfo.subsystem)
    {
    case SDL_SYSWM_X11:
        out.xlib.display = (void*)wmInfo.info.x11.display;
        out.xlib.window = (uint64_t)wmInfo.info.x11.window;
        break;
    case SDL_SYSWM_WAYLAND:
        out.wayland.display = (void*)wmInfo.info.wl.display;
        out.wayland.surface = (void*)wmInfo.info.wl.surface;
        break;
    default:
        return false;
    }

    return true;
}
