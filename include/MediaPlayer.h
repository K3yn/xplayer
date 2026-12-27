#pragma once

#include <algorithm>
#include <cstdint>
#include <switch.h>
#include <SDL2/SDL.h>
#include <string>
#include <vector>
#include "Config/PlaybackConfig.h"

struct mpv_handle;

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

struct MediaTrack {
    int streamIndex;
    std::string language;
    std::string title;
    std::string codec;
};

struct PlayerResources {
    SDL_Renderer* renderer = nullptr;

    // Handle de mpv activo para este reproductor. Evita depender de un global.
    mpv_handle* mpv = nullptr;

    int width = 0;
    int height = 0;
    int audioIndex = -1;

    // Duracion total del video en segundos (usada por MPV, la interfaz y el seek).
    double durationSeconds = 0.0;

    std::vector<MediaTrack> audioTracks;
    std::vector<MediaTrack> subtitleTracks;
    int selectedAudioTrack = -1;
    int selectedSubtitleTrack = -1;
};

struct PlaybackState {
    bool running = true;
    bool paused = false;
    bool screenLocked = false;
    bool lockPressActive = false;
    Uint32 lockPressTime = 0;
    bool lockIconVisible = false;
    Uint32 lockIconLastInteractionTime = 0;
    Uint32 lockIconHideDelay = 1500;

    bool barVisible = true;
    Uint32 barLastInteractionTime = 0;
    bool switchStatusVisible = false;
    Uint32 switchStatusLastInteractionTime = 0;

    // Navegación circular de controles inferiores con el mando.
    // Orden lógico: volumen, controles inferiores de izquierda a derecha,
    // brillo. La navegación horizontal envuelve ambos extremos.
    bool padControlNavigationActive = false;
    bool padControlAdjustMode = false;
    int padControlFocusIndex = 0;
    int padControlPreviousDirection = 0;
    Uint32 padControlNextNavTick = 0;
    // Ultima interaccion de la navegacion con el mando; oculta los
    // controles y desactiva el foco tras 4 segundos de inactividad.
    Uint32 padControlLastInteractionTime = 0;

    double timelineOffsetSec = 0.0;
    uint32_t clockStart = 0;
    uint32_t totalPausedTicks = 0;
    uint32_t pauseStartedAt = 0;
    bool clockStarted = false;
    float playbackSpeed = 1.0f;

    float volumeLevel = 1.0f;
    bool muted = false;
    float preMuteVolume = 1.0f;
    float brightnessLevel = 1.0f;

    bool isDraggingVolume = false;
    bool isDraggingBrightness = false;
    bool volumeTouchPending = false;
    bool brightnessTouchPending = false;
    int volumeTouchStartX = 0;
    int volumeTouchStartY = 0;
    float volumeTouchStartLevel = 1.0f;
    int brightnessTouchStartX = 0;
    int brightnessTouchStartY = 0;
    float brightnessTouchStartLevel = 1.0f;
    bool volumeAngleInitialized = false;
    bool brightnessAngleInitialized = false;
    float volumeLastAngle = 0.0f;
    float brightnessLastAngle = 0.0f;
    Uint32 volumeBarTimer = 0;
    Uint32 brightnessBarTimer = 0;

    std::string trackNotificationText;
    Uint32 trackNotificationTimer = 0;

    bool resumePromptActive = false;
    bool resumePromptChoiceResume = true;
    double resumePromptPositionSeconds = 0.0;
    std::string resumePromptPath;

    bool triggerScreenshot = false;

    void setVolume(float level, Uint32 now) {
        const float maxLevel = playbackAudioMaxVolume() / 100.0f;
        level = std::clamp(level, 0.0f, maxLevel);
        if (level <= 0.001f) {
            if (volumeLevel > 0.001f)
                preMuteVolume = volumeLevel;
            volumeLevel = 0.0f;
            muted = true;
        } else {
            volumeLevel = level;
            muted = false;
        }
        volumeBarTimer = now;
    }

    void toggleMute(Uint32 now) {
        setVolume(muted ? (preMuteVolume > 0.001f ? preMuteVolume : 0.5f) : 0.0f, now);
    }
};

enum class TrackSelectorType {
    None,
    Audio,
    Subtitle
};

double currentPlaybackSeconds(const PlaybackState& playback);
void setPlaybackPaused(PlayerResources& p, PlaybackState& playback, bool paused);
void seekVideo(PlayerResources& p, PlaybackState& playback, double targetSec);
void cyclePlaybackSpeed(PlayerResources& p, PlaybackState& playback);
void setPlaybackSpeedValue(PlayerResources& p, PlaybackState& playback, float newSpeed);

void openAudioTrackSelector(PlayerResources& p);
void openSubtitleTrackSelector(PlayerResources& p);

int getTrackSelectorCount(PlayerResources& p);

bool switchAudioTrack(
    PlayerResources& p,
    int streamIndex,
    PlaybackState& playback,
    DebugInfo& debug
);

bool switchSubtitleTrack(
    PlayerResources& p,
    int streamIndex,
    DebugInfo& debug
);

TrackSelectorType getTrackSelectorType();
void setTrackSelectorType(TrackSelectorType type);

int getTrackSelectorIndex();
void setTrackSelectorIndex(int index);

int getTrackSelectorPreviousDirection();
void setTrackSelectorPreviousDirection(int dir);

Uint32 getTrackSelectorNextNavTick();
void setTrackSelectorNextNavTick(Uint32 tick);

void confirmTrackSelection(
    PlayerResources& p,
    PlaybackState& playback,
    DebugInfo& debug,
    PadState& pad,
    Uint32 delayMs
);

int runPlayer(SDL_Renderer* renderer, PadState& pad);

const std::string& getSubtitleRawText();
const std::string& getSubtitleRawAss();
