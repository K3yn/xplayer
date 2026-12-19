#pragma once

#include <string>
#include <SDL2/SDL.h>
#include <switch.h>

// Muestra el selector general de origen y coordina el navegador correspondiente
// (SD, SAMBA o USB) manteniendo lo comun en FileBrowser y lo especifico en
// cada modulo.
bool selectVideoFile(SDL_Renderer* renderer, PadState& pad, std::string& outPath);
