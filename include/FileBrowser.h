
#pragma once

#include <string>
#include <SDL2/SDL.h>
#include <switch.h>

// Muestra el explorador de archivos de la SD.
bool selectVideoFile(
    SDL_Renderer* renderer,
    PadState& pad,
    std::string& outPath
);
