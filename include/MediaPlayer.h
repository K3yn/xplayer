
#pragma once

#include <switch.h>
#include <SDL2/SDL.h>
#include <string>
#include <vector>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
}

struct DebugInfo;

struct MediaTrack {
    int streamIndex;
    std::string language;
    std::string title;
    std::string codec;
};

struct SubtitleCue {
    std::string text;
    double startSec = 0.0;
    double endSec = 0.0;
};

struct PlayerResources {
    SDL_Renderer* renderer = nullptr;
    FILE* videoFile = nullptr;
    AVFormatContext* format = nullptr;
    AVIOContext* io = nullptr;
    AVCodecContext* decoder = nullptr;
    AVCodecContext* audioDecoder = nullptr;
    AVCodecContext* subtitleDecoder = nullptr;
    AVFrame* frame = nullptr;
    AVFrame* audioFrame = nullptr;
    AVPacket* packet = nullptr;
    SDL_Texture* texture = nullptr;
    SwsContext* sws = nullptr;
    SwrContext* swr = nullptr;
    uint8_t* rgbBuffer = nullptr;
    SDL_AudioDeviceID audioDevice = 0;

    int width = 0;
    int height = 0;
    int videoIndex = -1;
    int audioIndex = -1;

    // Duracion total del video en segundos (usada por MPV, la interfaz y el seek).
    double durationSeconds = 0.0;

    std::vector<MediaTrack> audioTracks;
    std::vector<MediaTrack> subtitleTracks;
    int selectedAudioTrack = -1;
    int selectedSubtitleTrack = -1;

    std::string activeSubtitleText;
    double subtitleStartSec = 0.0;
    double subtitleEndSec = 0.0;

    // Cola de subtítulos pendientes de presentación.
    std::vector<SubtitleCue> subtitleQueue;
};

struct PlaybackState {
    bool running = true;
    bool paused = false;
    bool screenLocked = false;
    bool lockIconVisible = false;
    Uint32 lockIconLastInteractionTime = 0;
    Uint32 lockIconHideDelay = 1500;

    bool barVisible = true;
    Uint32 barLastInteractionTime = 0;

    double timelineOffsetSec = 0.0;
    uint32_t clockStart = 0;
    uint32_t totalPausedTicks = 0;
    uint32_t pauseStartedAt = 0;
    bool clockStarted = false;
    float playbackSpeed = 1.0f;

    float volumeLevel = 1.0f;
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

    int64_t firstPts = AV_NOPTS_VALUE;
    int frameNumber = 0;
    double frameDuration = 33.333;
    bool seekFramePending = false;
    uint64_t seekSerial = 0;

    double audioSeekTargetSec = 0.0;
    bool audioNeedsSeekTrim = false;
    bool resumeAudioAfterSeek = false;
    bool triggerScreenshot = false;
};

enum class TrackSelectorType {
    None,
    Audio,
    Subtitle
};

double currentPlaybackSeconds(const PlaybackState& playback);
void setPlaybackPaused(PlayerResources& p, PlaybackState& playback, bool paused);
void seekVideo(PlayerResources& p, PlaybackState& playback, double targetSec);
void cyclePlaybackSpeed(PlaybackState& playback);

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
