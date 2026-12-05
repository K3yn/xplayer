#pragma once
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <stdint.h>
#include <string>
#include "MediaPlayer.h"

struct DebugInfo {
    char state[64] = "STARTING";
    char error[256] = "NONE";
    char codec[64] = "UNKNOWN";

    uint64_t frames = 0;
    long fileSize = 0;

    bool visible = false;
    bool hasError = false;
    uint64_t padButtonsHeld = 0;
    int stickLeftX = 0;
    int stickLeftY = 0;
    int activeTab = 0;
    int selectedTrackIndex = 0;
    int cursorX = 240;
    int cursorY = 120;
	int currentFps;
};

bool initFonts();
void cleanupFonts();

void setState(DebugInfo& debug, const char* state);
void setError(DebugInfo& debug, const char* message);
void setAvError(DebugInfo& debug, const char* message, int error);

void drawTextDebugTTF(SDL_Renderer* renderer, const std::string& text, int x, int y, int fontSize, SDL_Color color);
void drawSubtitleTTF(SDL_Renderer* renderer, const std::string& text, const SDL_Rect& videoRect);

// Funciones avanzadas de depuración y control de pestañas movidas a su módulo correspondiente
void drawDebug(PlayerResources& p, DebugInfo& debug, bool paused);
bool handleDebugInput(SDL_Event& event, DebugInfo& debug, PlayerResources& p, struct PlaybackState& playback, PadState& pad, bool& backToMenu);
void scrollDebugTracks(int amount);
void revealDebugTrack(int trackIndex, int totalTracks);
void showErrorScreen(PlayerResources& p, DebugInfo& debug);
bool isDebugRawModalOpen();
void toggleDebugRawModal(int mode);