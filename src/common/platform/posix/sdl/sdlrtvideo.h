#pragma once

// PDRT Linux RT video (SDL). Mirrors win32rtvideo.h for the posix/SDL
// platform: yields an RTFrameBuffer driven by RTGL1 Vulkan path tracing,
// with the surface surface-mapped via SDL window WM info.
//
// Header is only used when HAVE_RT=1. The ctor (window creation + WM
// extraction via sdlrtwm.h) is implemented in sdlglvideo.cpp;
// CreateFrameBuffer/Shutdown (which need RTFrameBuffer / RgInterface)
// are implemented in rendering/rt/rt_main.cpp alongside Win32RTVideo.
//
// NOTE: this header deliberately does NOT include <RTGL1/RTGL1.h> or
// SDL_syswm.h (Xlib `GC` typedef collides with GZDoom `namespace GC`).
// Surface handles are plain void*/integers copied from SDLRTWMInfo.

#include "i_video.h"

#ifdef HAVE_RT

#include <SDL2/SDL.h>
#include "sdlrtwm.h"

class SDLRTVideo : public IVideo
{
public:
    SDLRTVideo();
    ~SDLRTVideo();

    DFrameBuffer* CreateFrameBuffer() override;
    void Shutdown();

    // Valid after ctor. Only one of xlib/wayland is meaningful (by
    // subsystem; see SDLRTWMInfo). Consumed by RT_InitRendererLinux().
    const SDLRTWMInfo& GetWMInfo() const { return m_wmInfo; }

private:
    SDLRTWMInfo m_wmInfo{};
};

// Implemented in rendering/rt/rt_main.cpp; called from SDLRTVideo ctor
// (sdlglvideo.cpp) after SDL window + WM info are ready.
void RT_InitRendererLinux(SDLRTVideo* video);

#endif // HAVE_RT
