
#pragma once

#include <SDL2/SDL.h>
#include <string>
#include <vector>

// Iconos de los controles del reproductor.
void drawJumpStartIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color);
void drawJumpEndIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color);
void drawPauseIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color);
void drawRewindIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color);
void drawForwardIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color);
void drawAudioTrackIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color);
void drawSubTrackIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color);
void drawCameraIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color);
void drawLockIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color, bool locked);

// Dibuja el candado y oculta el icono al vencer su temporizador visual.
// No modifica el estado de bloqueo ni gestiona eventos tactiles.
void drawLockControl(SDL_Renderer* renderer, int outputW,
                     bool& visible, bool locked,
                     Uint32& lastInteractionTime, Uint32 hideDelay);
void drawBrightnessIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color);
void drawSpeakerIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color);
void drawTriangleRight(SDL_Renderer* renderer, int x, int y,
                       int w, int h, SDL_Color color);
// Control circular de volumen y brillo.
void drawCircularControl(SDL_Renderer* renderer, int cx, int cy, int baseRadius,
                         float level, bool isVolume, SDL_Color iconColor);

// Ventana de seleccion de pistas de audio y subtitulos.
void drawTrackSelectorWindow(SDL_Renderer* renderer, bool isAudio,
                             const std::vector<std::string>& labels,
                             int selectedIndex, int activeIndex);
