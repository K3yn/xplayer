#ifndef XPLAYER_SETTINGS_TOUCH_SCROLL_H
#define XPLAYER_SETTINGS_TOUCH_SCROLL_H

#include <SDL2/SDL.h>

#include <algorithm>
#include <cmath>

namespace SettingsTouchScroll {

constexpr int kStepPx = 24;
constexpr float kTapMoveThreshold = 10.0f;

struct State {
    bool hasActiveFinger = false;
    SDL_FingerID activeFingerId = 0;
    bool dragging = false;
    float lastPointerY = 0.0f;
    float dragAccumY = 0.0f;
    float totalDragDist = 0.0f;
};

inline void reset(State& state) {
    state.dragging = false;
    state.dragAccumY = 0.0f;
    state.totalDragDist = 0.0f;
}

inline bool pointInRect(float x, float y, const SDL_Rect& r) {
    return x >= static_cast<float>(r.x) &&
           x <= static_cast<float>(r.x + r.w) &&
           y >= static_cast<float>(r.y) &&
           y <= static_cast<float>(r.y + r.h);
}

// Inicia el seguimiento de un toque dentro del área desplazable.
// Devuelve true si el evento era un DOWN válido.
inline bool begin(State& state,
                  const SDL_Event& event,
                  int renderW,
                  int renderH,
                  const SDL_Rect& dragArea,
                  float& touchX,
                  float& touchY) {
    const bool isFinger = (event.type == SDL_FINGERDOWN);
    const bool isMouse = (event.type == SDL_MOUSEBUTTONDOWN &&
                          event.button.button == SDL_BUTTON_LEFT);
    if (!isFinger && !isMouse)
        return false;

    if (isMouse && state.hasActiveFinger)
        return false;
    if (isFinger) {
        if (state.hasActiveFinger && event.tfinger.fingerId != state.activeFingerId)
            return false;
        state.hasActiveFinger = true;
        state.activeFingerId = event.tfinger.fingerId;
        touchX = event.tfinger.x * static_cast<float>(renderW);
        touchY = event.tfinger.y * static_cast<float>(renderH);
    } else {
        touchX = static_cast<float>(event.button.x);
        touchY = static_cast<float>(event.button.y);
    }

    state.dragging = pointInRect(touchX, touchY, dragArea);
    state.lastPointerY = touchY;
    state.dragAccumY = 0.0f;
    state.totalDragDist = 0.0f;
    return true;
}

// Aplica el arrastre vertical al scroll de la vista, en pasos de kStepPx.
inline void move(State& state,
                 const SDL_Event& event,
                 int renderW,
                 int renderH,
                 int& scrollY,
                 int maxScrollY) {
    (void)renderW;
    const bool isFinger = (event.type == SDL_FINGERMOTION);
    const bool isMouse = (event.type == SDL_MOUSEMOTION);
    if (!state.dragging)
        return;
    if (!isFinger && !isMouse)
        return;
    if (isFinger && (!state.hasActiveFinger ||
                     event.tfinger.fingerId != state.activeFingerId)) {
        return;
    }
    if (isMouse && state.hasActiveFinger)
        return;

    const float y = isFinger
        ? event.tfinger.y * static_cast<float>(renderH)
        : static_cast<float>(event.motion.y);

    const float stepDelta = y - state.lastPointerY;
    state.lastPointerY = y;
    state.totalDragDist += std::fabs(stepDelta);

    if ((stepDelta < 0.0f && state.dragAccumY > 0.0f) ||
        (stepDelta > 0.0f && state.dragAccumY < 0.0f)) {
        state.dragAccumY = 0.0f;
    }
    state.dragAccumY += stepDelta;

    const float stepPx = static_cast<float>(kStepPx);
    while (state.dragAccumY <= -stepPx) {
        state.dragAccumY += stepPx;
        scrollY = std::min(std::max(0, maxScrollY), scrollY + kStepPx);
    }
    while (state.dragAccumY >= stepPx) {
        state.dragAccumY -= stepPx;
        scrollY = std::max(0, scrollY - kStepPx);
    }
}

inline void end(State& state, const SDL_Event& event) {
    const bool isFinger = (event.type == SDL_FINGERUP);
    const bool isMouse = (event.type == SDL_MOUSEBUTTONUP &&
                          event.button.button == SDL_BUTTON_LEFT);
    if (!isFinger && !isMouse)
        return;
    if (isFinger) {
        if (state.hasActiveFinger && event.tfinger.fingerId != state.activeFingerId)
            return;
        state.hasActiveFinger = false;
        state.activeFingerId = 0;
    } else if (state.hasActiveFinger) {
        return;
    }
    reset(state);
}

} // namespace SettingsTouchScroll

#endif
