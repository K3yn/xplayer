
#pragma once

#include <SDL2/SDL.h>

// Carga las imágenes de XPLAYER desde RomFS.
bool loadXPlayerImages(SDL_Renderer* renderer);

// Dibuja el logotipo principal manteniendo sus proporciones.
void drawMainTitleImage(
    SDL_Renderer* renderer,
    int centerX,
    int topY,
    int maxWidth,
    int maxHeight
);

// Libera las texturas cargadas.
void unloadXPlayerImages();
