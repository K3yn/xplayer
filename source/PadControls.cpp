#include "PadControls.h"
#include "MediaPlayer.h"
#include "DebugSupport.h"
#include "DrawControls.h"
#include "Config/PlaybackConfig.h"
#include "Player/PlayerInput.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>
#include <switch.h>
#include <SDL2/SDL.h>
#include <stdint.h>

extern void setPlaybackSpeedValue(PlayerResources& p, PlaybackState& playback, float newSpeed);
extern SpeedDropdownState& getSpeedDropdownState();
extern const std::vector<std::pair<int, const char*>>& getPlaybackAspectOptions();
extern int findPlaybackAspectOptionIndex(int aspectMode);

static Uint32 gSpeedDropdownHoldUntil = 0;
static bool gAspectDropdownOpen = false;
static int gAspectDropdownSelectedIndex = 0;
static Uint32 gAspectDropdownLastInteractionTime = 0;

Uint32 getSpeedDropdownHoldUntil() {
    return gSpeedDropdownHoldUntil;
}

void setSpeedDropdownHoldMs(Uint32 holdMs) {
    gSpeedDropdownHoldUntil = holdMs == 0 ? 0 : SDL_GetTicks() + holdMs;
}

bool isAspectDropdownOpen() {
    return gAspectDropdownOpen;
}

void setAspectDropdownOpen(bool open) {
    gAspectDropdownOpen = open;
    if (open)
        gAspectDropdownLastInteractionTime = SDL_GetTicks();
    else
        gAspectDropdownLastInteractionTime = 0;
}

int getAspectDropdownSelectedIndex() {
    return gAspectDropdownSelectedIndex;
}

void setAspectDropdownSelectedIndex(int idx) {
    gAspectDropdownSelectedIndex = idx;
}

void touchAspectDropdownInteraction(Uint32 now) {
    gAspectDropdownLastInteractionTime = now;
}

void updateAspectDropdownTimeout(Uint32 now, Uint32 autoHideDelayMs) {
    if (!gAspectDropdownOpen)
        return;

    if (autoHideDelayMs > 0 &&
        gAspectDropdownLastInteractionTime != 0 &&
        now - gAspectDropdownLastInteractionTime >= autoHideDelayMs) {
        gAspectDropdownOpen = false;
        gAspectDropdownLastInteractionTime = 0;
    }
}

void openAspectDropdown(PlaybackState& playback) {
    const Uint32 now = SDL_GetTicks();
    gAspectDropdownOpen = true;
    gAspectDropdownSelectedIndex = findPlaybackAspectOptionIndex(playbackAspectRatio());
    gAspectDropdownLastInteractionTime = now;
    playback.barVisible = true;
    playback.barLastInteractionTime = now;
    playback.padControlLastInteractionTime = now;
}

void applyAspectSelection(PlaybackState& playback, int optionIndex) {
    const auto& aspects = getPlaybackAspectOptions();
    if (aspects.empty())
        return;

    const int idx = std::clamp(optionIndex, 0, static_cast<int>(aspects.size()) - 1);
    const int mode = aspects[idx].first;
    const char* label = aspects[idx].second;

    playbackSetAspectRatio(mode);
    gAspectDropdownSelectedIndex = idx;
    gAspectDropdownOpen = false;
    gAspectDropdownLastInteractionTime = 0;

    const Uint32 now = SDL_GetTicks();
    playback.trackNotificationText = std::string("Aspect: ") + label;
    playback.trackNotificationTimer = now;
    playback.barVisible = true;
    playback.barLastInteractionTime = now;
    playback.padControlLastInteractionTime = now;
}

// ------------------------------------------------------------
// INDICES DE LA NAVEGACION CIRCULAR
// ------------------------------------------------------------

static bool hasMultiAudio(const PlayerResources& p) {
    return p.audioTracks.size() > 1;
}

static bool hasSubtitles(const PlayerResources& p) {
    return !p.subtitleTracks.empty();
}

static int getVolumeFocusIndex(const PlayerResources&) {
    return 0;
}

static int getAudioFocusIndex(const PlayerResources&) {
    return 1;
}

static int getSpeedFocusIndex(const PlayerResources& p) {
    return getAudioFocusIndex(p) + (hasMultiAudio(p) ? 1 : 0);
}

static int getStartFocusIndex(const PlayerResources& p) {
    return getSpeedFocusIndex(p) + 1;
}

static int getRewindFocusIndex(const PlayerResources& p) {
    return getStartFocusIndex(p) + 1;
}

static int getPlayFocusIndex(const PlayerResources& p) {
    return getRewindFocusIndex(p) + 1;
}

static int getForwardFocusIndex(const PlayerResources& p) {
    return getPlayFocusIndex(p) + 1;
}

static int getEndFocusIndex(const PlayerResources& p) {
    return getForwardFocusIndex(p) + 1;
}

static int getScreenshotFocusIndex(const PlayerResources& p) {
    return getEndFocusIndex(p) + 1;
}

static int getSubtitleFocusIndex(const PlayerResources& p) {
    return getScreenshotFocusIndex(p) + 1;
}

