
#ifndef UIFONTS_H
#define UIFONTS_H

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

// Inicialización y limpieza de fuentes.
bool initUIFonts();
void cleanupUIFonts();

// Dibujar texto normal.
void drawUIText(
    SDL_Renderer* renderer,
    const char* text,
    int x,
    int y,
    int size,
    SDL_Color color,
    bool bold = false
);

// Dibujar texto centrado horizontalmente.
void drawUITextCentered(
    SDL_Renderer* renderer,
    const char* text,
    int y,
    int size,
    SDL_Color color,
    bool bold = false
);

// Dibujar texto alineado por su extremo derecho.
void drawUITextRightAligned(
    SDL_Renderer* renderer,
    const char* text,
    int rightX,
    int y,
    int size,
    SDL_Color color,
    bool bold = false
);

#endif
