#pragma once

// PDRT Linux: plain WM handles (no Xlib/Wayland types, no GZDoom headers).
// Implemented in sdlrtwm.cpp (the only TU that includes SDL_syswm.h).

#include <cstdint>

struct SDL_Window;

struct SDLRTWMInfo
{
    // SDL_SYSWM_* numeric values (see <SDL2/SDL_syswm.h>). Duplicated here
    // so rt_main.cpp does not need SDL headers (and their Xlib GC clash).
    static constexpr int kX11 = 2;     // SDL_SYSWM_X11
    static constexpr int kWayland = 6; // SDL_SYSWM_WAYLAND

    int subsystem{}; // SDL_SYSWM_TYPE

    struct
    {
        void* display{};    // Display*
        uint64_t window{};  // Window (unsigned long)
    } xlib;

    struct
    {
        void* display{};  // wl_display*
        void* surface{};  // wl_surface*
    } wayland;
};

// Returns false if the SDL subsystem is unsupported (not X11/Wayland).
bool SDLRT_GetWMInfo(SDL_Window* window, SDLRTWMInfo& out);
