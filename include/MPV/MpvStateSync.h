#pragma once

#include "MediaPlayer.h"

extern "C" {
#include <mpv/client.h>
}

// Sincroniza duración y listas de pistas desde las propiedades de MPV.
void refreshMpvMetadata(
    PlayerResources& p,
    mpv_handle* mpv
);

// Actualiza posición, duración y estado de pausa desde MPV.
void updatePlaybackPosition(
    PlayerResources& p,
    PlaybackState& playback,
    mpv_handle* mpv
);
