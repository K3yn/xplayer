#include "PlayerUI.h"

#include "DebugOverlay.h"
#include "DrawControls.h"
#include "PlaybackConfig.h"
#include "Player/PlayerUIWidgets.h"
#include "Player/PlayerScreenshot.h"
#include "Player/PlayerSystemStatus.h"
#include "UIFonts.h"

#include <SDL2/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

extern SpeedDropdownState& getSpeedDropdownState();

bool initializePlayerStatusServices() {
    return initializeSystemStatusServices();
}

void cleanupPlayerStatusServices() {
    cleanupSystemStatusServices();
}

namespace {

bool uiHasMultiAudio(const PlayerResources& p) {
    return p.audioTracks.size() > 1;
}

bool uiHasSubtitles(const PlayerResources& p) {
    return !p.subtitleTracks.empty();
}

int uiVolumeFocusIndex() {
    return 0;
}

int uiAudioFocusIndex() {
    return 1;
}

int uiSpeedFocusIndex(const PlayerResources& p) {
    return uiAudioFocusIndex() + (uiHasMultiAudio(p) ? 1 : 0);
}

int uiStartFocusIndex(const PlayerResources& p) {
    return uiSpeedFocusIndex(p) + 1;
}

int uiRewindFocusIndex(const PlayerResources& p) {
    return uiStartFocusIndex(p) + 1;
}

int uiPlayFocusIndex(const PlayerResources& p) {
    return uiRewindFocusIndex(p) + 1;
}

int uiForwardFocusIndex(const PlayerResources& p) {
    return uiPlayFocusIndex(p) + 1;
}

int uiEndFocusIndex(const PlayerResources& p) {
    return uiForwardFocusIndex(p) + 1;
}

int uiScreenshotFocusIndex(const PlayerResources& p) {
    return uiEndFocusIndex(p) + 1;
}

int uiSubtitleFocusIndex(const PlayerResources& p) {
    return uiScreenshotFocusIndex(p) + 1;
}

int uiMuteFocusIndex(const PlayerResources& p) {
    return uiSubtitleFocusIndex(p) + (uiHasSubtitles(p) ? 1 : 0);
}

int uiBrightnessFocusIndex(const PlayerResources& p) {
    return uiMuteFocusIndex(p) + 1;
}

bool isEffectivelyMuted(const PlaybackState& playback) {
    return playback.muted || playback.volumeLevel <= 0.001f;
}

void drawMuteBarIcon(SDL_Renderer* renderer, int x, int y, int size,
                     bool muted, const SDL_Color& color) {
    if (!renderer || size <= 0)
        return;

    const int midY = y + size / 2;
    const int coneW = std::max(6, size / 3);
    const int coneH = std::max(8, (size * 3) / 5);
    const SDL_Rect body = { x + 2, midY - coneH / 4, coneW / 2, coneH / 2 };

    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_RenderFillRect(renderer, &body);

    for (int i = 0; i < coneW; ++i) {
        const int halfSpan = std::max(1, ((i + 1) * (coneH / 2)) / coneW);
        SDL_RenderDrawLine(renderer, x + 2 + coneW / 2 + i, midY - halfSpan,
                           x + 2 + coneW / 2 + i, midY + halfSpan);
    }

    const int waveStartX = x + 4 + coneW + coneW / 2;
    if (muted) {
        const SDL_Color muteColor = { 255, 95, 95, 255 };
        SDL_SetRenderDrawColor(renderer, muteColor.r, muteColor.g, muteColor.b, muteColor.a);
        const int crossSize = std::max(8, size / 3);
        SDL_RenderDrawLine(renderer, waveStartX, midY - crossSize / 2,
                           waveStartX + crossSize, midY + crossSize / 2);
        SDL_RenderDrawLine(renderer, waveStartX + 1, midY - crossSize / 2,
                           waveStartX + crossSize + 1, midY + crossSize / 2);
        SDL_RenderDrawLine(renderer, waveStartX, midY + crossSize / 2,
                           waveStartX + crossSize, midY - crossSize / 2);
        SDL_RenderDrawLine(renderer, waveStartX + 1, midY + crossSize / 2,
                           waveStartX + crossSize + 1, midY - crossSize / 2);
    } else {
        SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
        SDL_RenderDrawLine(renderer, waveStartX, midY - size / 6, waveStartX, midY + size / 6);
        SDL_RenderDrawLine(renderer, waveStartX + 4, midY - size / 4, waveStartX + 4, midY + size / 4);
    }
}

} // namespace

