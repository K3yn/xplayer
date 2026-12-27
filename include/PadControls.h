
#pragma once

#include "MediaPlayer.h"
#include "DebugSupport.h"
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
