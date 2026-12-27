#pragma once

#include "Config/PlaybackConfig.h"
#include "XPlayerStyle.h"
#include "UIFonts.h"

namespace preference_row {
constexpr SDL_Rect row{326, 200, 850, 78};
constexpr SDL_Rect minusButton{945, 215, 48, 48};
constexpr SDL_Rect plusButton{1110, 215, 48, 48};

inline SDL_Rect atY(int y) {
    return {row.x, y, row.w, row.h};
}

inline SDL_Rect minusButtonFor(const SDL_Rect& targetRow,
                              int selectorWidenLeft = 0) {
    return {targetRow.x + 619 - selectorWidenLeft, targetRow.y + 15,
            minusButton.w, minusButton.h};
}

inline SDL_Rect plusButtonFor(const SDL_Rect& targetRow) {
    return {targetRow.x + 784, targetRow.y + 15,
            plusButton.w, plusButton.h};
}

inline int step(float x, float y, const SDL_Rect& targetRow = row,
                int selectorWidenLeft = 0) {
    const SDL_Point point{static_cast<int>(x), static_cast<int>(y)};
    const SDL_Rect minus = minusButtonFor(targetRow, selectorWidenLeft);
    const SDL_Rect plus = plusButtonFor(targetRow);
    if (SDL_PointInRect(&point, &minus)) return -1;
    if (SDL_PointInRect(&point, &plus)) return 1;
    return 0;
}

inline void draw(SDL_Renderer* renderer, bool focused, SDL_Color text, SDL_Color muted,
                 const char* title, const char* description, const char* value, bool failed,
                 const SDL_Rect& targetRow = row,
                 int selectorWidenLeft = 0) {
    if (!renderer) return;
    SDL_SetRenderDrawColor(renderer, 16, 23, 38, 255);
    SDL_RenderFillRect(renderer, &targetRow);
    if (focused) drawXPlayerActiveFrame(renderer, targetRow);
    else drawXPlayerBrowserFrame(renderer, targetRow);
    drawUIText(renderer, title, targetRow.x + 18, targetRow.y + 13, 21, text, true);
    drawUIText(renderer, description, targetRow.x + 18, targetRow.y + 44, 16, muted, false);
    const SDL_Rect minus = minusButtonFor(targetRow, selectorWidenLeft);
    const SDL_Rect plus = plusButtonFor(targetRow);
    drawXPlayerBrowserFrame(renderer, minus);
    drawXPlayerBrowserFrame(renderer, plus);
    drawUITextCenteredAt(renderer, "-", minus.x + minus.w / 2,
                         minus.y + 9, 24, text);
    drawUITextCenteredAt(renderer, "+", plus.x + plus.w / 2,
                         plus.y + 9, 24, text);
    drawUITextCenteredAt(renderer, value,
                         targetRow.x + 725 - selectorWidenLeft / 2,
                         targetRow.y + 27, 18, text);
    if (failed)
        drawUIText(renderer, "Applied for this session. SD save failed.",
                   targetRow.x + 18, targetRow.y + 94, 16, muted);
}
}
