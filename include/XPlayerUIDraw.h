#ifndef XPLAYER_UI_DRAW_H
#define XPLAYER_UI_DRAW_H

#include <SDL2/SDL.h>

struct XPlayerControlGuideConfig {
    int originX = 106;
    int originY = 590;
    int verticalOffset = 0;
    const char* verticalHint = "UP/DOWN: SOURCE";
    const char* horizontalHint = "RIGHT: FILES";
    const char* primaryButton = "A";
    const char* primaryHint = "OPEN";
    const char* secondaryButton = "B";
    const char* secondaryHint = "MENU";
};

void drawXPlayerGuideKey(SDL_Renderer* renderer,
                         const SDL_Rect& rect,
                         const char* label,
                         int textX,
                         int textY,
                         int fontSize = 14);

void drawXPlayerControlGuide(SDL_Renderer* renderer,
                             const XPlayerControlGuideConfig& config);

#endif