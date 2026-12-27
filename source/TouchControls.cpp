#include "Player/TrackLayout.h"
#include "TouchControls.h"

#include "Config/PlaybackConfig.h"
#include "DrawControls.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

void mapTouchToUILogical(int screenW, int screenH, int& x, int& y) {
    const int rot = playbackVideoRotationDegrees();
    if (rot == 0 || screenW <= 0 || screenH <= 0)
        return;
    const int uiW = (rot == 90 || rot == 270) ? screenH : screenW;
    const int uiH = (rot == 90 || rot == 270) ? screenW : screenH;
    const int sx = x;
    const int sy = y;
    switch (rot) {
        case 90:
            x = sy;
            y = uiH - sx;
            break;
        case 180:
            x = uiW - sx;
            y = uiH - sy;
            break;
        case 270:
            x = uiW - sy;
            y = sx;
            break;
        default:
            break;
    }
}

namespace {

} // namespace

extern SpeedDropdownState& getSpeedDropdownState();
extern void setSpeedDropdownHoldMs(Uint32 holdMs);
extern bool isAspectDropdownOpen();
extern void openAspectDropdown(PlaybackState& playback);
extern void applyAspectSelection(PlaybackState& playback, int optionIndex);
extern int getAspectDropdownSelectedIndex();
extern int getAspectDropdownOptionAt(int outputW, int buttonY, int aspectX,
                                     int optionCount, int px, int py);
extern const std::vector<std::pair<int, const char*>>& getPlaybackAspectOptions();

extern int getSpeedDropdownOptionAt(int outputW, int buttonY, int speedX,
                                    int optionCount, int px, int py);
extern const std::vector<float>& getPlaybackSpeedOptions();

static const int TOUCH_DRAG_THRESHOLD = 8;
static constexpr float PI = 3.14159265358979323846f;
static constexpr float TWO_PI = 6.28318530717958647692f;

static void getTouchCoords(SDL_Renderer* renderer, const SDL_Event& event,
                           int& outX, int& outY) {
    int outputW = 0;
    int outputH = 0;
    SDL_GetRendererOutputSize(renderer, &outputW, &outputH);

    switch (event.type) {
        case SDL_FINGERDOWN:
        case SDL_FINGERUP:
        case SDL_FINGERMOTION:
            outX = static_cast<int>(event.tfinger.x * outputW);
            outY = static_cast<int>(event.tfinger.y * outputH);
            break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
            outX = event.button.x;
            outY = event.button.y;
            break;
        case SDL_MOUSEMOTION:
            outX = event.motion.x;
            outY = event.motion.y;
            break;
        default:
            break;
    }
}

static float getControlAngle(int x, int y, int centerX, int centerY) {
    return std::atan2(static_cast<float>(y - centerY),
                      static_cast<float>(x - centerX));
}

static float getAngleDelta(float currentAngle, float previousAngle) {
    float delta = currentAngle - previousAngle;

    while (delta > PI)
        delta -= TWO_PI;

    while (delta < -PI)
        delta += TWO_PI;

    return delta;
}

static void resetCircularTouchState(PlaybackState& playback) {
    playback.isDraggingVolume = false;
    playback.isDraggingBrightness = false;
    playback.volumeTouchPending = false;
    playback.brightnessTouchPending = false;
    playback.volumeAngleInitialized = false;
    playback.brightnessAngleInitialized = false;
}

static bool isLockControlHit(int x, int y, int outputW) {
    constexpr int zoneW = 90;
    constexpr int zoneH = 90;

    return x >= outputW - zoneW && x <= outputW &&
           y >= 0 && y <= zoneH;
}

static constexpr Uint32 LOCK_PRESS_TIMEOUT_MS = 1000;
static constexpr Uint32 LOCK_ICON_IDLE_MS = 2500;
static constexpr Uint32 LOCK_ICON_FEEDBACK_MS = 2000;

