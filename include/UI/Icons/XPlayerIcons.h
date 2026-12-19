
#ifndef XPLAYER_ICONS_H
#define XPLAYER_ICONS_H

#include <SDL2/SDL.h>

enum XPlayerIconType {
    XPlayerIconExit = 0,
    XPlayerIconHome,
    XPlayerIconFolder,
    XPlayerIconSettings,
    XPlayerIconAbout
};

// Dibuja un icono concreto.
// active = true utiliza los colores de acento del tema.
void drawXPlayerExitIcon(SDL_Renderer* renderer,
                         const SDL_Rect& rect,
                         bool active = false);

void drawXPlayerHomeIcon(SDL_Renderer* renderer,
                         const SDL_Rect& rect,
                         bool active = false);

void drawXPlayerFolderIcon(SDL_Renderer* renderer,
                           const SDL_Rect& rect,
                           bool active = false);

void drawXPlayerSettingsIcon(SDL_Renderer* renderer,
                             const SDL_Rect& rect,
                             bool active = false);

void drawXPlayerAboutIcon(SDL_Renderer* renderer,
                          const SDL_Rect& rect,
                          bool active = false);

// Función genérica para dibujar cualquier icono.
void drawXPlayerIcon(SDL_Renderer* renderer,
                     XPlayerIconType icon,
                     const SDL_Rect& rect,
                     bool active = false);

#endif
