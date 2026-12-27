#include "PlayerUI.h"

#include "DebugSupport.h"
#include "DrawControls.h"
#include "PlaybackConfig.h"
#include "Player/PlaybackResumePrompt.h"
#include "Player/PlayerUIWidgets.h"
#include "Player/PlayerScreenshot.h"
#include "Player/PlayerSystemStatus.h"
#include "UIFonts.h"

#include <SDL2/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>
#include <vector>

extern SpeedDropdownState& getSpeedDropdownState();
extern bool isAspectDropdownOpen();
extern int getAspectDropdownSelectedIndex();
extern const std::vector<std::pair<int, const char*>>& getPlaybackAspectOptions();
extern void drawAspectDropdownWindow(SDL_Renderer* renderer,
                                     int outputW,
                                     int buttonY,
                                     int aspectX,
                                     int selectedIndex,
                                     int activeAspectMode);
extern void updateAspectDropdownTimeout(Uint32 now, Uint32 autoHideDelayMs);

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

int uiAspectFocusIndex(const PlayerResources& p) {
    return uiMuteFocusIndex(p) + 1;
}

int uiRotateFocusIndex(const PlayerResources& p) {
    return uiAspectFocusIndex(p) + 1;
}

int uiBrightnessFocusIndex(const PlayerResources& p) {
    return uiRotateFocusIndex(p) + 1;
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

static SDL_Texture* sUiRotationTexture = nullptr;
static int sUiRotationTexW = 0;
static int sUiRotationTexH = 0;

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

    const int screenW = outputW;
    const int screenH = outputH;
    const int rotationDeg = playbackVideoRotationDegrees();
    const int displayDeg = (360 - (rotationDeg % 360)) % 360;
    const bool rotateUI = (displayDeg != 0);
    int uiW = screenW;
    int uiH = screenH;
    if (displayDeg == 90 || displayDeg == 270) {
        uiW = screenH;
        uiH = screenW;
    }
    SDL_Texture* previousTarget = nullptr;
    bool uiTargetActive = false;
    if (rotateUI) {
        if (!sUiRotationTexture || sUiRotationTexW != uiW || sUiRotationTexH != uiH) {
            if (sUiRotationTexture) {
                SDL_DestroyTexture(sUiRotationTexture);
                sUiRotationTexture = nullptr;
            }
            sUiRotationTexture = SDL_CreateTexture(
                p.renderer, SDL_PIXELFORMAT_RGBA8888,
                SDL_TEXTUREACCESS_TARGET, uiW, uiH);
            sUiRotationTexW = uiW;
            sUiRotationTexH = uiH;
            if (sUiRotationTexture)
                SDL_SetTextureBlendMode(sUiRotationTexture, SDL_BLENDMODE_BLEND);
        }
        if (sUiRotationTexture) {
            previousTarget = SDL_GetRenderTarget(p.renderer);
            if (SDL_SetRenderTarget(p.renderer, sUiRotationTexture) == 0) {
                uiTargetActive = true;
                SDL_SetRenderDrawBlendMode(p.renderer, SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(p.renderer, 0, 0, 0, 0);
                SDL_RenderClear(p.renderer);
                SDL_RenderSetViewport(p.renderer, nullptr);
                SDL_RenderSetClipRect(p.renderer, nullptr);
                outputW = uiW;
                outputH = uiH;
            }
        }
    }

    updateAspectDropdownTimeout(now, autoHideDelayMs);

    SpeedDropdownState& speedDropdown = getSpeedDropdownState();
    const bool aspectOpen = isAspectDropdownOpen();
    if (playback.screenLocked)
        speedDropdown.open = false;

    if (playback.barVisible &&
        !playback.padControlNavigationActive &&
        !speedDropdown.open &&
        !aspectOpen &&
        autoHideDelayMs > 0 &&
        now - playback.barLastInteractionTime >= autoHideDelayMs) {
        playback.barVisible = false;
        playback.barLastInteractionTime = 0;
    }

    if (!playback.screenLocked && (playback.padControlNavigationActive || speedDropdown.open || aspectOpen))
        playback.barVisible = true;

    const int statusOverlayMode = playbackStatusOverlayMode();
    if (statusOverlayMode == XPlayerStatusOverlayOff) {
        playback.switchStatusVisible = false;
    } else if (statusOverlayMode == XPlayerStatusOverlayAlwaysOn) {
        playback.switchStatusVisible = true;
    } else if (playback.switchStatusVisible &&
               autoHideDelayMs > 0 &&
               now - playback.switchStatusLastInteractionTime >= autoHideDelayMs) {
        playback.switchStatusVisible = false;
        playback.switchStatusLastInteractionTime = 0;
    }

    const double elapsedSec = std::max(0.0, playback.timelineOffsetSec);
    const double totalSec = std::max(0.0, p.durationSeconds);

    const int barWidth = static_cast<int>(
        (double)outputW * playbackHudWidthFactor() / 100.0);
    const int barX = (outputW - barWidth) / 2;
    const int barY = outputH - 95;
    const int centerX = outputW / 2;
    const int buttonY = barY + 49;
    const bool compactUI = (outputW < 1000);
    const int playX = centerX - 21;
    const int step = compactUI ? 48 : 60;
    const int smallStep = compactUI ? 44 : 56;
    const int speedX = playX - (compactUI ? 152 : 192);

    const int iconSize = 32;
    const bool hasMultiAudio = uiHasMultiAudio(p);
    const bool hasSubtitles = uiHasSubtitles(p);
    const int screenshotX = playX + (compactUI ? 144 : 180);
    const int subtitleX = hasSubtitles ? playX + (compactUI ? 192 : 240) : -999;
    const int muteX = hasSubtitles ? (subtitleX + smallStep) : (screenshotX + smallStep);
    const int aspectX = muteX + smallStep;
    const int rotateX = aspectX + smallStep;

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

        const SDL_Color iconColor = { 255, 255, 255, 255 };
        const int rewindX = playX - step;
        const int startX = playX - step * 2;
        const int audioX = hasMultiAudio ? playX - (compactUI ? 200 : 246) : -999;
        const int forwardX = playX + step;
        const int endX = playX + step * 2;
        const int focusIndex = playback.padControlFocusIndex;

        if (hasMultiAudio) {
            drawAudioTrackIcon(p.renderer, audioX, buttonY, iconSize, iconSize, iconColor);
            if (playback.padControlNavigationActive && focusIndex == uiAudioFocusIndex())
                drawPlaybackFocusFrame(p.renderer, audioX, buttonY, false, true);
        }

        char speedText[16];
        std::snprintf(speedText, sizeof(speedText), "%.2fx", playback.playbackSpeed);
        drawUITextCenteredAt(p.renderer, speedText, speedX + 27, buttonY + 3, 20, textColor);
        if (playback.padControlNavigationActive && focusIndex == uiSpeedFocusIndex(p))
            drawPlaybackFocusFrame(p.renderer, speedX, buttonY - 4, true);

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

        drawUITextCenteredAt(p.renderer, "AR", aspectX + 16, buttonY + 3, 20, textColor);
        if (playback.padControlNavigationActive && focusIndex == uiAspectFocusIndex(p))
            drawPlaybackFocusFrame(p.renderer, aspectX, buttonY - 4, false);

        {
            const char* rotLabel = playbackVideoRotationLabel(playbackVideoRotation());
            drawUITextCenteredAt(p.renderer, rotLabel, rotateX + 16, buttonY + 3, 20, textColor);
            if (playback.padControlNavigationActive && focusIndex == uiRotateFocusIndex(p))
                drawPlaybackFocusFrame(p.renderer, rotateX, buttonY - 4, false);
        }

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

    if (aspectOpen) {
        drawAspectDropdownWindow(p.renderer, outputW, buttonY, aspectX,
                                 getAspectDropdownSelectedIndex(),
                                 playbackAspectRatio());
    }

    drawTrackSelectorUI(p);

    if (debug.displayMode != 0) {
        // El texto del overlay usa texturas: resincroniza el estado GL justo
        // antes de dibujarlo (mpv y el resto de la UI ya han renderizado).
        resyncOverlayGLState(p.renderer);
        debug.visible = (debug.displayMode == 2);
    }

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

    if (playback.resumePromptActive) {
        const SDL_Rect panel = playbackResumePromptPanelRect(outputW, outputH);
        const SDL_Rect resumeButton =
            playbackResumePromptButtonRect(outputW, outputH, true);
        const SDL_Rect startOverButton =
            playbackResumePromptButtonRect(outputW, outputH, false);

        const int positionSeconds = static_cast<int>(
            std::max(0.0, playback.resumePromptPositionSeconds));
        char positionText[64] = {};
        std::snprintf(positionText, sizeof(positionText),
                      "Saved position: %02d:%02d",
                      positionSeconds / 3600,
                      (positionSeconds / 60) % 60);
        if (positionSeconds < 3600) {
            std::snprintf(positionText, sizeof(positionText),
                          "Saved position: %02d:%02d",
                          positionSeconds / 60, positionSeconds % 60);
        } else {
            std::snprintf(positionText, sizeof(positionText),
                          "Saved position: %02d:%02d:%02d",
                          positionSeconds / 3600,
                          (positionSeconds / 60) % 60,
                          positionSeconds % 60);
        }

        SDL_SetRenderDrawBlendMode(p.renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(p.renderer, 0, 0, 0, 185);
        SDL_RenderFillRect(p.renderer, nullptr);
        SDL_SetRenderDrawColor(p.renderer, 16, 23, 38, 250);
        SDL_RenderFillRect(p.renderer, &panel);
        SDL_SetRenderDrawColor(p.renderer, 80, 145, 210, 255);
        SDL_RenderDrawRect(p.renderer, &panel);

        const SDL_Color promptText = {245, 248, 255, 255};
        const SDL_Color promptMuted = {180, 193, 214, 255};
        drawUITextCenteredAt(p.renderer, "Resume Playback?",
                             outputW / 2, panel.y + 38, 28, promptText, true);
        drawUITextCenteredAt(p.renderer, positionText,
                             outputW / 2, panel.y + 88, 18, promptMuted, false);

        const SDL_Rect buttons[] = {resumeButton, startOverButton};
        for (int i = 0; i < 2; ++i) {
            const bool selected =
                (i == 0) == playback.resumePromptChoiceResume;
            const SDL_Rect& button = buttons[i];
            if (selected) {
                SDL_SetRenderDrawColor(p.renderer, 36, 76, 118, 255);
                SDL_RenderFillRect(p.renderer, &button);
                SDL_SetRenderDrawColor(p.renderer, 96, 178, 242, 255);
            } else {
                SDL_SetRenderDrawColor(p.renderer, 28, 39, 62, 255);
                SDL_RenderFillRect(p.renderer, &button);
                SDL_SetRenderDrawColor(p.renderer, 76, 94, 122, 255);
            }
            SDL_RenderDrawRect(p.renderer, &button);
        }

        const SDL_Color resumeColor = playback.resumePromptChoiceResume
            ? promptText : promptMuted;
        const SDL_Color startOverColor = playback.resumePromptChoiceResume
            ? promptMuted : promptText;
        drawUITextCenteredAt(p.renderer, "Resume",
                             resumeButton.x + resumeButton.w / 2,
                             resumeButton.y + 16, 18, resumeColor, true);
        drawUITextCenteredAt(p.renderer, "Start over",
                             startOverButton.x + startOverButton.w / 2,
                             startOverButton.y + 16, 18, startOverColor, true);
        SDL_SetRenderDrawBlendMode(p.renderer, SDL_BLENDMODE_NONE);
    }

    if (uiTargetActive && sUiRotationTexture) {
        SDL_SetRenderTarget(p.renderer, previousTarget);
        SDL_RenderSetViewport(p.renderer, nullptr);
        SDL_RenderSetClipRect(p.renderer, nullptr);
        SDL_SetRenderDrawBlendMode(p.renderer, SDL_BLENDMODE_BLEND);
        const float cx = screenW * 0.5f;
        const float cy = screenH * 0.5f;
        const float hw = uiW * 0.5f;
        const float hh = uiH * 0.5f;
        const float a = static_cast<float>(displayDeg) * 3.14159265358979323846f / 180.0f;
        const float ca = std::cos(a);
        const float sa = std::sin(a);
        const SDL_FPoint local[4] = {{-hw, -hh}, {hw, -hh}, {hw, hh}, {-hw, hh}};
        const SDL_FPoint uv[4] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
        SDL_Vertex verts[4];
        for (int i = 0; i < 4; ++i) {
            const float rx = local[i].x * ca + local[i].y * sa;
            const float ry = -local[i].x * sa + local[i].y * ca;
            verts[i].position = {cx + rx, cy + ry};
            verts[i].color = {255, 255, 255, 255};
            verts[i].tex_coord = uv[i];
        }
        static const int indices[6] = {0, 1, 2, 0, 2, 3};
        SDL_RenderGeometry(p.renderer, sUiRotationTexture, verts, 4, indices, 6);
        SDL_SetRenderDrawBlendMode(p.renderer, SDL_BLENDMODE_NONE);
    }

    SDL_RenderPresent(p.renderer);
    flushPendingScreenshotSave(playback);
    return true;
}