static int getMuteFocusIndex(const PlayerResources& p) {
    return getSubtitleFocusIndex(p) + (hasSubtitles(p) ? 1 : 0);
}

static int getAspectFocusIndex(const PlayerResources& p) {
    return getMuteFocusIndex(p) + 1;
}

static int getRotateFocusIndex(const PlayerResources& p) {
    return getAspectFocusIndex(p) + 1;
}

static int getBrightnessFocusIndex(const PlayerResources& p) {
    return getRotateFocusIndex(p) + 1;
}

static int getPlaybackControlCount(const PlayerResources& p) {
    return getBrightnessFocusIndex(p) + 1;
}

static int getInitialPlaybackFocus(const PlayerResources& p) {
    return getPlayFocusIndex(p);
}

static void activatePlaybackControlNavigation(
    const PlayerResources& p,
    PlaybackState& playback
) {
    playback.padControlNavigationActive = true;
    playback.padControlAdjustMode = false;
    playback.padControlFocusIndex = getInitialPlaybackFocus(p);
    playback.padControlPreviousDirection = 0;
    playback.padControlNextNavTick = 0;

    const Uint32 now = SDL_GetTicks();
    playback.padControlLastInteractionTime = now;
    playback.barVisible = true;
    playback.barLastInteractionTime = now;
}

static void deactivatePlaybackControlNavigation(
    PlaybackState& playback
) {
    playback.padControlNavigationActive = false;
    playback.padControlAdjustMode = false;
    playback.padControlPreviousDirection = 0;
    playback.padControlNextNavTick = 0;
    playback.padControlLastInteractionTime = 0;

    playback.barLastInteractionTime = SDL_GetTicks();
}

static void hideAllPlaybackControls(PlaybackState& playback) {
    SpeedDropdownState& dropdown = getSpeedDropdownState();
    dropdown.open = false;
    gSpeedDropdownHoldUntil = 0;
    gAspectDropdownOpen = false;
    gAspectDropdownLastInteractionTime = 0;

    playback.padControlNavigationActive = false;
    playback.padControlAdjustMode = false;
    playback.padControlPreviousDirection = 0;
    playback.padControlNextNavTick = 0;
    playback.padControlLastInteractionTime = 0;

    playback.barVisible = false;
    playback.barLastInteractionTime = 0;
    playback.switchStatusVisible = false;
    playback.switchStatusLastInteractionTime = 0;
    playback.volumeBarTimer = 0;
    playback.brightnessBarTimer = 0;
}

static void openSpeedDropdown(PlaybackState& playback) {
    SpeedDropdownState& dropdown = getSpeedDropdownState();
    const auto& speeds = getPlaybackSpeedOptions();
    dropdown.open = true;
    dropdown.selectedIndex = findPlaybackSpeedOptionIndex(playback.playbackSpeed);
    dropdown.lastInteractionTime = SDL_GetTicks();
    gSpeedDropdownHoldUntil = 0;
    gAspectDropdownOpen = false;
    gAspectDropdownLastInteractionTime = 0;
    playback.barVisible = true;
    playback.barLastInteractionTime = dropdown.lastInteractionTime;
    playback.padControlLastInteractionTime = dropdown.lastInteractionTime;
    (void)speeds;
}

static void executeFocusedPlaybackControl(
    PlayerResources& p,
    PlaybackState& playback
) {
    const int index = playback.padControlFocusIndex;

    if (hasMultiAudio(p) && index == getAudioFocusIndex(p)) {
        openAudioTrackSelector(p);
        return;
    }

    if (index == getSpeedFocusIndex(p)) {
        openSpeedDropdown(playback);
        return;
    }

    if (index == getStartFocusIndex(p)) {
        seekVideo(p, playback, 0.0);
        return;
    }

    if (index == getRewindFocusIndex(p)) {
        seekVideo(
            p,
            playback,
            currentPlaybackSeconds(playback) - 10.0
        );
        return;
    }

    if (index == getPlayFocusIndex(p)) {
        setPlaybackPaused(p, playback, !playback.paused);
        return;
    }

    if (index == getForwardFocusIndex(p)) {
        seekVideo(
            p,
            playback,
            currentPlaybackSeconds(playback) + 10.0
        );
        return;
    }

    if (index == getEndFocusIndex(p)) {
        seekVideo(p, playback, p.durationSeconds);
        return;
    }

    if (index == getScreenshotFocusIndex(p)) {
        playback.triggerScreenshot = true;
        return;
    }

    if (hasSubtitles(p) && index == getSubtitleFocusIndex(p)) {
        openSubtitleTrackSelector(p);
        return;
    }

    if (index == getMuteFocusIndex(p)) {
        playback.toggleMute(SDL_GetTicks());
        return;
    }

    if (index == getAspectFocusIndex(p)) {
        openAspectDropdown(playback);
        return;
    }

    if (index == getRotateFocusIndex(p)) {
        const int next = (playbackVideoRotation() + 1) % XPlayerVideoRotationCount;
        playbackSetVideoRotation(next);
        playback.trackNotificationText =
            std::string("Rotation: ") + playbackVideoRotationLabel(next);
        playback.trackNotificationTimer = SDL_GetTicks();
        return;
    }
}

