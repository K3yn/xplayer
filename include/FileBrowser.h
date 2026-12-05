#pragma once
#include <string>
#include <SDL2/SDL.h>
#include <switch.h>

// Muestra un explorador de ficheros en la SD y devuelve la ruta seleccionada
bool selectVideoFile(SDL_Renderer* renderer, PadState& pad, std::string& outPath);