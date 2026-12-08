
#pragma once

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <stdint.h>
#include <string>
#include "MediaPlayer.h"

extern const bool gEnableDebugMessages;

struct DebugInfo {
    char state[64] = "STARTING";
    char error[256] = "NONE";
    char fileName[256] = "";

    uint64_t frames = 0;
    int64_t fileSize = 0;

    bool visible = false;
    bool hasError = false;

    // 0 = oculto, 1 = debug pequeño, 2 = DebugOverlay completo.
    int displayMode = 0;

    uint64_t padButtonsHeld = 0;
    int stickLeftX = 0;
    int stickLeftY = 0;
    int activeTab = 0;
    int selectedTrackIndex = 0;
    int cursorX = 240;
    int cursorY = 120;
    int currentFps = 0;

    // =====================================================
    // DIAGNOSTICO MPV
    // =====================================================

    char mpvProfile[32] = "UNKNOWN";
    char mpvHwdec[64] = "PENDIENTE";

    char mpvDecoderThreads[16] = "0";
    char mpvDemuxerMaxBytes[16] = "0";
    char mpvDemuxerMaxBackBytes[16] = "0";
    char mpvReadahead[16] = "0";
    char mpvFramedrop[16] = "UNKNOWN";

    char mpvLastError[256] = "NINGUNO";
    char mpvCodec[64] = "UNKNOWN";
    char mpvFileFormat[64] = "UNKNOWN";

    int mpvWidth = 0;
    int mpvHeight = 0;

    float mpvFps = 0.0f;

    bool mpvInfoAvailable = false;
};

bool initFonts();
void cleanupFonts();

void setState(DebugInfo& debug, const char* state);
void setError(DebugInfo& debug, const char* message);
void setAvError(DebugInfo& debug, const char* message, int error);

void drawTextDebugTTF(SDL_Renderer*, const std::string&, int, int, int, SDL_Color);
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