static void rotatePadDirectionForUI(u64& buttons, HidAnalogStickState& stick,
                                     bool allowPhysicalRemap = true) {
    const int deg = playbackVideoRotationDegrees();
    if (deg == 0)
        return;
    const bool pUp = (buttons & HidNpadButton_Up) != 0;
    const bool pDown = (buttons & HidNpadButton_Down) != 0;
    const bool pLeft = (buttons & HidNpadButton_Left) != 0;
    const bool pRight = (buttons & HidNpadButton_Right) != 0;
    bool lUp = pUp, lDown = pDown, lLeft = pLeft, lRight = pRight;
    const s32 sx = stick.x;
    const s32 sy = stick.y;
    s32 lx = sx, ly = sy;
    switch (deg) {
        case 90:
            // Stick: invertido (solo 90°).
            lx = -sy; ly = sx;
            // Botones del mando izquierdo -> A/B/X/Y (solo 90°).
            buttons &= ~(HidNpadButton_Up | HidNpadButton_Down |
                         HidNpadButton_Left | HidNpadButton_Right);
            if (pUp)    buttons |= HidNpadButton_Y;
            if (pDown)  buttons |= HidNpadButton_A;
            if (pRight) buttons |= HidNpadButton_X;
            if (pLeft)  buttons |= HidNpadButton_B;
            stick.x = lx;
            stick.y = ly;
            return;
        case 180: {
            // Stick: mantiene lo que ya va bien en 180°.
            lx = -sx; ly = -sy;
            const bool pA = (buttons & HidNpadButton_A) != 0;
            const bool pB = (buttons & HidNpadButton_B) != 0;
            const bool pY = (buttons & HidNpadButton_Y) != 0;
            // Botones: asignados al mando izquierdo.
            buttons &= ~(HidNpadButton_Up | HidNpadButton_Down |
                         HidNpadButton_Left | HidNpadButton_Right);
            if (pLeft)  buttons |= HidNpadButton_A;
            if (pRight) buttons |= HidNpadButton_Y;
            if (pUp)    buttons |= HidNpadButton_B;
            if (pDown)  buttons |= HidNpadButton_X;
            if (allowPhysicalRemap) {
                // Botones físicos A/B/X/Y (mando derecho) según pedido.
                buttons &= ~(HidNpadButton_A | HidNpadButton_B |
                             HidNpadButton_X | HidNpadButton_Y);
                if (pA) buttons |= HidNpadButton_Left;   // seek izquierda
                if (pY) buttons |= HidNpadButton_Right;  // seek derecha
                if (pB) buttons |= HidNpadButton_B;      // mostrar controles
                // pX -> nada
                // Reaplicar ABXY producidos por cruceta izquierda.
                if (pLeft)  buttons |= HidNpadButton_A;
                if (pRight) buttons |= HidNpadButton_Y;
                if (pUp)    buttons |= HidNpadButton_B;
                if (pDown)  buttons |= HidNpadButton_X;
            }
            stick.x = lx;
            stick.y = ly;
            return;
        }
        case 270: {
            // Stick: invertido (como quedó ajustado).
            lx = sy; ly = -sx;
            // Cruceta: rotación normal.
            lUp = pLeft; lDown = pRight; lLeft = pDown; lRight = pUp;
            buttons &= ~(HidNpadButton_Up | HidNpadButton_Down |
                         HidNpadButton_Left | HidNpadButton_Right);
            if (lUp) buttons |= HidNpadButton_Up;
            if (lDown) buttons |= HidNpadButton_Down;
            if (lLeft) buttons |= HidNpadButton_Left;
            if (lRight) buttons |= HidNpadButton_Right;
            // Botones físicos A/B/X/Y (mando derecho): Y->X, X->A, B->Y, A->B.
            if (allowPhysicalRemap) {
                const bool pA = (buttons & HidNpadButton_A) != 0;
                const bool pB = (buttons & HidNpadButton_B) != 0;
                const bool pX = (buttons & HidNpadButton_X) != 0;
                const bool pY = (buttons & HidNpadButton_Y) != 0;
                buttons &= ~(HidNpadButton_A | HidNpadButton_B |
                             HidNpadButton_X | HidNpadButton_Y);
                if (pY) buttons |= HidNpadButton_X;
                if (pX) buttons |= HidNpadButton_A;
                if (pB) buttons |= HidNpadButton_Y;
                if (pA) buttons |= HidNpadButton_B;
            }
            stick.x = lx;
            stick.y = ly;
            return;
        }
        default:
            return;
    }
    buttons &= ~(HidNpadButton_Up | HidNpadButton_Down |
                 HidNpadButton_Left | HidNpadButton_Right);
    if (lUp) buttons |= HidNpadButton_Up;
    if (lDown) buttons |= HidNpadButton_Down;
    if (lLeft) buttons |= HidNpadButton_Left;
    if (lRight) buttons |= HidNpadButton_Right;
    stick.x = lx;
    stick.y = ly;
}

