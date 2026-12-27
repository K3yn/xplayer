
#pragma once

#include "MediaPlayer.h"
#include "DebugSupport.h"
#include <SDL2/SDL.h>

// Mapea coordenadas táctiles físicas al espacio lógico de UI rotada.
void mapTouchToUILogical(int screenW, int screenH, int& x, int& y);

// Procesa toques y arrastres en la interfaz principal de reproducción.
void processTouchEvent(PlayerResources& p, PlaybackState& playback,
                       DebugInfo& debug, const SDL_Event& event,
                       bool& backToMenu);

// Procesa toques dentro de la ventana modal del selector de pistas.
// Devuelve true si el evento fue consumido.
// outSelectedTrackIndex:
//   >= 0: fila seleccionada.
//   -2: toque fuera de la ventana (cerrar).
bool processTrackSelectorTouch(SDL_Renderer* renderer, const SDL_Event& event,
                               int totalTracks, int currentSelectedIndex,
                               int& outSelectedTrackIndex);

// Gestiona el control de bloqueo de la esquina superior derecha.
// El primer toque solo muestra el control; el segundo alterna el bloqueo.
// Devuelve true si el evento fue consumido por el candado.
bool handleLockControlTouch(SDL_Renderer* renderer, const SDL_Event& event,
                            PlaybackState& playback);
