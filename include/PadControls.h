
#pragma once

#include "MediaPlayer.h"
#include "DebugOverlay.h"
#include <switch.h>

// Procesa todas las entradas del mando.
void processPadInput(
    PlayerResources& p,
    PlaybackState& playback,
    DebugInfo& debug,
    PadState& pad,
    bool& backToMenu,
    bool& backToBrowser
);
