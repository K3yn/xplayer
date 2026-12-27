#include "PlayerInput.h"

#include "Config/PlaybackConfig.h"
#include "DebugSupport.h"
#include "TouchControls.h"
#include "PadControls.h"
#include "TrackSelector.h"
#include "DrawControls.h"
#include "PlaybackResume.h"
#include "Player/PlaybackResumePrompt.h"

#include <SDL2/SDL.h>
#include <algorithm>
#include <stdint.h>
#include <utility>
#include <vector>

extern void setPlaybackSpeedValue(PlayerResources& p, PlaybackState& playback, float newSpeed);
extern SpeedDropdownState& getSpeedDropdownState();
extern Uint32 getSpeedDropdownHoldUntil();
extern void setSpeedDropdownHoldMs(Uint32 holdMs);
extern bool isAspectDropdownOpen();
extern void setAspectDropdownOpen(bool open);
extern void openAspectDropdown(PlaybackState& playback);
extern void applyAspectSelection(PlaybackState& playback, int optionIndex);
extern const std::vector<std::pair<int, const char*>>& getPlaybackAspectOptions();
extern int getAspectDropdownOptionAt(int outputW, int buttonY, int aspectX,
                                     int optionCount, int px, int py);

void resolvePlaybackResumePrompt(PlayerResources& p,
                                 PlaybackState& playback,
                                 bool resume) {
    const double position = playback.resumePromptPositionSeconds;
    const std::string path = playback.resumePromptPath;

    playback.resumePromptActive = false;
    playback.resumePromptPath.clear();

    if (resume) {
        seekVideo(p, playback, position);
    } else {
        seekVideo(p, playback, 0.0);
        if (!clearPlaybackResumePosition(path))
            SDL_Log("XPLAYER: failed to clear resume point for selected video");
    }

    setPlaybackPaused(p, playback, false);
}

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

    const int screenW = outputW;
    const int screenH = outputH;
    const int rotDeg = playbackVideoRotationDegrees();
    {
        const int uiW = (rotDeg == 90 || rotDeg == 270) ? screenH : screenW;
        const int uiH = (rotDeg == 90 || rotDeg == 270) ? screenW : screenH;
        const int sx = px;
        const int sy = py;
        switch (rotDeg) {
            case 90:  px = sy;        py = uiH - sx; break;
            case 180: px = uiW - sx;  py = uiH - sy; break;
            case 270: px = uiW - sy;  py = sx;       break;
            default: break;
        }
        if (rotDeg == 90 || rotDeg == 270) {
            outputW = screenH;
            outputH = screenW;
        }
    }

    const bool compactUI = (outputW < 1000);
    const int barY = outputH - 95;
    const int buttonY = barY + 49;
    const int playX = (outputW / 2) - 21;
    const int speedX = playX - (compactUI ? 152 : 192);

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

        // Fallback por Y (zona vertical del panel).
        const int listH = optionCount * 38 + (optionCount - 1) * 4;
        const int panelH = listH + 10 * 2;
        const int panelTop = std::max(16, buttonY - panelH - 8);
        if (py >= panelTop - 20 && py < buttonY - 4) {
            const int listTop = panelTop + 10;
            const int relY = std::clamp(py - listTop, 0, std::max(0, listH - 1));
            const int idx = std::clamp(relY / (38 + 4), 0, optionCount - 1);
            dropdown.selectedIndex = idx;
            setPlaybackSpeedValue(p, playback, speeds[idx]);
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
        setAspectDropdownOpen(false);
        playback.barVisible = true;
        playback.barLastInteractionTime = now;
        playback.padControlLastInteractionTime = now;
        return true;
    }

    return false;
}

