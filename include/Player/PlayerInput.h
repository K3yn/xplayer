#pragma once

#include "MediaPlayer.h"
#include "PadControls.h"

struct DebugInfo;

// Procesa eventos SDL, controles táctiles, selector de pistas y mando.
// La lógica se mantiene fuera del bucle principal de reproducción.
void resetPlayerInput(PlaybackState& playback);
void resolvePlaybackResumePrompt(PlayerResources& p,
                                 PlaybackState& playback,
                                 bool resume);

void processPlayerInput(
    PlayerResources& p,
    PlaybackState& playback,
    DebugInfo& debug,
    PadState& pad,
    bool& backToMenu,
    bool& backToBrowser
);