bool handleLockControlTouch(SDL_Renderer* renderer, const SDL_Event& event,
                            PlaybackState& playback) {
    if (!renderer)
        return false;

    const bool isFingerDown = event.type == SDL_FINGERDOWN;
    const bool isFingerUp = event.type == SDL_FINGERUP;
    const bool isMouseDown = event.type == SDL_MOUSEBUTTONDOWN &&
                             event.button.button == SDL_BUTTON_LEFT;
    const bool isMouseUp = event.type == SDL_MOUSEBUTTONUP &&
                           event.button.button == SDL_BUTTON_LEFT;

    if (!isFingerDown && !isFingerUp && !isMouseDown && !isMouseUp)
        return false;

    const Uint32 now = SDL_GetTicks();

    if (isFingerUp || isMouseUp) {
        playback.lockPressActive = false;
        return false;
    }

    const Uint32 eventTime = isFingerDown ? event.tfinger.timestamp
                                          : event.button.timestamp;
    const Uint32 pressTime = eventTime != 0 ? eventTime : now;

    int x = 0;
    int y = 0;
    int outputW = 0;
    int outputH = 0;

    if (SDL_GetRendererOutputSize(renderer, &outputW, &outputH) != 0)
        return false;

    const int screenW = outputW;
    const int screenH = outputH;
    getTouchCoords(renderer, event, x, y);
    mapTouchToUILogical(screenW, screenH, x, y);
    const int rotDeg = playbackVideoRotationDegrees();
    if (rotDeg == 90 || rotDeg == 270) {
        outputW = screenH;
        outputH = screenW;
    }

    if (!isLockControlHit(x, y, outputW))
        return false;

    if (playback.lockPressActive && pressTime - playback.lockPressTime < LOCK_PRESS_TIMEOUT_MS)
        return true;

    playback.lockPressActive = true;
    playback.lockPressTime = pressTime;

    resetCircularTouchState(playback);

    if (!playback.lockIconVisible) {
        playback.lockIconVisible = true;
        playback.lockIconLastInteractionTime = now;
        playback.lockIconHideDelay = LOCK_ICON_IDLE_MS;
        return true;
    }

    playback.screenLocked = !playback.screenLocked;
    playback.lockIconVisible = true;
    playback.lockIconLastInteractionTime = now;
    playback.lockIconHideDelay = LOCK_ICON_FEEDBACK_MS;

    if (playback.screenLocked) {
        playback.padControlNavigationActive = false;
        playback.padControlAdjustMode = false;
        playback.brightnessBarTimer = 0;
        playback.volumeBarTimer = 0;
        playback.padControlPreviousDirection = 0;
        playback.barVisible = false;
        playback.barLastInteractionTime = 0;
    } else {
        playback.barVisible = true;
        playback.barLastInteractionTime = now;
    }

    playback.trackNotificationText = playback.screenLocked
        ? "Screen Locked (Touch)"
        : "Screen Unlocked";
    playback.trackNotificationTimer = now;
    return true;
}

bool processTrackSelectorTouch(SDL_Renderer* renderer, const SDL_Event& event,
                               int totalTracks, int currentSelectedIndex,
                               int& outSelectedTrackIndex) {
    outSelectedTrackIndex = -1;

    if (event.type != SDL_FINGERDOWN)
        return false;

    int mouseX = 0;
    int mouseY = 0;
    int outputW = 0;
    int outputH = 0;

    SDL_GetRendererOutputSize(renderer, &outputW, &outputH);
    const int screenW = outputW;
    const int screenH = outputH;
    getTouchCoords(renderer, event, mouseX, mouseY);
    mapTouchToUILogical(screenW, screenH, mouseX, mouseY);
    const int rotDeg = playbackVideoRotationDegrees();
    if (rotDeg == 90 || rotDeg == 270) {
        outputW = screenH;
        outputH = screenW;
    }

    const TrackLayout layout(outputW, outputH,
        getTrackSelectorType() == TrackSelectorType::Audio, totalTracks, currentSelectedIndex);
    if (layout.first > 0 && layout.pageHit(false, mouseX, mouseY)) {
        setTrackSelectorIndex(layout.first - 1);
    } else if (layout.first + layout.rows < totalTracks && layout.pageHit(true, mouseX, mouseY)) {
        setTrackSelectorIndex(std::min(totalTracks - 1, layout.first + 2 * layout.rows - 1));
    } else {
        outSelectedTrackIndex = layout.hit(mouseX, mouseY);
    }
    return true;
}

