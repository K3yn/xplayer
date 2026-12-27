#pragma once

#include <SDL2/SDL.h>
#include <string>
#include "MediaPlayer.h"

// API publica del debug. La activacion se decide en main.cpp mediante
// ENABLE_DEBUG_OVERLAY y se aplica en tiempo de ejecucion con
// gEnableDebugOverlay; no hay flags especiales en el Makefile.

extern const bool gEnableDebugOverlay;

bool initFonts();
void cleanupFonts();

void setState(DebugInfo& debug, const char* state);
void setError(DebugInfo& debug, const char* message);
void setAvError(DebugInfo& debug, const char* message, int error);

void drawTextDebugTTF(SDL_Renderer*, const std::string&, int, int, int, SDL_Color);
void drawTextDebugSmall(SDL_Renderer*, const std::string&, int, int, SDL_Color);
int measureDebugTextWidth(const char* text, int fontSize = 26);
int drawDebugLabelValue(SDL_Renderer*, const char*, const char*,
                        int, int, int, SDL_Color, SDL_Color,
                        bool smallValue = false);
void drawSubtitleTTF(SDL_Renderer*, const std::string&, const SDL_Rect&);

void drawDebug(PlayerResources& p, DebugInfo& debug, bool paused);

bool handleDebugInput(
    SDL_Event& event,
    DebugInfo& debug,
    PlayerResources& p,
    struct PlaybackState& playback,
    PadState& pad,
    bool& backToMenu
);

void scrollDebugTracks(int amount);
void revealDebugTrack(int trackIndex, int totalTracks);
void showErrorScreen(PlayerResources& p, DebugInfo& debug);
bool isDebugRawModalOpen();
void toggleDebugRawModal(int mode);
