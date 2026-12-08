#pragma once

#include "MediaPlayer.h"

extern "C" {
#include <mpv/client.h>
}

// Configura la salida de audio de MPV.
// Debe llamarse antes de mpv_initialize().
int configureMpvAudio(mpv_handle* mpv);

// Actualiza la lista de pistas de audio disponibles.
void refreshMpvAudioTracks(PlayerResources& p, mpv_handle* mpv);

// Cambia la pista de audio activa.
bool switchMpvAudioTrack(
    PlayerResources& p,
    mpv_handle* mpv,
    int streamIndex,
    DebugInfo& debug
);

// Aplica el volumen definido en PlaybackState.
void applyMpvAudioVolume(
    mpv_handle* mpv,
    const PlaybackState& playback
);