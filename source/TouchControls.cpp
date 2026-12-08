#include "TouchControls.h"

#include <algorithm>
#include <cmath>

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

// Devuelve el giro más corto entre dos ángulos, en el rango [-PI, PI].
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

// Zona tactil del candado: toda la esquina superior derecha.
static bool isLockControlHit(int x, int y, int outputW) {
    constexpr int zoneW = 90;
    constexpr int zoneH = 90;

    return x >= outputW - zoneW && x <= outputW &&
           y >= 0 && y <= zoneH;
}

// El driver tactil de Switch puede reenviar mas de un FINGERDOWN por una
// sola pulsacion fisica. Un DOWN con el dedo aun apoyado NUNCA cuenta como
// toque nuevo: solo se rearma cuando llega el UP. El margen de 1 segundo es
// unicamente una red de seguridad por si se perdiera el UP.
static bool lockPressActive = false;
static Uint32 lockPressTime = 0;
static constexpr Uint32 LOCK_PRESS_TIMEOUT_MS = 1000;

// Primer toque: muestra el control y se queda visible este tiempo esperando
// el segundo toque. Si no se toca nada, se oculta solo.
static constexpr Uint32 LOCK_ICON_IDLE_MS = 2500;

// Al cambiar el estado se mantiene visible un momento para que el usuario
// vea el cambio antes de que desaparezca.
static constexpr Uint32 LOCK_ICON_FEEDBACK_MS = 2000;

