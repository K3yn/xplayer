#pragma once

#include "Config/PlaybackConfig.h"
#include "XPlayerStyle.h"
#include "UIFonts.h"

namespace preference_row {
constexpr SDL_Rect row{326, 200, 850, 78};
constexpr SDL_Rect minusButton{945, 215, 48, 48};
constexpr SDL_Rect plusButton{1110, 215, 48, 48};

inline int step(float x, float y) {
    const SDL_Point point{static_cast<int>(x), static_cast<int>(y)};
    if (SDL_PointInRect(&point, &minusButton)) return -1;
    if (SDL_PointInRect(&point, &plusButton)) return 1;
    return 0;
}

inline void draw(SDL_Renderer* renderer, bool focused, SDL_Color text, SDL_Color muted,
                 const char* title, const char* description, const char* value, bool failed) {
    if (!renderer) return;
    SDL_SetRenderDrawColor(renderer, 16, 23, 38, 255);
    SDL_RenderFillRect(renderer, &row);
    if (focused) drawXPlayerActiveFrame(renderer, row);
    else drawXPlayerBrowserFrame(renderer, row);
    drawUIText(renderer, title, 344, 213, 21, text, true);
    drawUIText(renderer, description, 344, 244, 16, muted, false);
    drawXPlayerBrowserFrame(renderer, minusButton);
    drawXPlayerBrowserFrame(renderer, plusButton);
    drawUITextCenteredAt(renderer, "-", 969, 224, 24, text);
    drawUITextCenteredAt(renderer, "+", 1134, 224, 24, text);
    drawUITextCenteredAt(renderer, value, 1051, 227, 18, text);
    if (failed)
        drawUIText(renderer, "Applied for this session. SD save failed.", 344, 294, 16, muted);
}
}