bool renderPlayerUI(PlayerResources& p, DebugInfo& debug, PlaybackState& playback,
                    int outputW, int outputH) {
    if (!p.renderer || outputW <= 0 || outputH <= 0)
        return false;

    const Uint32 now = SDL_GetTicks();
    const Uint32 autoHideDelayMs = playbackAutoHideDelayMs();
    const SystemStatusSnapshot sysStatus = updateSystemStatus(now);

    resyncOverlayGLState(p.renderer);
    SDL_RenderSetViewport(p.renderer, nullptr);
    SDL_RenderSetClipRect(p.renderer, nullptr);

    const float brightness = std::clamp(playback.brightnessLevel, 0.0f, 1.0f);
    if (brightness < 0.999f) {
        const Uint8 overlayAlpha = static_cast<Uint8>(
            std::lround((1.0f - brightness) * 255.0f));
        if (overlayAlpha > 0) {
            SDL_SetRenderDrawBlendMode(p.renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(p.renderer, 0, 0, 0, overlayAlpha);
            SDL_RenderFillRect(p.renderer, nullptr);
            SDL_SetRenderDrawBlendMode(p.renderer, SDL_BLENDMODE_NONE);
        }
    }

    SpeedDropdownState& speedDropdown = getSpeedDropdownState();
    if (playback.screenLocked)
        speedDropdown.open = false;

    if (playback.barVisible &&
        !playback.padControlNavigationActive &&
        !speedDropdown.open &&
        autoHideDelayMs > 0 &&
        now - playback.barLastInteractionTime >= autoHideDelayMs) {
        playback.barVisible = false;
        playback.barLastInteractionTime = 0;
    }

    if (!playback.screenLocked && (playback.padControlNavigationActive || speedDropdown.open))
        playback.barVisible = true;

    if (playback.switchStatusVisible &&
        autoHideDelayMs > 0 &&
        now - playback.switchStatusLastInteractionTime >= autoHideDelayMs) {
        playback.switchStatusVisible = false;
        playback.switchStatusLastInteractionTime = 0;
    }

    const double elapsedSec = std::max(0.0, playback.timelineOffsetSec);
    const double totalSec = std::max(0.0, p.durationSeconds);

    const int barWidth = static_cast<int>(outputW * 0.65);
    const int barX = (outputW - barWidth) / 2;
    const int barY = outputH - 95;
    const int centerX = outputW / 2;
    const int buttonY = barY + 49;
    const int playX = centerX - 21;
    const int speedX = playX - 180 - 12;

    if (playback.barVisible) {
        char currentText[32];
        char totalText[32];
        formatPlaybackTime(elapsedSec, currentText, sizeof(currentText));
        formatPlaybackTime(totalSec, totalText, sizeof(totalText));

        const SDL_Color textColor = { 255, 255, 255, 255 };
        const int timeGap = 24;
        const int timeY = barY - 12;

        drawUITextRightAligned(p.renderer, currentText, barX - timeGap, timeY, 24, textColor);
        drawUIText(p.renderer, totalText, barX + barWidth + timeGap, timeY, 24, textColor);

        const int iconSize = 32;
        const SDL_Color iconColor = { 255, 255, 255, 255 };
        const bool hasMultiAudio = uiHasMultiAudio(p);
        const bool hasSubtitles = uiHasSubtitles(p);

        const int rewindX = playX - 60;
        const int startX = playX - 120;
        const int audioX = hasMultiAudio ? playX - 246 : -999;
        const int forwardX = playX + 60;
        const int endX = playX + 120;
        const int screenshotX = playX + 180;
        const int subtitleX = hasSubtitles ? playX + 240 : -999;
        const int muteX = hasSubtitles ? (subtitleX + 56) : (screenshotX + 56);
        const int focusIndex = playback.padControlFocusIndex;

        if (hasMultiAudio) {
            drawAudioTrackIcon(p.renderer, audioX, buttonY, iconSize, iconSize, iconColor);
            if (playback.padControlNavigationActive && focusIndex == uiAudioFocusIndex())
                drawPlaybackFocusFrame(p.renderer, audioX, buttonY, false, true);
        }

        char speedText[16];
        std::snprintf(speedText, sizeof(speedText), "%.2fx", playback.playbackSpeed);
        drawUITextCenteredAt(p.renderer, speedText, speedX + 27, buttonY + 7, 20, textColor);
        if (playback.padControlNavigationActive && focusIndex == uiSpeedFocusIndex(p))
            drawPlaybackFocusFrame(p.renderer, speedX, buttonY, true);

        drawJumpStartIcon(p.renderer, startX, buttonY, iconSize, iconSize, iconColor);
        if (playback.padControlNavigationActive && focusIndex == uiStartFocusIndex(p))
            drawPlaybackFocusFrame(p.renderer, startX, buttonY, false);

        drawRewindIcon(p.renderer, rewindX, buttonY, iconSize, iconSize, iconColor);
        if (playback.padControlNavigationActive && focusIndex == uiRewindFocusIndex(p))
            drawPlaybackFocusFrame(p.renderer, rewindX, buttonY, false);

        if (playback.paused) {
            drawTriangleRight(p.renderer, playX + iconSize / 4, buttonY,
                              iconSize, iconSize, iconColor);
        } else {
            drawPauseIcon(p.renderer, playX, buttonY, iconSize, iconSize, iconColor);
        }
        if (playback.padControlNavigationActive && focusIndex == uiPlayFocusIndex(p))
            drawPlaybackFocusFrame(p.renderer, playX, buttonY, false);

        drawForwardIcon(p.renderer, forwardX, buttonY, iconSize, iconSize, iconColor);
        if (playback.padControlNavigationActive && focusIndex == uiForwardFocusIndex(p))
            drawPlaybackFocusFrame(p.renderer, forwardX, buttonY, false);

        drawJumpEndIcon(p.renderer, endX, buttonY, iconSize, iconSize, iconColor);
        if (playback.padControlNavigationActive && focusIndex == uiEndFocusIndex(p))
            drawPlaybackFocusFrame(p.renderer, endX, buttonY, false);

        drawCameraIcon(p.renderer, screenshotX, buttonY, iconSize, iconSize, iconColor);
        if (playback.padControlNavigationActive && focusIndex == uiScreenshotFocusIndex(p))
            drawPlaybackFocusFrame(p.renderer, screenshotX, buttonY, false);

        if (hasSubtitles) {
            drawSubTrackIcon(p.renderer, subtitleX, buttonY, iconSize, iconSize, iconColor);
            if (playback.padControlNavigationActive && focusIndex == uiSubtitleFocusIndex(p))
                drawPlaybackFocusFrame(p.renderer, subtitleX, buttonY, false);
        }

        drawMuteBarIcon(p.renderer, muteX, buttonY, iconSize,
                        isEffectivelyMuted(playback), iconColor);
        if (playback.padControlNavigationActive && focusIndex == uiMuteFocusIndex(p))
            drawPlaybackFocusFrame(p.renderer, muteX, buttonY, false);

        drawProgressTimeline(p.renderer, outputW, outputH, elapsedSec, totalSec);
    }

    if (!playback.trackNotificationText.empty()) {
        if (now - playback.trackNotificationTimer < 2000) {
            const SDL_Color textColor = { 255, 255, 255, 255 };
            drawUITextCentered(p.renderer, playback.trackNotificationText.c_str(),
                               outputH - 150, 28, textColor);
        } else {
            playback.trackNotificationText.clear();
        }
    }

    const int volumeFocusIndex = uiVolumeFocusIndex();
    const int brightnessFocusIndex = uiBrightnessFocusIndex(p);
    const bool volumeHasPadFocus = playback.padControlNavigationActive &&
                                   playback.padControlFocusIndex == volumeFocusIndex;
    const bool brightnessHasPadFocus = playback.padControlNavigationActive &&
                                      playback.padControlFocusIndex == brightnessFocusIndex;

    const bool volumeTimerActive = playback.volumeBarTimer > 0 &&
                                   (autoHideDelayMs == 0 ||
                                    now - playback.volumeBarTimer < autoHideDelayMs);
    if (playback.isDraggingVolume || volumeHasPadFocus || volumeTimerActive) {
        drawCircularControl(p.renderer, 100, outputH / 2, 52,
                            playback.volumeLevel, true, { 255, 255, 255, 255 });
        if (volumeHasPadFocus) {
            drawCircularPlaybackFocusFrame(p.renderer, 100, outputH / 2,
                                           playback.padControlAdjustMode);
        }
    } else if (playback.volumeBarTimer > 0) {
        playback.volumeBarTimer = 0;
    }

    const bool brightnessTimerActive = playback.brightnessBarTimer > 0 &&
                                      (autoHideDelayMs == 0 ||
                                       now - playback.brightnessBarTimer < autoHideDelayMs);
    if (playback.isDraggingBrightness || brightnessHasPadFocus || brightnessTimerActive) {
        drawCircularControl(p.renderer, outputW - 100, outputH / 2, 52,
                            playback.brightnessLevel, false, { 255, 255, 255, 255 });
        if (brightnessHasPadFocus) {
            drawCircularPlaybackFocusFrame(p.renderer, outputW - 100, outputH / 2,
                                           playback.padControlAdjustMode);
        }
    } else if (playback.brightnessBarTimer > 0) {
        playback.brightnessBarTimer = 0;
    }

    if (speedDropdown.open) {
        drawSpeedDropdownWindow(p.renderer, outputW, buttonY, speedX,
                                getPlaybackSpeedOptions(), speedDropdown,
                                playback.playbackSpeed, autoHideDelayMs);
    }

    drawTrackSelectorUI(p);

    if (debug.displayMode == 1)
        drawMinimalDebugOverlay(p.renderer, debug, playback, p, outputW);
    else if (debug.displayMode == 2)
        drawDebug(p, debug, playback.paused);

    processScreenshotRequest(p, playback, outputW, outputH);
    drawLockControl(p.renderer, outputW, playback.lockIconVisible,
                    playback.screenLocked, playback.lockIconLastInteractionTime,
                    playback.lockIconHideDelay);
    drawScreenshotFlash(p.renderer, outputW, outputH);

    if (playback.switchStatusVisible) {
        drawSwitchStatusOverlay(p.renderer, outputW, sysStatus.batteryPercent,
                                sysStatus.batteryCharging, sysStatus.wifiStrength,
                                sysStatus.clockText);
    }

    SDL_RenderPresent(p.renderer);
    flushPendingScreenshotSave(playback);
    return true;
}