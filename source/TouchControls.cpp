#include "TouchControls.h"
#include <algorithm>
#include <cmath>

static const int TOUCH_DRAG_THRESHOLD = 8;

static void getTouchCoords(SDL_Renderer* renderer, const SDL_Event& event, int& outX, int& outY) {
    int outputW = 0, outputH = 0;
    SDL_GetRendererOutputSize(renderer, &outputW, &outputH);

    if (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP) {
        outX = event.button.x;
        outY = event.button.y;
    } else if (event.type == SDL_MOUSEMOTION) {
        outX = event.motion.x;
        outY = event.motion.y;
    } else if (event.type == SDL_FINGERDOWN || event.type == SDL_FINGERUP || event.type == SDL_FINGERMOTION) {
        outX = (int)(event.tfinger.x * outputW);
        outY = (int)(event.tfinger.y * outputH);
    }
}

bool processTrackSelectorTouch(SDL_Renderer* renderer, const SDL_Event& event,
                               int totalTracks, int currentSelectedIndex,
                               int& outSelectedTrackIndex) {
    outSelectedTrackIndex = -1;

    if (event.type != SDL_MOUSEBUTTONDOWN && event.type != SDL_FINGERDOWN) {
        return false;
    }

    int mouseX = 0, mouseY = 0;
    int outputW = 0, outputH = 0;
    SDL_GetRendererOutputSize(renderer, &outputW, &outputH);
    getTouchCoords(renderer, event, mouseX, mouseY);

    const int maxVisibleRows = 7;
    const int visibleRows = std::min(totalTracks, maxVisibleRows);
    const int rowHeight = 60;
    const int panelW = std::min(860, outputW - 60);
    const int panelH = 140 + visibleRows * rowHeight;
    const int panelX = (outputW - panelW) / 2;
    const int panelY = (outputH - panelH) / 2;

    if (mouseX >= panelX && mouseX <= panelX + panelW &&
        mouseY >= panelY && mouseY <= panelY + panelH) {

        int firstVisible = 0;
        if (currentSelectedIndex >= visibleRows)
            firstVisible = currentSelectedIndex - visibleRows + 1;
        if (firstVisible > totalTracks - visibleRows)
            firstVisible = totalTracks - visibleRows;
        if (firstVisible < 0)
            firstVisible = 0;

        for (int row = 0; row < visibleRows; row++) {
            int rowY = panelY + 85 + row * rowHeight;
            int rowH = rowHeight - 8;

            if (mouseX >= panelX + 20 && mouseX <= panelX + panelW - 20 &&
                mouseY >= rowY && mouseY <= rowY + rowH) {
                int clickedIndex = firstVisible + row;
                if (clickedIndex >= 0 && clickedIndex < totalTracks) {
                    outSelectedTrackIndex = clickedIndex;
                }
                break;
            }
        }
    } else {
        // Toque fuera del panel -> cerrar selector
        outSelectedTrackIndex = -2;
    }

    return true;
}

