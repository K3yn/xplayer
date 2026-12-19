

#pragma once

#include "MediaPlayer.h"

struct DebugInfo;

bool initializePlayerStatusServices();
void cleanupPlayerStatusServices();

// Dibuja todos los elementos de la interfaz del reproductor.
// El fotograma de vídeo debe estar renderizado previamente por MPV.
bool renderPlayerUI(
    PlayerResources& p,
    DebugInfo& debug,
    PlaybackState& playback,
    int outputW,
    int outputH
);
