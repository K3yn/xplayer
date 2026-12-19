#pragma once

#include <SDL2/SDL.h>
#include <string>

void drawMainMenuDebug(
    SDL_Renderer* renderer,
    const std::string& message,
    int selectedIndex
);

void drawFileBrowserDebug(
    SDL_Renderer* renderer,
    const std::string& message,
    int selectedIndex,
    int totalItems
);

void drawDebugStatusMessage(
    SDL_Renderer* renderer,
    const std::string& message,
    SDL_Color color
);