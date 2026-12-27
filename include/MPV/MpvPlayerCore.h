#pragma once

#include <SDL2/SDL.h>

#include "MPV/MpvCore.h"

extern "C" {
#include <mpv/render_gl.h>
}

struct DebugInfo;

struct MpvPlayerResources {
    SDL_Renderer* renderer = nullptr;
    SDL_Window* window = nullptr;
    SDL_GLContext glContext = nullptr;
    mpv_handle* mpv = nullptr;
    mpv_render_context* mpvGl = nullptr;
};

bool initializeMpvPlayerResources(
    MpvPlayerResources& resources,
    SDL_Renderer* renderer,
    DebugInfo& debug,
    const MpvConfig& config,
    bool usbSource,
    bool appletMode,
    int appletType
);

void cleanupMpvPlayerResources(MpvPlayerResources& resources);

bool resetMpvPlayerResources(
    MpvPlayerResources& resources,
    SDL_Renderer* renderer,
    DebugInfo& debug,
    const MpvConfig& config,
    bool usbSource,
    bool appletMode,
    int appletType
);