void processTouchEvent(PlayerResources& p, PlaybackState& playback, DebugInfo& debug,
                       const SDL_Event& event, bool& backToMenu) {
    (void)backToMenu;
    static Uint32 lastLockToggleTick = 0;

    int outputW = 0, outputH = 0;
    SDL_GetRendererOutputSize(p.renderer, &outputW, &outputH);

    if (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_FINGERDOWN) {
        int mouseX = 0, mouseY = 0;
        getTouchCoords(p.renderer, event, mouseX, mouseY);

        // Botón de candado (esquina superior derecha)
        if (mouseX >= outputW - 70 && mouseX <= outputW - 10 &&
            mouseY >= 10 && mouseY <= 65) {

            Uint32 now = SDL_GetTicks();

            if (!playback.lockIconVisible) {
                playback.lockIconVisible = true;
                playback.lockIconLastInteractionTime = now;
                playback.lockIconHideDelay = 3000;
                return;
            }

            if (now - lastLockToggleTick > 250) {
                lastLockToggleTick = now;

                playback.screenLocked = !playback.screenLocked;
                playback.lockIconVisible = true;
                playback.lockIconLastInteractionTime = now;
                playback.lockIconHideDelay = 3000;

                if (playback.screenLocked) {
                    playback.barVisible = false;
                    playback.barLastInteractionTime = 0;
                }

                playback.isDraggingVolume = false;
                playback.isDraggingBrightness = false;
                playback.volumeTouchPending = false;
                playback.brightnessTouchPending = false;
                playback.volumeAngleInitialized = false;
                playback.brightnessAngleInitialized = false;

                playback.volumeBarTimer = 0;
                playback.brightnessBarTimer = 0;

                playback.trackNotificationText = playback.screenLocked
                    ? "Pantalla Bloqueada (Táctil)"
                    : "Pantalla Desbloqueada";
                playback.trackNotificationTimer = now;
            }
            return;
        }

        if (playback.screenLocked) {
            return;
        }

        // Pestañas del overlay de debug
        if (debug.visible) {
            int panelX = 200;
            int panelY = 80;
            int panelW = outputW - 400;
            int tabY = panelY + 15;
            int tabHeight = 40;
            int tabWidth = (panelW - 40) / 3;

            if (mouseY >= tabY && mouseY <= tabY + tabHeight) {
                for (int i = 0; i < 3; i++) {
                    int tabX = panelX + 20 + i * tabWidth;
                    if (mouseX >= tabX && mouseX <= tabX + (tabWidth - 10)) {
                        debug.activeTab = i;
                        break;
                    }
                }
                return;
            }
        }

        bool isMiddleVertical = (mouseY >= outputH * 0.35 && mouseY <= outputH * 0.65);

        // Zona izquierda: Volumen circular
        if (mouseX < outputW * 0.25 && isMiddleVertical) {
            playback.isDraggingVolume = false;
            playback.isDraggingBrightness = false;
            playback.volumeTouchPending = true;
            playback.brightnessTouchPending = false;
            playback.volumeTouchStartX = mouseX;
            playback.volumeTouchStartY = mouseY;
            playback.volumeAngleInitialized = false;
            playback.volumeBarTimer = SDL_GetTicks();
            playback.brightnessBarTimer = 0;
        }
        // Zona derecha: Brillo circular
        else if (mouseX > outputW * 0.75 && isMiddleVertical) {
            playback.isDraggingBrightness = false;
            playback.isDraggingVolume = false;
            playback.brightnessTouchPending = true;
            playback.volumeTouchPending = false;
            playback.brightnessTouchStartX = mouseX;
            playback.brightnessTouchStartY = mouseY;
            playback.brightnessAngleInitialized = false;
            playback.brightnessBarTimer = SDL_GetTicks();
            playback.volumeBarTimer = 0;
        }
        // Zona central / barra inferior
        else {
            playback.volumeTouchPending = false;
            playback.brightnessTouchPending = false;
            playback.isDraggingVolume = false;
            playback.isDraggingBrightness = false;
            playback.volumeBarTimer = 0;
            playback.brightnessBarTimer = 0;

            if (!playback.barVisible) {
                playback.barVisible = true;
                playback.barLastInteractionTime = SDL_GetTicks();
            } else {
                playback.barLastInteractionTime = SDL_GetTicks();

                int barWidth = (int)(outputW * 0.65);
                int barHeight = 12;
                int barX = (outputW - barWidth) / 2;
                int barY = outputH - 95;

                // Barra de progreso
                if (mouseX >= barX && mouseX <= (barX + barWidth) &&
                    mouseY >= barY - 20 && mouseY <= (barY + barHeight + 20)) {
                    if (p.format && p.format->duration > 0) {
                        double progress = (double)(mouseX - barX) / barWidth;
                        double totalSec = (double)p.format->duration / AV_TIME_BASE;
                        seekVideo(p, playback, progress * totalSec);
                    }
                }
                // Botones de reproducción
                else {
                    int centerX = outputW / 2;
                    int btnY = barY + 49;
                    int btnSize = 42;

                    bool hasMultiAudio = (p.audioTracks.size() > 1);
                    bool hasSubtitles = (!p.subtitleTracks.empty());

                    int btnPlayX    = centerX - 21;
                    int btnRewindX  = btnPlayX - 60;
                    int btnStartX   = btnPlayX - 120;
                    int btnSpeedX   = btnPlayX - 180;
                    int btnAudioX   = hasMultiAudio ? (btnPlayX - 240) : -999;

                    int btnForwardX = btnPlayX + 60;
                    int btnEndX     = btnPlayX + 120;
                    int btnShotX    = btnPlayX + 180;
                    int btnSubX     = hasSubtitles ? (btnPlayX + 240) : -999;

                    double elapsedSec = currentPlaybackSeconds(playback);
                    double totalSec = (p.format && p.format->duration > 0)
                        ? (double)p.format->duration / AV_TIME_BASE
                        : 0.0;

                    if (hasMultiAudio && mouseX >= btnAudioX && mouseX <= btnAudioX + btnSize &&
                        mouseY >= btnY && mouseY <= btnY + btnSize) {
                        openAudioTrackSelector(p);
                    }
                    else if (mouseX >= btnSpeedX && mouseX <= btnSpeedX + btnSize &&
                             mouseY >= btnY && mouseY <= btnY + btnSize) {
                        cyclePlaybackSpeed(playback);
                    }
                    else if (mouseX >= btnStartX && mouseX <= btnStartX + btnSize &&
                             mouseY >= btnY && mouseY <= btnY + btnSize) {
                        seekVideo(p, playback, 0.0);
                    }
                    else if (mouseX >= btnRewindX && mouseX <= btnRewindX + btnSize &&
                             mouseY >= btnY && mouseY <= btnY + btnSize) {
                        seekVideo(p, playback, elapsedSec - 10.0);
                    }
                    else if (mouseX >= btnPlayX && mouseX <= btnPlayX + btnSize &&
                             mouseY >= btnY && mouseY <= btnY + btnSize) {
                        setPlaybackPaused(p, playback, !playback.paused);
                    }
                    else if (mouseX >= btnForwardX && mouseX <= btnForwardX + btnSize &&
                             mouseY >= btnY && mouseY <= btnY + btnSize) {
                        seekVideo(p, playback, elapsedSec + 10.0);
                    }
                    else if (mouseX >= btnEndX && mouseX <= btnEndX + btnSize &&
                             mouseY >= btnY && mouseY <= btnY + btnSize) {
                        if (totalSec > 0) seekVideo(p, playback, totalSec);
                    }
                    else if (mouseX >= btnShotX && mouseX <= btnShotX + btnSize &&
                             mouseY >= btnY && mouseY <= btnY + btnSize) {
                        playback.triggerScreenshot = true;
                    }
                    else if (hasSubtitles && mouseX >= btnSubX && mouseX <= btnSubX + btnSize &&
                             mouseY >= btnY && mouseY <= btnY + btnSize) {
                        openSubtitleTrackSelector(p);
                    }
                }
            }
        }
    }
    else if (event.type == SDL_MOUSEMOTION || event.type == SDL_FINGERMOTION) {
        if (playback.screenLocked) {
            return;
        }

        int mouseX = 0, mouseY = 0;
        getTouchCoords(p.renderer, event, mouseX, mouseY);

        if (playback.volumeTouchPending) {
            int dx = mouseX - playback.volumeTouchStartX;
            int dy = mouseY - playback.volumeTouchStartY;
            if ((dx * dx + dy * dy) >= (TOUCH_DRAG_THRESHOLD * TOUCH_DRAG_THRESHOLD)) {
                playback.volumeTouchPending = false;
                playback.isDraggingVolume = true;
                playback.volumeAngleInitialized = false;
            }
        }

        if (playback.brightnessTouchPending) {
            int dx = mouseX - playback.brightnessTouchStartX;
            int dy = mouseY - playback.brightnessTouchStartY;
            if ((dx * dx + dy * dy) >= (TOUCH_DRAG_THRESHOLD * TOUCH_DRAG_THRESHOLD)) {
                playback.brightnessTouchPending = false;
                playback.isDraggingBrightness = true;
                playback.brightnessAngleInitialized = false;
            }
        }

        const float TWO_PI = 6.28318530718f;
        const float MIN_CONTROL_RADIUS = 20.0f;

        if (playback.isDraggingVolume) {
            float dx = (float)mouseX - 100.0f;
            float dy = (float)mouseY - (outputH / 2.0f);
            float radius = std::sqrt(dx * dx + dy * dy);

            if (radius >= MIN_CONTROL_RADIUS) {
                float angle = std::atan2(dy, dx);
                if (!playback.volumeAngleInitialized) {
                    playback.volumeLastAngle = angle;
                    playback.volumeAngleInitialized = true;
                } else {
                    float delta = angle - playback.volumeLastAngle;
                    while (delta > 3.14159265359f) delta -= TWO_PI;
                    while (delta < -3.14159265359f) delta += TWO_PI;
                    playback.volumeLevel = std::clamp(playback.volumeLevel + delta / TWO_PI, 0.0f, 1.0f);
                    playback.volumeLastAngle = angle;
                }
            } else {
                playback.volumeAngleInitialized = false;
            }
            playback.volumeBarTimer = SDL_GetTicks();
        }
        else if (playback.isDraggingBrightness) {
            float dx = (float)mouseX - (outputW - 100.0f);
            float dy = (float)mouseY - (outputH / 2.0f);
            float radius = std::sqrt(dx * dx + dy * dy);

            if (radius >= MIN_CONTROL_RADIUS) {
                float angle = std::atan2(dy, dx);
                if (!playback.brightnessAngleInitialized) {
                    playback.brightnessLastAngle = angle;
                    playback.brightnessAngleInitialized = true;
                } else {
                    float delta = angle - playback.brightnessLastAngle;
                    while (delta > 3.14159265359f) delta -= TWO_PI;
                    while (delta < -3.14159265359f) delta += TWO_PI;
                    playback.brightnessLevel = std::clamp(playback.brightnessLevel + delta / TWO_PI, 0.0f, 1.0f);
                    playback.brightnessLastAngle = angle;
                }
            } else {
                playback.brightnessAngleInitialized = false;
            }
            playback.brightnessBarTimer = SDL_GetTicks();
        }
    }
    else if (event.type == SDL_MOUSEBUTTONUP || event.type == SDL_FINGERUP) {
        playback.isDraggingVolume = false;
        playback.isDraggingBrightness = false;
        playback.volumeTouchPending = false;
        playback.brightnessTouchPending = false;
        playback.volumeAngleInitialized = false;
        playback.brightnessAngleInitialized = false;

        uint32_t now = SDL_GetTicks();
        if (playback.volumeBarTimer > 0) {
            playback.volumeBarTimer = now;
        } else if (playback.brightnessBarTimer > 0) {
            playback.brightnessBarTimer = now;
        }
    }
}