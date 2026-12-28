#ifndef XPLAYER_CONFIG_VIEW_H
#define XPLAYER_CONFIG_VIEW_H

#include <switch.h>
#include <SDL2/SDL.h>

void showConfig(SDL_Renderer* renderer, PadState& pad);
void cleanupConfigViewFontCache();

#endif
