#pragma once

#include "MediaPlayer.h"
#include "DebugOverlay.h"
#include <SDL2/SDL.h>

// Procesa toques y arrastres en la interfaz principal de reproducción (barra, botones, bloqueo, volumen y brillo).
void processTouchEvent(PlayerResources& p, PlaybackState& playback, DebugInfo& debug,
                       const SDL_Event& event, bool& backToMenu);

// Procesa toques dentro de la ventana modal del selector de pistas.
// Devuelve true si el evento fue consumido.
// outSelectedTrackIndex >= 0 indica qué fila se pulsó; -2 indica toque fuera de la ventana (cerrar).
bool processTrackSelectorTouch(SDL_Renderer* renderer, const SDL_Event& event,
                               int totalTracks, int currentSelectedIndex,
                               int& outSelectedTrackIndex);