// Primer toque: muestra el control. Segundo toque con el control visible:
// cambia el estado y deja el control visible un instante antes de ocultarlo.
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

    // Fin de la pulsacion: se vuelve a armar para el siguiente toque.
    if (isFingerUp || isMouseUp) {
        lockPressActive = false;
        return false;
    }

    // Momento real del evento: si SDL entrego varios eventos de golpe,
    // sus marcas de tiempo permiten distinguirlos igualmente.
    const Uint32 eventTime = isFingerDown ? event.tfinger.timestamp
                                          : event.button.timestamp;
    const Uint32 pressTime = eventTime != 0 ? eventTime : now;

    int x = 0;
    int y = 0;
    int outputW = 0;
    int outputH = 0;

    if (SDL_GetRendererOutputSize(renderer, &outputW, &outputH) != 0)
        return false;

    getTouchCoords(renderer, event, x, y);

    const bool lockButtonHit = isLockControlHit(x, y, outputW);

    if (!lockButtonHit)
        return false;

    // DOWN mientras el dedo sigue apoyado (o repetido por el driver): no
    // es un toque nuevo. Se consume para que el resto de la interfaz no lo
    // interprete y no se alterna el candado por accidente.
    if (lockPressActive && pressTime - lockPressTime < LOCK_PRESS_TIMEOUT_MS) {
        return true;
    }

    lockPressActive = true;
    lockPressTime = pressTime;

    resetCircularTouchState(playback);
    playback.volumeBarTimer = 0;
    playback.brightnessBarTimer = 0;

    // Primer toque: MOSTRAR el control y dejarlo visible un tiempo a la
    // espera del segundo toque. No cambia el estado de bloqueo.
    if (!playback.lockIconVisible) {
        playback.lockIconVisible = true;
        playback.lockIconLastInteractionTime = now;
        playback.lockIconHideDelay = LOCK_ICON_IDLE_MS;
        return true;
    }

    // Segundo toque con el control visible: alternar el bloqueo. El control
    // se queda visible un instante (feedback) y luego se oculta solo.
    playback.screenLocked = !playback.screenLocked;
    playback.lockIconVisible = true;
    playback.lockIconLastInteractionTime = now;
    playback.lockIconHideDelay = LOCK_ICON_FEEDBACK_MS;

    if (playback.screenLocked) {
        // Bloqueado: ocultar de inmediato la barra y los controles.
        playback.barVisible = false;
        playback.barLastInteractionTime = 0;
    } else {
        // Desbloqueado: dejar la barra lista para usar los controles.
        playback.barVisible = true;
        playback.barLastInteractionTime = now;
    }

    playback.trackNotificationText = playback.screenLocked
        ? "Pantalla Bloqueada (Tactil)"
        : "Pantalla Desbloqueada";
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

        for (int row = 0; row < visibleRows; ++row) {
            const int rowY = panelY + 85 + row * rowHeight;
            const int rowH = rowHeight - 8;

            if (mouseX >= panelX + 20 &&
                mouseX <= panelX + panelW - 20 &&
                mouseY >= rowY &&
                mouseY <= rowY + rowH) {

                const int clickedIndex = firstVisible + row;

                if (clickedIndex >= 0 && clickedIndex < totalTracks)
                    outSelectedTrackIndex = clickedIndex;

                break;
            }
        }
    } else {
        outSelectedTrackIndex = -2;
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

    if (event.type == SDL_FINGERDOWN) {
        int mouseX = 0;
        int mouseY = 0;

        getTouchCoords(p.renderer, event, mouseX, mouseY);

        const Uint32 now = SDL_GetTicks();

        // El candado se gestiona antes que cualquier otra cosa en
        // processInput(), para que no lo bloquee el resto de la interfaz.

        // Con la pantalla bloqueada no se permite ninguna otra interacción.
        if (playback.screenLocked)
            return;

        // ---------------------------------------------------------
        // 2. BARRA INFERIOR: controles y progreso.
        // ---------------------------------------------------------

        const bool bottomArea = mouseY >= outputH * 0.75f;

        if (bottomArea) {
            if (!playback.barVisible) {
                playback.barVisible = true;
                playback.barLastInteractionTime = now;
                return;
            }

            playback.barLastInteractionTime = now;
        }

        // ---------------------------------------------------------
        // 3. PESTAÑAS DEL OVERLAY DE DEBUG.
        // ---------------------------------------------------------

        if (debug.displayMode == 2) {
            // Visor RAW abierto: cualquier toque lo cierra.
            if (isDebugRawModalOpen()) {
                toggleDebugRawModal(0);
                return;
            }

            // Pestañas reales del panel (coordenadas de drawDebug).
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

            // Botones de los visores RAW de la pestaña de subtítulos.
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

            // El panel es modal: consume el toque aunque no acierte.
            return;
        }

        const bool isMiddleVertical =
            mouseY >= outputH * 0.35f &&
            mouseY <= outputH * 0.65f;

        // ---------------------------------------------------------
        // 4. GESTO CIRCULAR DE VOLUMEN.
        // ---------------------------------------------------------

        if (mouseX < outputW * 0.25f && isMiddleVertical) {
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
            playback.brightnessBarTimer = 0;

            return;
        }

        // ---------------------------------------------------------
        // 5. GESTO CIRCULAR DE BRILLO.
        // ---------------------------------------------------------

        if (mouseX > outputW * 0.75f && isMiddleVertical) {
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
            playback.volumeBarTimer = 0;

            return;
        }

        playback.volumeTouchPending = false;
        playback.brightnessTouchPending = false;
        playback.isDraggingVolume = false;
        playback.isDraggingBrightness = false;
        playback.volumeAngleInitialized = false;
        playback.brightnessAngleInitialized = false;
        playback.volumeBarTimer = 0;
        playback.brightnessBarTimer = 0;

        // ---------------------------------------------------------
        // 6. BARRA DE PROGRESO.
        // ---------------------------------------------------------

        const int barWidth = static_cast<int>(outputW * 0.65f);
        const int barHeight = 12;
        const int barX = (outputW - barWidth) / 2;
        const int barY = outputH - 95;

        if (mouseX >= barX && mouseX <= barX + barWidth &&
            mouseX <= barX + barWidth &&
            mouseY >= barY - 20 &&
            mouseY <= barY + barHeight + 20) {

            if (p.durationSeconds > 0.0) {
                const double progress =
                    static_cast<double>(mouseX - barX) / barWidth;

                seekVideo(p, playback, progress * p.durationSeconds);
            }

            return;
        }

        // ---------------------------------------------------------
        // 7. BOTONES DE REPRODUCCIÓN.
        // ---------------------------------------------------------

        const int centerX = outputW / 2;
        const int btnY = barY + 49;
        const int btnSize = 42;

        const bool hasMultiAudio = p.audioTracks.size() > 1;
        const bool hasSubtitles = !p.subtitleTracks.empty();

        const int btnPlayX = centerX - 21;
        const int btnRewindX = btnPlayX - 60;
        const int btnStartX = btnPlayX - 120;
        const int btnSpeedX = btnPlayX - 180;
        const int btnAudioX = hasMultiAudio ? btnPlayX - 240 : -999;
        const int btnForwardX = btnPlayX + 60;
        const int btnEndX = btnPlayX + 120;
        const int btnShotX = btnPlayX + 180;
        const int btnSubX = hasSubtitles ? btnPlayX + 240 : -999;

        const double elapsedSec = currentPlaybackSeconds(playback);
        const double totalSec = p.durationSeconds;

        if (hasMultiAudio &&
            mouseX >= btnAudioX && mouseX <= btnAudioX + btnSize &&
            mouseY >= btnY && mouseY <= btnY + btnSize) {

            openAudioTrackSelector(p);

        } else if (mouseX >= btnSpeedX &&
                   mouseX <= btnSpeedX + btnSize &&
                   mouseY >= btnY && mouseY <= btnY + btnSize) {

            cyclePlaybackSpeed(playback);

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
        }
    }

    // -------------------------------------------------------------
    // MOVIMIENTO DEL DEDO.
    // -------------------------------------------------------------

    else if (event.type == SDL_FINGERMOTION) {

        if (playback.screenLocked)
            return;

        int mouseX = 0;
        int mouseY = 0;

        getTouchCoords(p.renderer, event, mouseX, mouseY);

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

                playback.volumeLevel = std::clamp(
                    playback.volumeLevel + deltaAngle / TWO_PI,
                    0.0f, 1.0f);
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

    // -------------------------------------------------------------
    // FIN DEL TOQUE.
    // -------------------------------------------------------------

    else if (event.type == SDL_FINGERUP) {

        playback.isDraggingVolume = false;
        playback.isDraggingBrightness = false;
        playback.volumeTouchPending = false;
        playback.brightnessTouchPending = false;
        playback.volumeAngleInitialized = false;
        playback.brightnessAngleInitialized = false;

        const Uint32 now = SDL_GetTicks();

        if (playback.volumeBarTimer > 0)
            playback.volumeBarTimer = now;
        else if (playback.brightnessBarTimer > 0)
            playback.brightnessBarTimer = now;
    }
}