static bool handleAspectDropdownTouch(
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

    const int screenW = outputW;
    const int screenH = outputH;
    const int rotDeg = playbackVideoRotationDegrees();
    {
        const int uiW = (rotDeg == 90 || rotDeg == 270) ? screenH : screenW;
        const int uiH = (rotDeg == 90 || rotDeg == 270) ? screenW : screenH;
        const int sx = px;
        const int sy = py;
        switch (rotDeg) {
            case 90:  px = sy;        py = uiH - sx; break;
            case 180: px = uiW - sx;  py = uiH - sy; break;
            case 270: px = uiW - sy;  py = sx;       break;
            default: break;
        }
        if (rotDeg == 90 || rotDeg == 270) {
            outputW = screenH;
            outputH = screenW;
        }
    }

    const bool compactUI = (outputW < 1000);
    const int barY = outputH - 95;
    const int buttonY = barY + 49;
    const int playX = (outputW / 2) - 21;
    const bool hasSubtitles = !p.subtitleTracks.empty();
    const int step = compactUI ? 48 : 60;
    const int smallStep = compactUI ? 44 : 56;
    (void)step;
    const int screenshotX = playX + (compactUI ? 144 : 180);
    const int subtitleX = hasSubtitles ? playX + (compactUI ? 192 : 240) : -999;
    const int muteX = hasSubtitles ? (subtitleX + smallStep) : (screenshotX + smallStep);
    const int aspectX = muteX + smallStep;

    const auto& aspects = getPlaybackAspectOptions();
    const int optionCount = static_cast<int>(aspects.size());
    const Uint32 now = SDL_GetTicks();

    const SDL_Rect aspectBtnRect = { aspectX - 8, buttonY - 8, 48, 48 };
    const bool onAspectBtn = px >= aspectBtnRect.x &&
                             px <= aspectBtnRect.x + aspectBtnRect.w &&
                             py >= aspectBtnRect.y &&
                             py <= aspectBtnRect.y + aspectBtnRect.h;

    if (isAspectDropdownOpen()) {
        const int clickedOption = getAspectDropdownOptionAt(
            outputW, buttonY, aspectX, optionCount, px, py
        );
        if (clickedOption >= 0) {
            applyAspectSelection(playback, clickedOption);
            return true;
        }

        // Fallback por Y (zona vertical del panel).
        const int listH = optionCount * 32 + (optionCount - 1) * 6;
        const int panelH = listH + 8 * 2;
        const int panelTop = std::max(16, buttonY - panelH - 8);
        if (py >= panelTop - 20 && py < buttonY - 4) {
            const int listTop = panelTop + 8;
            const int relY = std::clamp(py - listTop, 0, std::max(0, listH - 1));
            const int idx = std::clamp(relY / (32 + 6), 0, optionCount - 1);
            applyAspectSelection(playback, idx);
            return true;
        }

        if (onAspectBtn) {
            setAspectDropdownOpen(false);
            playback.barVisible = true;
            playback.barLastInteractionTime = now;
            playback.padControlLastInteractionTime = now;
            return true;
        }

        setAspectDropdownOpen(false);
        playback.barVisible = true;
        playback.barLastInteractionTime = now;
        playback.padControlLastInteractionTime = now;
        return true;
    }

    if (!playback.screenLocked && playback.barVisible && onAspectBtn) {
        getSpeedDropdownState().open = false;
        setSpeedDropdownHoldMs(0);
        openAspectDropdown(playback);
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
    setAspectDropdownOpen(false);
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
        setAspectDropdownOpen(false);
    }

    SDL_Event event;

    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            playback.running = false;
            backToMenu = true;
            break;
        }

        if (playback.resumePromptActive) {
            if (event.type == SDL_MOUSEBUTTONDOWN &&
                event.button.which == SDL_TOUCH_MOUSEID) {
                continue;
            }

            int px = 0;
            int py = 0;
            if (extractTouchPoint(p.renderer, event, px, py)) {
                int screenW = 1280;
                int screenH = 720;
                if (p.renderer)
                    SDL_GetRendererOutputSize(p.renderer, &screenW, &screenH);

                mapTouchToUILogical(screenW, screenH, px, py);

                int logicalW = screenW;
                int logicalH = screenH;
                const int rotDeg = playbackVideoRotationDegrees();
                if (rotDeg == 90 || rotDeg == 270) {
                    logicalW = screenH;
                    logicalH = screenW;
                }

                const SDL_Point point{px, py};
                const SDL_Rect resumeButton =
                    playbackResumePromptButtonRect(logicalW, logicalH, true);
                const SDL_Rect startOverButton =
                    playbackResumePromptButtonRect(logicalW, logicalH, false);
                if (SDL_PointInRect(&point, &resumeButton)) {
                    playback.resumePromptChoiceResume = true;
                    resolvePlaybackResumePrompt(p, playback, true);
                } else if (SDL_PointInRect(&point, &startOverButton)) {
                    playback.resumePromptChoiceResume = false;
                    resolvePlaybackResumePrompt(p, playback, false);
                }
            }
            continue;
        }

        if (handleLockControlTouch(p.renderer, event, playback)) {
            if (playback.screenLocked) {
                getSpeedDropdownState().open = false;
                setSpeedDropdownHoldMs(0);
                setAspectDropdownOpen(false);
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

        if (handleAspectDropdownTouch(p, playback, event))
            continue;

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