
#include "PadControls.h"
#include "MediaPlayer.h"
#include "DebugOverlay.h"

#include <algorithm>
#include <switch.h>
#include <SDL2/SDL.h>
#include <stdint.h>

void processPadInput(
    PlayerResources& p,
    PlaybackState& playback,
    DebugInfo& debug,
    PadState& pad,
    bool& backToMenu,
    bool& backToBrowser
) {
    padUpdate(&pad);

    const u64 buttons = padGetButtonsDown(&pad);
    const u64 buttonsHeld = padGetButtons(&pad);
    const HidAnalogStickState debugStick = padGetStickPos(&pad, 0);

    debug.padButtonsHeld = buttonsHeld;
    debug.stickLeftX = debugStick.x;
    debug.stickLeftY = debugStick.y;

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
    // CICLO DE DEPURACION
    // --------------------------------------------------------

    if (buttons & HidNpadButton_Y) {
        if (isDebugRawModalOpen())
            toggleDebugRawModal(0);

        debug.displayMode = (debug.displayMode + 1) % 3;
        debug.visible = (debug.displayMode == 2);

        if (debug.displayMode == 2) {
            debug.cursorX = 700;
            debug.cursorY = 170;
        }
    }

    // --------------------------------------------------------
    // DEPURACION COMPLETA
    // --------------------------------------------------------

    if (debug.displayMode == 2) {
        static Uint32 previousDebugInputTick = 0;
        static int previousTrackDirection = 0;
        static Uint32 nextTrackScrollTick = 0;

        // El visor RAW tiene prioridad.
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

        // Movimiento horizontal del cursor.
        const int stickThreshold = 9000;

        if (debugStick.x > stickThreshold ||
            debugStick.x < -stickThreshold) {

            debug.cursorX += static_cast<int>(
                (debugStick.x / 32767.0f) * elapsed * 0.75f
            );
        }

        // Movimiento vertical del cursor solamente fuera
        // de la pestaña de selección de pistas.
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

        // Cambiar de pestaña con la cruceta.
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

        // ----------------------------------------------------
        // NAVEGACION DE PISTAS
        // ----------------------------------------------------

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

        // ----------------------------------------------------
        // CONFIRMAR CON A
        // ----------------------------------------------------

        if (buttons & HidNpadButton_A) {
            bool tabChanged = false;

            // Solo cambiar de pestaña si el cursor está encima
            // de una pestaña DIFERENTE a la activa.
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

                // Pista de audio.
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

                // Pista de subtítulos.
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

                // Subtítulos desactivados.
                else if (selectedIndex ==
                         audioCount + subtitleCount) {

                    switchSubtitleTrack(p, -1, debug);
                }

                // Visor RAW TEXT.
                else if (selectedIndex ==
                         audioCount + subtitleCount + 1) {

                    toggleDebugRawModal(1);
                }

                // Visor RAW ASS.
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

    if (playback.screenLocked)
        return;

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