void processPadInput(
    PlayerResources& p,
    PlaybackState& playback,
    DebugInfo& debug,
    PadState& pad,
    bool& backToMenu,
    bool& backToBrowser
) {
    padUpdate(&pad);

    u64 buttons = padGetButtonsDown(&pad);
    u64 buttonsHeld = padGetButtons(&pad);
    const int rotDeg = playbackVideoRotationDegrees();
    // 0°: sin tocar. 90°: usar stick izquierdo (queda abajo al girar la consola).
    // 180°/270°: de momento stick derecho.
    const int stickIndex = (rotDeg == 0 || rotDeg == 90) ? 0 : 1;
    HidAnalogStickState debugStick = padGetStickPos(&pad, stickIndex);

    debug.padButtonsHeld = buttonsHeld;
    debug.stickLeftX = debugStick.x;
    debug.stickLeftY = debugStick.y;

    // 180°: B muestra controles (no salir) en reproducción normal.
    if (!playback.resumePromptActive &&
        playbackVideoRotationDegrees() == 180 && (buttons & HidNpadButton_B)) {
        buttons &= ~HidNpadButton_B;
        playback.barVisible = true;
        playback.barLastInteractionTime = SDL_GetTicks();
        playback.padControlLastInteractionTime = playback.barLastInteractionTime;
    }

    const bool allowPhysicalRemap = !playback.resumePromptActive;
    rotatePadDirectionForUI(buttons, debugStick, allowPhysicalRemap);
    {
        HidAnalogStickState dummyStick = {};
        rotatePadDirectionForUI(buttonsHeld, dummyStick, allowPhysicalRemap);
    }

    if (playback.resumePromptActive) {
        if (buttons & (HidNpadButton_Left | HidNpadButton_Up))
            playback.resumePromptChoiceResume = true;
        else if (buttons & (HidNpadButton_Right | HidNpadButton_Down))
            playback.resumePromptChoiceResume = false;

        if (buttons & HidNpadButton_Plus) {
            backToMenu = true;
            playback.running = false;
        } else if (buttons & HidNpadButton_B) {
            backToBrowser = true;
            playback.running = false;
        } else if (buttons & HidNpadButton_A) {
            resolvePlaybackResumePrompt(
                p, playback, playback.resumePromptChoiceResume);
        }
        return;
    }

    // --------------------------------------------------------
    // DESPLEGABLE DE RELACION DE ASPECTO
    // --------------------------------------------------------

    if (gAspectDropdownOpen) {
        const auto& aspects = getPlaybackAspectOptions();
        const int totalAspects = static_cast<int>(aspects.size());
        const Uint32 now = SDL_GetTicks();

        if (playback.screenLocked) {
            gAspectDropdownOpen = false;
            gAspectDropdownLastInteractionTime = 0;
            return;
        }

        if (buttons & HidNpadButton_Minus) {
            hideAllPlaybackControls(playback);
            return;
        }

        if (buttons & HidNpadButton_B) {
            gAspectDropdownOpen = false;
            gAspectDropdownLastInteractionTime = 0;
            playback.barVisible = true;
            playback.barLastInteractionTime = now;
            playback.padControlLastInteractionTime = now;
            return;
        }

        if (totalAspects > 0) {
            if ((buttons & HidNpadButton_Up) || debugStick.y > 16000) {
                gAspectDropdownSelectedIndex =
                    (gAspectDropdownSelectedIndex - 1 + totalAspects) % totalAspects;
                gAspectDropdownLastInteractionTime = now;
                playback.barVisible = true;
                playback.barLastInteractionTime = now;
                playback.padControlLastInteractionTime = now;
            } else if ((buttons & HidNpadButton_Down) || debugStick.y < -16000) {
                gAspectDropdownSelectedIndex =
                    (gAspectDropdownSelectedIndex + 1) % totalAspects;
                gAspectDropdownLastInteractionTime = now;
                playback.barVisible = true;
                playback.barLastInteractionTime = now;
                playback.padControlLastInteractionTime = now;
            }

            if (buttons & HidNpadButton_A) {
                applyAspectSelection(playback, gAspectDropdownSelectedIndex);
            }
        }

        return;
    }

    // --------------------------------------------------------
    // DESPLEGABLE DE VELOCIDAD DE REPRODUCCION
    // --------------------------------------------------------

    SpeedDropdownState& speedDropdown = getSpeedDropdownState();
    if (speedDropdown.open) {
        const auto& speeds = getPlaybackSpeedOptions();
        const int totalSpeeds = static_cast<int>(speeds.size());
        const Uint32 now = SDL_GetTicks();

        if (playback.screenLocked) {
            speedDropdown.open = false;
            gSpeedDropdownHoldUntil = 0;
            return;
        }

        if (buttons & HidNpadButton_Minus) {
            hideAllPlaybackControls(playback);
            return;
        }

        if (buttons & HidNpadButton_B) {
            speedDropdown.open = false;
            gSpeedDropdownHoldUntil = 0;
            playback.barVisible = true;
            playback.barLastInteractionTime = now;
            playback.padControlLastInteractionTime = now;
            return;
        }

        if (buttons & HidNpadButton_Up) {
            speedDropdown.selectedIndex =
                (speedDropdown.selectedIndex - 1 + totalSpeeds) % totalSpeeds;
            speedDropdown.lastInteractionTime = now;
            playback.barVisible = true;
            playback.barLastInteractionTime = now;
            playback.padControlLastInteractionTime = now;
        } else if (buttons & HidNpadButton_Down) {
            speedDropdown.selectedIndex =
                (speedDropdown.selectedIndex + 1) % totalSpeeds;
            speedDropdown.lastInteractionTime = now;
            playback.barVisible = true;
            playback.barLastInteractionTime = now;
            playback.padControlLastInteractionTime = now;
        } else if (debugStick.y > 16000) {
            speedDropdown.selectedIndex =
                (speedDropdown.selectedIndex - 1 + totalSpeeds) % totalSpeeds;
            speedDropdown.lastInteractionTime = now;
            playback.barVisible = true;
            playback.barLastInteractionTime = now;
            playback.padControlLastInteractionTime = now;
        } else if (debugStick.y < -16000) {
            speedDropdown.selectedIndex =
                (speedDropdown.selectedIndex + 1) % totalSpeeds;
            speedDropdown.lastInteractionTime = now;
            playback.barVisible = true;
            playback.barLastInteractionTime = now;
            playback.padControlLastInteractionTime = now;
        }

        if ((buttons & HidNpadButton_A) && totalSpeeds > 0) {
            const int idx = std::clamp(speedDropdown.selectedIndex, 0, totalSpeeds - 1);
            setPlaybackSpeedValue(p, playback, speeds[idx]);
            gSpeedDropdownHoldUntil = now + 800;
            speedDropdown.lastInteractionTime = now;
            playback.barVisible = true;
            playback.barLastInteractionTime = now;
            playback.padControlLastInteractionTime = now;
        } else if (gSpeedDropdownHoldUntil != 0 &&
                   static_cast<int32_t>(now - gSpeedDropdownHoldUntil) >= 0) {
            speedDropdown.open = false;
            gSpeedDropdownHoldUntil = 0;
            playback.barVisible = true;
            playback.barLastInteractionTime = now;
            playback.padControlLastInteractionTime = now;
        }

        return;
    }

    // --------------------------------------------------------
    // SELECTOR FLOTANTE DE PISTAS
    // --------------------------------------------------------

    TrackSelectorType selType = getTrackSelectorType();

    if (selType != TrackSelectorType::None) {
        const int totalTracks = getTrackSelectorCount(p);
        const Uint32 now = SDL_GetTicks();

        int direction = 0;

        if (buttons & HidNpadButton_Up)
            direction = -1;
        else if (buttons & HidNpadButton_Down)
            direction = 1;

        if (direction == 0) {
            if (debugStick.y > 16000)
                direction = -1;
            else if (debugStick.y < -16000)
                direction = 1;
        }

        if (direction != 0 ||
            (buttons & (HidNpadButton_A | HidNpadButton_B))) {
            playback.padControlLastInteractionTime = now;
        }

        const int prevDir = getTrackSelectorPreviousDirection();
        const Uint32 nextTick = getTrackSelectorNextNavTick();
        int selIndex = getTrackSelectorIndex();

        if (direction == 0) {
            setTrackSelectorPreviousDirection(0);
            setTrackSelectorNextNavTick(0);
        }
        else if (direction != prevDir ||
                 static_cast<int32_t>(now - nextTick) >= 0) {

            if (totalTracks > 0) {
                selIndex = std::clamp(
                    selIndex + direction,
                    0,
                    totalTracks - 1
                );

                setTrackSelectorIndex(selIndex);
            }

            setTrackSelectorPreviousDirection(direction);
            setTrackSelectorNextNavTick(now + 180);
        }

        if ((buttons & HidNpadButton_A) && totalTracks > 0)
            confirmTrackSelection(p, playback, debug, pad, 300);

        if (buttons & HidNpadButton_B) {
            setTrackSelectorType(TrackSelectorType::None);
            setTrackSelectorPreviousDirection(0);
            setTrackSelectorNextNavTick(0);
        }

        return;
    }

    // --------------------------------------------------------
    // SALIDAS DEL REPRODUCTOR
    // --------------------------------------------------------

    if (buttons & HidNpadButton_B) {
        backToBrowser = true;
        playback.running = false;
        return;
    }

    if (buttons & HidNpadButton_Plus) {
        backToMenu = true;
        playback.running = false;
        return;
    }

    // --------------------------------------------------------
    // INTERRUPTORES DE LOS PANELES DE DEPURACION
    // Y abre/cierra el panel 1, X abre/cierra el panel 2.
    // displayMode es unico, asi que nunca estan los dos a la vez.
    // --------------------------------------------------------

    if (buttons & (HidNpadButton_Y | HidNpadButton_X)) {
        if (isDebugRawModalOpen())
            toggleDebugRawModal(0);

        if (buttons & HidNpadButton_Y) {
            debug.displayMode = (debug.displayMode == 1) ? 0 : 1;
        } else {
            debug.displayMode = (debug.displayMode == 2) ? 0 : 2;

            if (debug.displayMode == 2) {
                debug.cursorX = 700;
                debug.cursorY = 170;
            }
        }

        debug.visible = (debug.displayMode == 2);
    }

    // --------------------------------------------------------
    // DEPURACION COMPLETA
    // --------------------------------------------------------

    if (debug.displayMode == 2) {
        static Uint32 previousDebugInputTick = 0;
        static int previousTrackDirection = 0;
        static Uint32 nextTrackScrollTick = 0;

        if (isDebugRawModalOpen()) {
            if (buttons & (HidNpadButton_B | HidNpadButton_A))
                toggleDebugRawModal(0);

            previousDebugInputTick = 0;
            previousTrackDirection = 0;
            nextTrackScrollTick = 0;
            return;
        }

        const Uint32 now = SDL_GetTicks();

        Uint32 elapsed = previousDebugInputTick
            ? now - previousDebugInputTick
            : 16;

        if (elapsed > 50)
            elapsed = 50;

        previousDebugInputTick = now;

        const int stickThreshold = 9000;

        if (debugStick.x > stickThreshold ||
            debugStick.x < -stickThreshold) {

            debug.cursorX += static_cast<int>(
                (debugStick.x / 32767.0f) * elapsed * 0.75f
            );
        }

        if (debug.activeTab != 2) {
            if (debugStick.y > stickThreshold ||
                debugStick.y < -stickThreshold) {

                debug.cursorY -= static_cast<int>(
                    (debugStick.y / 32767.0f) * elapsed * 0.75f
                );
            }
        }

        debug.cursorX = std::clamp(debug.cursorX, 45, 1235);
        debug.cursorY = std::clamp(debug.cursorY, 85, 675);

        if (buttons & HidNpadButton_Left) {
            debug.activeTab = std::max(0, debug.activeTab - 1);

            if (debug.activeTab == 2) {
                debug.cursorX = 700;
                debug.cursorY = 170;
            }
            else {
                debug.cursorX = 242;
                debug.cursorY = 170;
            }

            previousTrackDirection = 0;
            nextTrackScrollTick = 0;
        }

        if (buttons & HidNpadButton_Right) {
            debug.activeTab = std::min(3, debug.activeTab + 1);

            if (debug.activeTab == 2) {
                debug.cursorX = 700;
                debug.cursorY = 170;
            }
            else {
                debug.cursorX = 1002;
                debug.cursorY = 170;
            }

            previousTrackDirection = 0;
            nextTrackScrollTick = 0;
        }

        const int audioCount =
            static_cast<int>(p.audioTracks.size());

        const int subtitleCount =
            static_cast<int>(p.subtitleTracks.size());

        const int totalTrackRows =
            audioCount + subtitleCount + 3;

        if (totalTrackRows > 0) {
            debug.selectedTrackIndex = std::clamp(
                debug.selectedTrackIndex,
                0,
                totalTrackRows - 1
            );
        }
        else {
            debug.selectedTrackIndex = 0;
        }

        int trackDirection = 0;

        if (debug.activeTab == 2) {
            if ((buttonsHeld & HidNpadButton_Up) ||
                debugStick.y > 16000) {

                trackDirection = -1;
            }
            else if ((buttonsHeld & HidNpadButton_Down) ||
                     debugStick.y < -16000) {

                trackDirection = 1;
            }
        }

        if (trackDirection == 0) {
            previousTrackDirection = 0;
            nextTrackScrollTick = 0;
        }
        else if (trackDirection != previousTrackDirection) {
            if (totalTrackRows > 0) {
                debug.selectedTrackIndex = std::clamp(
                    debug.selectedTrackIndex + trackDirection,
                    0,
                    totalTrackRows - 1
                );

                revealDebugTrack(
                    debug.selectedTrackIndex,
                    totalTrackRows
                );
            }

            previousTrackDirection = trackDirection;
            nextTrackScrollTick = now + 280;
        }
        else if (static_cast<int32_t>(
                     now - nextTrackScrollTick
                 ) >= 0) {

            if (totalTrackRows > 0) {
                debug.selectedTrackIndex = std::clamp(
                    debug.selectedTrackIndex + trackDirection,
                    0,
                    totalTrackRows - 1
                );

                revealDebugTrack(
                    debug.selectedTrackIndex,
                    totalTrackRows
                );
            }

            nextTrackScrollTick = now + 140;
        }

        if (buttons & HidNpadButton_A) {
            bool tabChanged = false;

            if (debug.cursorY >= 96 &&
                debug.cursorY <= 144) {

                int targetTab = -1;

                if (debug.cursorX >= 60 &&
                    debug.cursorX <= 332) {

                    targetTab = 0;
                }
                else if (debug.cursorX >= 342 &&
                         debug.cursorX <= 614) {

                    targetTab = 1;
                }
                else if (debug.cursorX >= 624 &&
                         debug.cursorX <= 896) {

                    targetTab = 2;
                }
                else if (debug.cursorX >= 906 &&
                         debug.cursorX <= 1178) {

                    targetTab = 3;
                }

                if (targetTab >= 0 &&
                    targetTab != debug.activeTab) {

                    debug.activeTab = targetTab;
                    tabChanged = true;

                    if (targetTab == 2) {
                        debug.cursorX = 700;
                        debug.cursorY = 170;
                    }
                    else {
                        debug.cursorX = 242;
                        debug.cursorY = 170;
                    }
                }
            }

            if (!tabChanged && debug.activeTab == 2) {
                const int selectedIndex =
                    debug.selectedTrackIndex;

                if (selectedIndex >= 0 &&
                    selectedIndex < audioCount) {

                    const int streamIndex =
                        p.audioTracks[selectedIndex].streamIndex;

                    switchAudioTrack(
                        p,
                        streamIndex,
                        playback,
                        debug
                    );
                }
                else if (selectedIndex >= audioCount &&
                         selectedIndex < audioCount + subtitleCount) {

                    const int subIndex =
                        selectedIndex - audioCount;

                    if (subIndex >= 0 &&
                        subIndex < subtitleCount) {

                        switchSubtitleTrack(
                            p,
                            p.subtitleTracks[subIndex].streamIndex,
                            debug
                        );
                    }
                }
                else if (selectedIndex ==
                         audioCount + subtitleCount) {

                    switchSubtitleTrack(p, -1, debug);
                }
                else if (selectedIndex ==
                         audioCount + subtitleCount + 1) {

                    toggleDebugRawModal(1);
                }
                else if (selectedIndex ==
                         audioCount + subtitleCount + 2) {

                    toggleDebugRawModal(2);
                }
            }
        }

        return;
    }

    // --------------------------------------------------------
    // CONTROLES NORMALES DE REPRODUCCION
    // --------------------------------------------------------

    const Uint32 hideDelay = playbackAutoHideDelayMs();

    if (playback.screenLocked) {
        const Uint32 now = SDL_GetTicks();

        if (playback.padControlNavigationActive &&
            hideDelay > 0 &&
            playback.padControlLastInteractionTime != 0 &&
            now - playback.padControlLastInteractionTime >= hideDelay) {

            playback.padControlNavigationActive = false;
            playback.padControlAdjustMode = false;
            playback.padControlPreviousDirection = 0;
            playback.padControlNextNavTick = 0;
            playback.padControlLastInteractionTime = 0;
            playback.barVisible = false;
            playback.barLastInteractionTime = now;
        }

        return;
    }

    if (buttons & HidNpadButton_Minus) {
        const bool anyHudOpen =
            playback.barVisible ||
            playback.switchStatusVisible ||
            playback.volumeBarTimer > 0 ||
            playback.brightnessBarTimer > 0 ||
            getSpeedDropdownState().open ||
            gAspectDropdownOpen;

        if (anyHudOpen) {
            hideAllPlaybackControls(playback);
        } else {
            const Uint32 now = SDL_GetTicks();
            playback.barVisible = true;
            playback.barLastInteractionTime = now;
            playback.switchStatusVisible = true;
            playback.switchStatusLastInteractionTime = now;
        }
        return;
    }

    // --------------------------------------------------------
    // MODO DE AJUSTE DE VOLUMEN / BRILLO
    // --------------------------------------------------------

    if (playback.padControlNavigationActive &&
        playback.padControlAdjustMode) {

        const Uint32 now = SDL_GetTicks();
        const bool adjustInput =
            (buttons & HidNpadButton_A) ||
            (buttonsHeld & (HidNpadButton_Up | HidNpadButton_Down |
                            HidNpadButton_Left | HidNpadButton_Right)) ||
            debugStick.y > 16000 || debugStick.y < -16000 ||
            debugStick.x > 16000 || debugStick.x < -16000;

        if (adjustInput)
            playback.padControlLastInteractionTime = now;

        if (hideDelay > 0 &&
            now - playback.padControlLastInteractionTime >= hideDelay) {
            playback.padControlNavigationActive = false;
            playback.padControlAdjustMode = false;
            playback.padControlPreviousDirection = 0;
            playback.padControlNextNavTick = 0;
            playback.padControlLastInteractionTime = 0;
            playback.barVisible = false;
            playback.barLastInteractionTime = now;
            return;
        }

        if (buttons & HidNpadButton_A) {
            playback.padControlAdjustMode = false;
            playback.padControlPreviousDirection = 0;
            playback.padControlNextNavTick = 0;
            playback.barVisible = true;
            playback.barLastInteractionTime = now;
            return;
        }

        const int volumeIndex = getVolumeFocusIndex(p);
        const int brightnessIndex = getBrightnessFocusIndex(p);
        const bool adjustingVolume =
            playback.padControlFocusIndex == volumeIndex;
        const bool adjustingBrightness =
            playback.padControlFocusIndex == brightnessIndex;

        if (!adjustingVolume && !adjustingBrightness) {
            playback.padControlAdjustMode = false;
            playback.padControlPreviousDirection = 0;
            playback.padControlNextNavTick = 0;
            return;
        }

        int adjustDirection = 0;

        if ((buttonsHeld & (HidNpadButton_Up | HidNpadButton_Right)) ||
            debugStick.y > 16000 || debugStick.x > 16000) {
            adjustDirection = 1;
        }
        else if ((buttonsHeld & (HidNpadButton_Down | HidNpadButton_Left)) ||
                 debugStick.y < -16000 || debugStick.x < -16000) {
            adjustDirection = -1;
        }

        if (adjustDirection == 0) {
            playback.padControlPreviousDirection = 0;
            playback.padControlNextNavTick = 0;
        }
        else if (adjustDirection != playback.padControlPreviousDirection ||
                 static_cast<int32_t>(
                     now - playback.padControlNextNavTick
                 ) >= 0) {

            const int maxVol = playbackAudioMaxVolume();
            float volumeStep = 0.06f;
            if (maxVol > 160) volumeStep = 0.12f;
            else if (maxVol > 140) volumeStep = 0.10f;
            else if (maxVol > 100) volumeStep = 0.08f;
            const float adjustStep = adjustingVolume ? volumeStep : 0.025f;

            if (adjustingVolume) {
                playback.setVolume(playback.volumeLevel + adjustDirection * adjustStep, now);
            }
            else {
                playback.brightnessLevel = std::clamp(
                    playback.brightnessLevel + adjustDirection * adjustStep,
                    0.0f,
                    1.0f
                );
                playback.brightnessBarTimer = now;
            }

            playback.padControlPreviousDirection = adjustDirection;
            playback.padControlNextNavTick = now + 90;
            playback.barVisible = true;
            playback.barLastInteractionTime = now;
        }

        return;
    }

    if (!playback.padControlNavigationActive &&
        ((buttons & HidNpadButton_Up) || debugStick.y > 16000)) {

        activatePlaybackControlNavigation(p, playback);
        return;
    }

    if (playback.padControlNavigationActive) {
        if (debugStick.y < -16000) {
            if (hideDelay == 0) {
                hideAllPlaybackControls(playback);
            } else {
                deactivatePlaybackControlNavigation(playback);
            }
            return;
        }

        const Uint32 now = SDL_GetTicks();
        const bool navigationInput =
            (buttons & HidNpadButton_A) ||
            (buttonsHeld & (HidNpadButton_Left | HidNpadButton_Right)) ||
            debugStick.x < -16000 || debugStick.x > 16000 ||
            debugStick.y > 16000;

        if (navigationInput)
            playback.padControlLastInteractionTime = now;

        if (hideDelay > 0 &&
            now - playback.padControlLastInteractionTime >= hideDelay) {
            playback.padControlNavigationActive = false;
            playback.padControlAdjustMode = false;
            playback.padControlPreviousDirection = 0;
            playback.padControlNextNavTick = 0;
            playback.padControlLastInteractionTime = 0;
            playback.barVisible = false;
            playback.barLastInteractionTime = now;
            return;
        }

        const int controlCount = getPlaybackControlCount(p);
        if (controlCount > 0) {
            playback.padControlFocusIndex = std::clamp(
                playback.padControlFocusIndex,
                0,
                controlCount - 1
            );
        }

        int direction = 0;

        if ((buttonsHeld & HidNpadButton_Left) ||
            debugStick.x < -16000) {
            direction = -1;
        }
        else if ((buttonsHeld & HidNpadButton_Right) ||
                 debugStick.x > 16000) {
            direction = 1;
        }

        if (direction == 0) {
            playback.padControlPreviousDirection = 0;
            playback.padControlNextNavTick = 0;
        }
        else if (direction != playback.padControlPreviousDirection ||
                 static_cast<int32_t>(
                     now - playback.padControlNextNavTick
                 ) >= 0) {

            playback.padControlFocusIndex =
                (playback.padControlFocusIndex + direction + controlCount)
                % controlCount;

            playback.padControlPreviousDirection = direction;
            playback.padControlNextNavTick = now + 220;
            playback.barVisible = true;
            playback.barLastInteractionTime = now;
        }

        if (buttons & HidNpadButton_A) {
            const int volumeIndex = getVolumeFocusIndex(p);
            const int brightnessIndex = getBrightnessFocusIndex(p);
            const Uint32 interactionTime = SDL_GetTicks();

            if (playback.padControlFocusIndex == volumeIndex) {
                playback.padControlAdjustMode = true;
                playback.padControlLastInteractionTime = interactionTime;
                playback.volumeBarTimer = interactionTime;
                playback.padControlPreviousDirection = 0;
                playback.padControlNextNavTick = 0;
            }
            else if (playback.padControlFocusIndex == brightnessIndex) {
                playback.padControlAdjustMode = true;
                playback.padControlLastInteractionTime = interactionTime;
                playback.brightnessBarTimer = interactionTime;
                playback.padControlPreviousDirection = 0;
                playback.padControlNextNavTick = 0;
            }
            else {
                executeFocusedPlaybackControl(p, playback);
            }

            if (speedDropdown.open ||
                gAspectDropdownOpen ||
                getTrackSelectorType() != TrackSelectorType::None)
                return;

            playback.barVisible = true;
            playback.barLastInteractionTime = SDL_GetTicks();
        }

        return;
    }

    if (buttons & HidNpadButton_A)
        setPlaybackPaused(p, playback, !playback.paused);

    if ((buttons & HidNpadButton_Left) ||
        (buttonsHeld & HidNpadButton_Left)) {

        seekVideo(
            p,
            playback,
            currentPlaybackSeconds(playback) - 10.0
        );
    }

    if ((buttons & HidNpadButton_Right) ||
        (buttonsHeld & HidNpadButton_Right)) {

        seekVideo(
            p,
            playback,
            currentPlaybackSeconds(playback) + 10.0
        );
    }
}