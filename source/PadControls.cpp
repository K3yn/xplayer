#include "PadControls.h"
#include "UIFonts.h"
#include "DebugOverlay.h"
#include <algorithm>

void processPadInput(PlayerResources& p, PlaybackState& playback, DebugInfo& debug, PadState& pad, bool& backToMenu) {
    padUpdate(&pad);

    u64 buttons = padGetButtonsDown(&pad);
    u64 buttonsHeld = padGetButtons(&pad);
    HidAnalogStickState debugStick = padGetStickPos(&pad, 0);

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

        int prevDir = getTrackSelectorPreviousDirection();
        Uint32 nextTick = getTrackSelectorNextNavTick();
        int selIndex = getTrackSelectorIndex();

        if (direction == 0) {
            setTrackSelectorPreviousDirection(0);
            setTrackSelectorNextNavTick(0);
        }
        else if (direction != prevDir || (int32_t)(now - nextTick) >= 0) {
            if (totalTracks > 0) {
                selIndex = std::clamp(selIndex + direction, 0, totalTracks - 1);
                setTrackSelectorIndex(selIndex);
            }
            setTrackSelectorPreviousDirection(direction);
            setTrackSelectorNextNavTick(now + 180);
        }

        // MODO MANDO: Confirmar con A -> Pausa de 0.3 segundos (300 ms) para visualizar la luz verde
        if ((buttons & HidNpadButton_A) && totalTracks > 0) {
            confirmTrackSelection(p, playback, debug, pad, 300);
        }

        // Cancelar con el botón B
        if (buttons & HidNpadButton_B) {
            setTrackSelectorType(TrackSelectorType::None);
            setTrackSelectorPreviousDirection(0);
            setTrackSelectorNextNavTick(0);
        }

        return;
    }

    debug.padButtonsHeld = buttonsHeld;
    debug.stickLeftX = debugStick.x;
    debug.stickLeftY = debugStick.y;

    if (!debug.visible) {
        double elapsedSec = currentPlaybackSeconds(playback);

        if (buttons & HidNpadButton_L) {
            seekVideo(p, playback, elapsedSec - 5.0);
            playback.barVisible = true;
            playback.barLastInteractionTime = SDL_GetTicks();
        }

        if (buttons & HidNpadButton_R) {
            seekVideo(p, playback, elapsedSec + 5.0);
            playback.barVisible = true;
            playback.barLastInteractionTime = SDL_GetTicks();
        }
    }

    static Uint32 previousDebugInputTick = 0;
    static int previousTrackDirection = 0;
    static Uint32 nextTrackScrollTick = 0;

    if (buttons & HidNpadButton_Y) {
        if (isDebugRawModalOpen()) {
            toggleDebugRawModal(0);
        } else {
            debug.visible = !debug.visible;

            if (debug.visible) {
                debug.cursorX = 240;
                debug.cursorY = 120;
            }
        }
    }

    if (debug.visible) {
        if (isDebugRawModalOpen()) {
            if (buttons & (HidNpadButton_B | HidNpadButton_A)) {
                toggleDebugRawModal(0);
            }
            return;
        }

        Uint32 now = SDL_GetTicks();
        Uint32 elapsed = previousDebugInputTick ? now - previousDebugInputTick : 16;
        if (elapsed > 50) elapsed = 50;
        previousDebugInputTick = now;

        const int stickThreshold = 9000;

        if (debugStick.x > stickThreshold || debugStick.x < -stickThreshold) {
            debug.cursorX += (int)((debugStick.x / 32767.0f) * elapsed * 0.75f);
        }
        if (debugStick.y > stickThreshold || debugStick.y < -stickThreshold) {
            debug.cursorY -= (int)((debugStick.y / 32767.0f) * elapsed * 0.75f);
        }

        debug.cursorX = std::clamp(debug.cursorX, 45, 1235);
        debug.cursorY = std::clamp(debug.cursorY, 85, 675);

        if (buttons & HidNpadButton_Left) {
            debug.cursorX = std::max(242, debug.cursorX - 380);
            debug.cursorY = 120;
        }
        if (buttons & HidNpadButton_Right) {
            debug.cursorX = std::min(1002, debug.cursorX + 380);
            debug.cursorY = 120;
        }

        const int audioCount = (int)p.audioTracks.size();
        const int subtitleCount = (int)p.subtitleTracks.size();
        const int totalTrackRows = audioCount + subtitleCount + 3;

        int trackDirection = 0;
        if (debug.activeTab == 1) {
            if (buttonsHeld & HidNpadButton_Up || debugStick.y > 16000) {
                trackDirection = -1;
            } else if (buttonsHeld & HidNpadButton_Down || debugStick.y < -16000) {
                trackDirection = 1;
            }
        }

        if (trackDirection == 0) {
            previousTrackDirection = 0;
            nextTrackScrollTick = 0;
        } else if (trackDirection != previousTrackDirection) {
            debug.selectedTrackIndex = std::clamp(debug.selectedTrackIndex + trackDirection, 0, totalTrackRows - 1);
            revealDebugTrack(debug.selectedTrackIndex, totalTrackRows);
            previousTrackDirection = trackDirection;
            nextTrackScrollTick = now + 280;
        } else if ((int32_t)(now - nextTrackScrollTick) >= 0) {
            debug.selectedTrackIndex = std::clamp(debug.selectedTrackIndex + trackDirection, 0, totalTrackRows - 1);
            revealDebugTrack(debug.selectedTrackIndex, totalTrackRows);
            nextTrackScrollTick = now + 140;
        }

        if (buttons & HidNpadButton_A) {
            bool tabHandled = false;

            if (debug.cursorY >= 90 && debug.cursorY <= 150) {
                int targetTab = -1;
                if (debug.cursorX >= 60 && debug.cursorX <= 425) targetTab = 0;
                else if (debug.cursorX >= 440 && debug.cursorX <= 805) targetTab = 1;
                else if (debug.cursorX >= 820 && debug.cursorX <= 1185) targetTab = 2;

                if (targetTab >= 0 && targetTab != debug.activeTab) {
                    debug.activeTab = targetTab;
                    tabHandled = true;
                }
            }

            if (!tabHandled && debug.activeTab == 1) {
                if (debug.selectedTrackIndex < audioCount) {
                    const int streamIndex = p.audioTracks[debug.selectedTrackIndex].streamIndex;
                    switchAudioTrack(p, streamIndex, playback, debug);
                }
                else if (debug.selectedTrackIndex < audioCount + subtitleCount) {
                    const int subIndex = debug.selectedTrackIndex - audioCount;
                    switchSubtitleTrack(p, p.subtitleTracks[subIndex].streamIndex, debug);
                }
                else if (debug.selectedTrackIndex == audioCount + subtitleCount) {
                    switchSubtitleTrack(p, -1, debug);
                }
                else if (debug.selectedTrackIndex == audioCount + subtitleCount + 1) {
                    toggleDebugRawModal(1);
                }
                else if (debug.selectedTrackIndex == audioCount + subtitleCount + 2) {
                    toggleDebugRawModal(2);
                }
            }
        }
    } else {
        previousDebugInputTick = 0;
        previousTrackDirection = 0;
        nextTrackScrollTick = 0;
    }

    if ((buttons & HidNpadButton_Plus) || (buttons & HidNpadButton_B)) {
        playback.running = false;
        backToMenu = true;
    }

    if (!debug.visible && (buttons & HidNpadButton_A)) {
        setPlaybackPaused(p, playback, !playback.paused);
    }
}