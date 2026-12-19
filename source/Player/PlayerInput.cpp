#include "PlayerInput.h"

#include "DebugOverlay.h"
#include "TouchControls.h"
#include "PadControls.h"
#include "TrackSelector.h"
#include "DrawControls.h"

#include <SDL2/SDL.h>
#include <algorithm>
#include <stdint.h>

extern void setPlaybackSpeedValue(PlayerResources& p, PlaybackState& playback, float newSpeed);
extern SpeedDropdownState& getSpeedDropdownState();
extern Uint32 getSpeedDropdownHoldUntil();
extern void setSpeedDropdownHoldMs(Uint32 holdMs);

SpeedDropdownState& getSpeedDropdownState() {
    static SpeedDropdownState state;
    return state;
}

static bool extractTouchPoint(
    SDL_Renderer* renderer,
    const SDL_Event& event,
    int& outX,
    int& outY
) {
    int outputW = 1280;
    int outputH = 720;
    if (renderer)
        SDL_GetRendererOutputSize(renderer, &outputW, &outputH);

    if (event.type == SDL_FINGERDOWN) {
        outX = static_cast<int>(event.tfinger.x * outputW);
        outY = static_cast<int>(event.tfinger.y * outputH);
        return true;
    }

    if (event.type == SDL_MOUSEBUTTONDOWN &&
        event.button.button == SDL_BUTTON_LEFT) {
        outX = event.button.x;
        outY = event.button.y;
        return true;
    }

    return false;
}

static bool handleSpeedDropdownTouch(
    PlayerResources& p,
    PlaybackState& playback,
    const SDL_Event& event
) {
    if (event.type != SDL_FINGERDOWN &&
        event.type != SDL_MOUSEBUTTONDOWN) {
        return false;
    }
    if (event.type == SDL_MOUSEBUTTONDOWN &&
        event.button.which == SDL_TOUCH_MOUSEID) {
        return false;
    }

    int px = 0;
    int py = 0;
    if (!extractTouchPoint(p.renderer, event, px, py))
        return false;

    int outputW = 1280;
    int outputH = 720;
    if (p.renderer)
        SDL_GetRendererOutputSize(p.renderer, &outputW, &outputH);

    const int barY = outputH - 95;
    const int buttonY = barY + 49;
    const int playX = (outputW / 2) - 21;
    const int speedX = playX - 180 - 12;

    SpeedDropdownState& dropdown = getSpeedDropdownState();
    const auto& speeds = getPlaybackSpeedOptions();
    const int optionCount = static_cast<int>(speeds.size());
    const Uint32 now = SDL_GetTicks();

    const SDL_Rect speedBtnRect = { speedX - 12, buttonY - 8, 72, 52 };
    const bool onSpeedBtn = px >= speedBtnRect.x &&
                            px <= speedBtnRect.x + speedBtnRect.w &&
                            py >= speedBtnRect.y &&
                            py <= speedBtnRect.y + speedBtnRect.h;

    if (dropdown.open) {
        const int clickedOption = getSpeedDropdownOptionAt(
            outputW, buttonY, speedX, optionCount, px, py
        );
        if (clickedOption >= 0) {
            dropdown.selectedIndex = clickedOption;
            setPlaybackSpeedValue(p, playback, speeds[clickedOption]);
            setSpeedDropdownHoldMs(800);
            dropdown.lastInteractionTime = now;
            playback.barVisible = true;
            playback.barLastInteractionTime = now;
            playback.padControlLastInteractionTime = now;
            return true;
        }

        if (onSpeedBtn) {
            dropdown.open = false;
            setSpeedDropdownHoldMs(0);
            playback.barVisible = true;
            playback.barLastInteractionTime = now;
            playback.padControlLastInteractionTime = now;
            return true;
        }

        dropdown.open = false;
        setSpeedDropdownHoldMs(0);
        playback.barVisible = true;
        playback.barLastInteractionTime = now;
        playback.padControlLastInteractionTime = now;
        return true;
    }

    if (!playback.screenLocked && playback.barVisible && onSpeedBtn) {
        dropdown.open = true;
        dropdown.selectedIndex = findPlaybackSpeedOptionIndex(playback.playbackSpeed);
        dropdown.lastInteractionTime = now;
        setSpeedDropdownHoldMs(0);
        playback.barVisible = true;
        playback.barLastInteractionTime = now;
        playback.padControlLastInteractionTime = now;
        return true;
    }

    return false;
}

void resetPlayerInput(PlaybackState& playback) {
    PlaybackState fresh;
    fresh.volumeLevel = playback.volumeLevel;
    fresh.muted = playback.muted;
    fresh.preMuteVolume = playback.preMuteVolume;
    fresh.brightnessLevel = playback.brightnessLevel;
    fresh.playbackSpeed = playback.playbackSpeed;
    fresh.barVisible = false;
    fresh.lockIconHideDelay = 10000;
    playback = fresh;
    getSpeedDropdownState() = SpeedDropdownState{};
    setSpeedDropdownHoldMs(0);
}

void processPlayerInput(
    PlayerResources& p,
    PlaybackState& playback,
    DebugInfo& debug,
    PadState& pad,
    bool& backToMenu,
    bool& backToBrowser
) {
    updateTrackSelectorTimeout();

    SpeedDropdownState& dropdown = getSpeedDropdownState();
    const Uint32 now = SDL_GetTicks();
    const Uint32 holdUntil = getSpeedDropdownHoldUntil();

    if (dropdown.open && holdUntil != 0 &&
        static_cast<int32_t>(now - holdUntil) >= 0) {
        dropdown.open = false;
        setSpeedDropdownHoldMs(0);
        playback.barVisible = true;
        playback.barLastInteractionTime = now;
        playback.padControlLastInteractionTime = now;
    }

    if (playback.screenLocked) {
        dropdown.open = false;
        setSpeedDropdownHoldMs(0);
    }

    SDL_Event event;

    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            playback.running = false;
            backToMenu = true;
            break;
        }

        if (handleLockControlTouch(p.renderer, event, playback)) {
            if (playback.screenLocked) {
                getSpeedDropdownState().open = false;
                setSpeedDropdownHoldMs(0);
                if (getTrackSelectorType() != TrackSelectorType::None)
                    closeTrackSelector();
            }

            continue;
        }

        if (getTrackSelectorType() != TrackSelectorType::None) {
            if (isTrackSelectorFeedbackActive())
                continue;

            int selectedIndex = -1;

            const int totalTracks = getTrackSelectorCount(p);

            if (processTrackSelectorTouch(
                    p.renderer,
                    event,
                    totalTracks,
                    getTrackSelectorIndex(),
                    selectedIndex
                )) {

                markTrackSelectorInteraction();

                if (selectedIndex == -2) {
                    closeTrackSelector();
                } else if (selectedIndex >= 0) {
                    setTrackSelectorIndex(selectedIndex);

                    confirmTrackSelection(
                        p,
                        playback,
                        debug,
                        pad,
                        0
                    );
                }
            }

            continue;
        }

        if (handleSpeedDropdownTouch(p, playback, event))
            continue;

        processTouchEvent(
            p,
            playback,
            debug,
            event,
            backToMenu
        );
    }

    processPadInput(
        p,
        playback,
        debug,
        pad,
        backToMenu,
        backToBrowser
    );
}