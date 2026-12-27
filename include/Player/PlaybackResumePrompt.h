#pragma once

#include <SDL2/SDL.h>

inline SDL_Rect playbackResumePromptPanelRect(int outputW, int outputH) {
    constexpr int width = 660;
    constexpr int height = 250;
    return {(outputW - width) / 2, (outputH - height) / 2, width, height};
}

inline SDL_Rect playbackResumePromptButtonRect(int outputW,
                                               int outputH,
                                               bool resumeButton) {
    constexpr int width = 220;
    constexpr int height = 54;
    const SDL_Rect panel = playbackResumePromptPanelRect(outputW, outputH);
    const int gap = 18;
    const int x = resumeButton
        ? panel.x + (panel.w - width * 2 - gap) / 2
        : panel.x + (panel.w - width * 2 - gap) / 2 + width + gap;
    return {x, panel.y + panel.h - height - 28, width, height};
}
