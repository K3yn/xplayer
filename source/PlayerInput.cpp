#include "PlayerInput.h"

#include "DebugOverlay.h"
#include "TouchControls.h"
#include "PadControls.h"
#include "TrackSelector.h"

#include <SDL2/SDL.h>

void processPlayerInput(
    PlayerResources& p,
    PlaybackState& playback,
    DebugInfo& debug,
    PadState& pad,
    bool& backToMenu,
    bool& backToBrowser
) {
    // El módulo TrackSelector gestiona los temporizadores
    // y el cierre automático por inactividad.
    updateTrackSelectorTimeout();

    SDL_Event event;

    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            playback.running = false;
            backToMenu = true;
            break;
        }

        if (handleLockControlTouch(p.renderer, event, playback)) {
            if (playback.screenLocked &&
                getTrackSelectorType() != TrackSelectorType::None) {
                closeTrackSelector();
            }

            continue;
        }

        if (getTrackSelectorType() != TrackSelectorType::None) {
            // Después de confirmar una pista, dejamos que se vea
            // la notificación durante el tiempo establecido.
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