void processTouchEvent(PlayerResources& p, PlaybackState& playback,
                       DebugInfo& debug, const SDL_Event& event,
                       bool& backToMenu) {
    (void)backToMenu;

    int outputW = 0;
    int outputH = 0;

    SDL_GetRendererOutputSize(p.renderer, &outputW, &outputH);
    const int screenW = outputW;
    const int screenH = outputH;
    const int rotDeg = playbackVideoRotationDegrees();
    if (rotDeg == 90 || rotDeg == 270) {
        outputW = screenH;
        outputH = screenW;
    }

    if (event.type == SDL_FINGERDOWN) {
        int mouseX = 0;
        int mouseY = 0;

        getTouchCoords(p.renderer, event, mouseX, mouseY);
        mapTouchToUILogical(screenW, screenH, mouseX, mouseY);

        const Uint32 now = SDL_GetTicks();

        if (playback.screenLocked)
            return;

        const bool bottomArea = mouseY >= outputH * 0.75f;
        const bool isMiddleVertical =
            mouseY >= outputH * 0.35f &&
            mouseY <= outputH * 0.65f;
        const bool isVolumeZone = (mouseX < outputW * 0.25f) && isMiddleVertical;
        const bool isBrightnessZone = (mouseX > outputW * 0.75f) && isMiddleVertical;

        if (mouseY < outputH * 0.25f ||
            (!bottomArea && !isVolumeZone && !isBrightnessZone)) {
            playback.switchStatusVisible = true;
            playback.switchStatusLastInteractionTime = now;
        }

        const bool barWasVisible = playback.barVisible;
        if (bottomArea) {
            playback.barVisible = true;
            playback.barLastInteractionTime = now;
        }

        // Primer toque: solo muestra controles, no dispara acciones.
        if (!barWasVisible && bottomArea)
            return;

        if (debug.displayMode == 2) {
            if (isDebugRawModalOpen()) {
                toggleDebugRawModal(0);
                return;
            }

            if (mouseY >= 96 && mouseY <= 144) {
                const int tabStarts[4] = { 60, 342, 624, 906 };

                for (int i = 0; i < 4; ++i) {
                    if (mouseX >= tabStarts[i] &&
                        mouseX <= tabStarts[i] + 272) {
                        debug.activeTab = i;
                        return;
                    }
                }
            }

            if (debug.activeTab == 2 &&
                mouseY >= 615 && mouseY <= 643) {
                if (mouseX >= 68 && mouseX <= 568) {
                    toggleDebugRawModal(1);
                    return;
                }

                if (mouseX >= 590 && mouseX <= 1180) {
                    toggleDebugRawModal(2);
                    return;
                }
            }

            return;
        }

        if (isVolumeZone) {
            playback.isDraggingVolume = false;
            playback.isDraggingBrightness = false;

            playback.volumeTouchPending = true;
            playback.brightnessTouchPending = false;

            playback.volumeTouchStartX = mouseX;
            playback.volumeTouchStartY = mouseY;
            playback.volumeTouchStartLevel = playback.volumeLevel;

            playback.volumeLastAngle = getControlAngle(
                mouseX, mouseY, 100, outputH / 2);

            playback.volumeAngleInitialized = true;
            playback.volumeBarTimer = now;

            return;
        }

        if (isBrightnessZone) {
            playback.isDraggingBrightness = false;
            playback.isDraggingVolume = false;

            playback.brightnessTouchPending = true;
            playback.volumeTouchPending = false;

            playback.brightnessTouchStartX = mouseX;
            playback.brightnessTouchStartY = mouseY;
            playback.brightnessTouchStartLevel = playback.brightnessLevel;

            playback.brightnessLastAngle = getControlAngle(
                mouseX, mouseY, outputW - 100, outputH / 2);

            playback.brightnessAngleInitialized = true;
            playback.brightnessBarTimer = now;

            return;
        }

        playback.volumeTouchPending = false;
        playback.brightnessTouchPending = false;
        playback.isDraggingVolume = false;
        playback.isDraggingBrightness = false;
        playback.volumeAngleInitialized = false;
        playback.brightnessAngleInitialized = false;

        const int barWidth = static_cast<int>(
            (double)outputW * playbackHudWidthFactor() / 100.0);
        const int barHeight = 12;
        const int barX = (outputW - barWidth) / 2;
        const int barY = outputH - 95;

        if (!isAspectDropdownOpen() && !getSpeedDropdownState().open &&
            mouseX >= barX && mouseX <= barX + barWidth &&
            mouseY >= barY - 20 &&
            mouseY <= barY + barHeight + 20) {

            if (p.durationSeconds > 0.0) {
                const double progress =
                    static_cast<double>(mouseX - barX) / barWidth;

                seekVideo(p, playback, progress * p.durationSeconds);
            }

            return;
        }

        const int centerX = outputW / 2;
        const int btnY = barY + 49;
        const int btnSize = 42;

        const bool hasMultiAudio = p.audioTracks.size() > 1;
        const bool hasSubtitles = !p.subtitleTracks.empty();
        const bool compactUI = (outputW < 1000);
        const int step = compactUI ? 48 : 60;
        const int smallStep = compactUI ? 44 : 56;

        const int btnPlayX = centerX - 21;
        const int btnRewindX = btnPlayX - step;
        const int btnStartX = btnPlayX - step * 2;
        const int btnSpeedX = btnPlayX - (compactUI ? 152 : 192);
        const int btnAudioX = hasMultiAudio ? btnPlayX - (compactUI ? 200 : 246) : -999;
        const int btnForwardX = btnPlayX + step;
        const int btnEndX = btnPlayX + step * 2;
        const int btnShotX = btnPlayX + (compactUI ? 144 : 180);
        const int btnSubX = hasSubtitles ? btnPlayX + (compactUI ? 192 : 240) : -999;
        const int btnMuteX = hasSubtitles ? (btnSubX + smallStep) : (btnShotX + smallStep);
        const int btnAspectX = btnMuteX + smallStep;
        const int btnRotateX = btnAspectX + smallStep;

        const double elapsedSec = currentPlaybackSeconds(playback);
        const double totalSec = p.durationSeconds;

        {
            SpeedDropdownState& speedDropdown = getSpeedDropdownState();
            if (speedDropdown.open) {
                const auto& speeds = getPlaybackSpeedOptions();
                const int optionCount = static_cast<int>(speeds.size());
                const int hit = getSpeedDropdownOptionAt(
                    outputW, btnY, btnSpeedX, optionCount, mouseX, mouseY);
                if (hit >= 0 && hit < optionCount) {
                    setPlaybackSpeedValue(p, playback, speeds[hit]);
                    speedDropdown.selectedIndex = hit;
                    speedDropdown.open = false;
                    playback.barVisible = true;
                    playback.barLastInteractionTime = SDL_GetTicks();
                    playback.padControlLastInteractionTime = playback.barLastInteractionTime;
                    return;
                }
                // Zona vertical del panel: seleccionar por Y (constantes speed: rowH=38,gap=4,padY=10).
                const int listH = optionCount * 38 + (optionCount - 1) * 4;
                const int panelH = listH + 10 * 2;
                const int panelTop = std::max(16, btnY - panelH - 8);
                if (mouseY >= panelTop - 20 && mouseY < btnY - 4) {
                    const int listTop = panelTop + 10;
                    const int relY = std::clamp(mouseY - listTop, 0, std::max(0, listH - 1));
                    const int idx = std::clamp(relY / (38 + 4), 0, optionCount - 1);
                    setPlaybackSpeedValue(p, playback, speeds[idx]);
                    speedDropdown.selectedIndex = idx;
                    speedDropdown.open = false;
                    playback.barVisible = true;
                    playback.barLastInteractionTime = SDL_GetTicks();
                    playback.padControlLastInteractionTime = playback.barLastInteractionTime;
                    return;
                }
                if (mouseX >= btnSpeedX && mouseX <= btnSpeedX + btnSize &&
                    mouseY >= btnY - 4 && mouseY <= btnY - 4 + btnSize) {
                    speedDropdown.open = false;
                    return;
                }
                speedDropdown.open = false;
                return;
            }
        }

        if (isAspectDropdownOpen()) {
            const auto& aspects = getPlaybackAspectOptions();
            const int optionCount = static_cast<int>(aspects.size());
            const int hit = getAspectDropdownOptionAt(
                outputW, btnY, btnAspectX, optionCount, mouseX, mouseY);
            if (hit >= 0) {
                applyAspectSelection(playback, hit);
                return;
            }
            // Zona vertical del panel: seleccionar por Y (constantes aspect: rowH=32,gap=6,padY=8).
            const int listH = optionCount * 32 + (optionCount - 1) * 6;
            const int panelH = listH + 8 * 2;
            const int panelTop = std::max(16, btnY - panelH - 8);
            if (mouseY >= panelTop - 20 && mouseY < btnY - 4) {
                const int listTop = panelTop + 8;
                const int relY = std::clamp(mouseY - listTop, 0, std::max(0, listH - 1));
                const int idx = std::clamp(relY / (32 + 6), 0, optionCount - 1);
                applyAspectSelection(playback, idx);
                return;
            }
            if (mouseX >= btnAspectX && mouseX <= btnAspectX + btnSize &&
                mouseY >= btnY - 4 && mouseY <= btnY - 4 + btnSize) {
                applyAspectSelection(playback, getAspectDropdownSelectedIndex());
                return;
            }
            // Clic fuera: cerrar sin cambiar
            applyAspectSelection(playback, getAspectDropdownSelectedIndex());
            return;
        }

        if (hasMultiAudio &&
            mouseX >= btnAudioX && mouseX <= btnAudioX + btnSize &&
            mouseY >= btnY && mouseY <= btnY + btnSize) {

            openAudioTrackSelector(p);

        } else if (mouseX >= btnSpeedX &&
                   mouseX <= btnSpeedX + btnSize &&
                   mouseY >= btnY - 4 && mouseY <= btnY - 4 + btnSize) {

            SpeedDropdownState& dropdown = getSpeedDropdownState();
            dropdown.open = true;
            dropdown.selectedIndex = findPlaybackSpeedOptionIndex(playback.playbackSpeed);
            dropdown.lastInteractionTime = SDL_GetTicks();
            setSpeedDropdownHoldMs(0);
            playback.barVisible = true;
            playback.barLastInteractionTime = dropdown.lastInteractionTime;
            playback.padControlLastInteractionTime = dropdown.lastInteractionTime;

        } else if (mouseX >= btnStartX &&
                   mouseX <= btnStartX + btnSize &&
                   mouseY >= btnY && mouseY <= btnY + btnSize) {

            seekVideo(p, playback, 0.0);

        } else if (mouseX >= btnRewindX &&
                   mouseX <= btnRewindX + btnSize &&
                   mouseY >= btnY && mouseY <= btnY + btnSize) {

            seekVideo(p, playback, elapsedSec - 10.0);

        } else if (mouseX >= btnPlayX &&
                   mouseX <= btnPlayX + btnSize &&
                   mouseY >= btnY && mouseY <= btnY + btnSize) {

            setPlaybackPaused(p, playback, !playback.paused);

        } else if (mouseX >= btnForwardX &&
                   mouseX <= btnForwardX + btnSize &&
                   mouseY >= btnY && mouseY <= btnY + btnSize) {

            seekVideo(p, playback, elapsedSec + 10.0);

        } else if (mouseX >= btnEndX &&
                   mouseX <= btnEndX + btnSize &&
                   mouseY >= btnY && mouseY <= btnY + btnSize) {

            if (totalSec > 0.0)
                seekVideo(p, playback, totalSec);

        } else if (mouseX >= btnShotX &&
                   mouseX <= btnShotX + btnSize &&
                   mouseY >= btnY && mouseY <= btnY + btnSize) {

            playback.triggerScreenshot = true;

        } else if (hasSubtitles &&
                   mouseX >= btnSubX && mouseX <= btnSubX + btnSize &&
                   mouseY >= btnY && mouseY <= btnY + btnSize) {

            openSubtitleTrackSelector(p);

        } else if (mouseX >= btnMuteX &&
                   mouseX <= btnMuteX + btnSize &&
                   mouseY >= btnY && mouseY <= btnY + btnSize) {

            playback.toggleMute(now);
        } else if (mouseX >= btnAspectX &&
                   mouseX <= btnAspectX + btnSize &&
                   mouseY >= btnY - 4 && mouseY <= btnY - 4 + btnSize) {

            openAspectDropdown(playback);
        } else if (mouseX >= btnRotateX &&
                   mouseX <= btnRotateX + btnSize &&
                   mouseY >= btnY - 4 && mouseY <= btnY - 4 + btnSize) {

            const int next = (playbackVideoRotation() + 1) % XPlayerVideoRotationCount;
            playbackSetVideoRotation(next);
            playback.trackNotificationText =
                std::string("Rotation: ") + playbackVideoRotationLabel(next);
            playback.trackNotificationTimer = SDL_GetTicks();
        }
    }

    else if (event.type == SDL_FINGERMOTION) {

        if (playback.screenLocked)
            return;

        int mouseX = 0;
        int mouseY = 0;

        getTouchCoords(p.renderer, event, mouseX, mouseY);
        mapTouchToUILogical(screenW, screenH, mouseX, mouseY);

        const Uint32 now = SDL_GetTicks();

        if (playback.volumeTouchPending) {
            const int dx = mouseX - playback.volumeTouchStartX;
            const int dy = mouseY - playback.volumeTouchStartY;

            if ((dx * dx + dy * dy) >=
                TOUCH_DRAG_THRESHOLD * TOUCH_DRAG_THRESHOLD) {

                playback.volumeTouchPending = false;
                playback.isDraggingVolume = true;
            }
        }

        if (playback.brightnessTouchPending) {
            const int dx = mouseX - playback.brightnessTouchStartX;
            const int dy = mouseY - playback.brightnessTouchStartY;

            if ((dx * dx + dy * dy) >=
                TOUCH_DRAG_THRESHOLD * TOUCH_DRAG_THRESHOLD) {

                playback.brightnessTouchPending = false;
                playback.isDraggingBrightness = true;
            }
        }

        if (playback.isDraggingVolume) {
            const float currentAngle = getControlAngle(
                mouseX, mouseY, 100, outputH / 2);

            if (playback.volumeAngleInitialized) {
                const float deltaAngle = getAngleDelta(
                    currentAngle, playback.volumeLastAngle);

                const int maxVol = playbackAudioMaxVolume();
                float volumeTurnScale = 1.0f;
                if (maxVol > 160) volumeTurnScale = 1.6f;
                else if (maxVol > 140) volumeTurnScale = 1.4f;
                else if (maxVol > 100) volumeTurnScale = 1.2f;
                playback.setVolume(playback.volumeLevel + (deltaAngle / TWO_PI) * volumeTurnScale, now);
            }

            playback.volumeLastAngle = currentAngle;
            playback.volumeAngleInitialized = true;
            playback.volumeBarTimer = now;
        }
        else if (playback.isDraggingBrightness) {
            const float currentAngle = getControlAngle(
                mouseX, mouseY, outputW - 100, outputH / 2);

            if (playback.brightnessAngleInitialized) {
                const float deltaAngle = getAngleDelta(
                    currentAngle, playback.brightnessLastAngle);

                playback.brightnessLevel = std::clamp(
                    playback.brightnessLevel + deltaAngle / TWO_PI,
                    0.0f, 1.0f);
            }

            playback.brightnessLastAngle = currentAngle;
            playback.brightnessAngleInitialized = true;
            playback.brightnessBarTimer = now;
        }
    }

    else if (event.type == SDL_FINGERUP) {

        const Uint32 now = SDL_GetTicks();

        if (playback.isDraggingVolume && playback.volumeBarTimer > 0)
            playback.volumeBarTimer = now;
        if (playback.isDraggingBrightness && playback.brightnessBarTimer > 0)
            playback.brightnessBarTimer = now;

        playback.isDraggingVolume = false;
        playback.isDraggingBrightness = false;
        playback.volumeTouchPending = false;
        playback.brightnessTouchPending = false;
        playback.volumeAngleInitialized = false;
        playback.brightnessAngleInitialized = false;
    }
}