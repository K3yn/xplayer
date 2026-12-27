#include "MediaPlayer.h"
#include "RomfsIO.h"
#include "DebugSupport.h"
#include "FileBrowser.h"
#include "FileBrowser/UsbBrowser.h"
#include "PadControls.h"
#include "Subtitles.h"
#include "Audio.h"
#include "PlayerUI.h"
#include "MPV/MpvCore.h"
#include "MPV/MpvPlayerCore.h"
#include "MPV/MpvStateSync.h"
#include "PlayerInput.h"
#include "TrackSelector.h"
#include "FileBrowser/BrowserSession.h"
#include "Config/PlaybackConfig.h"
#include "PlaybackResume.h"

#include <switch.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengles2.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <initializer_list>
#include <utility>
#include <vector>
#include <sys/stat.h>

extern "C" {
#include <mpv/client.h>
#include <mpv/render_gl.h>
}

// Interruptor global del panel DebugOverlay, definido en main.cpp.
extern const bool gEnableDebugOverlay;

// Tiempo máximo de espera para diagnosticar una apertura que no termina.
static constexpr Uint32 MPV_OPEN_TIMEOUT_MS = 15000;

// Tiempo máximo de espera para que mpv termine de soltar el archivo al salir.
static constexpr Uint32 MPV_STOP_TIMEOUT_MS = 6000;

namespace {

constexpr char MPV_DIAGNOSTIC_LOG_PATH[] =
    "sdmc:/switch/xplayer/mpv-debug.log";
constexpr long MPV_DIAGNOSTIC_LOG_MAX_BYTES = 1024 * 1024;
bool mpvRenderStallLogged = false;

void closeMpvDiagnosticLog(FILE*& logFile) {
    if (!logFile)
        return;

    if (std::fclose(logFile) != 0)
        SDL_Log("XPLAYER MPV: failed to close diagnostic log");

    logFile = nullptr;
}

void beginMpvDiagnosticLog(FILE*& logFile,
                           const DebugInfo& debug,
                           const MpvConfig& config) {
    closeMpvDiagnosticLog(logFile);
    mpvRenderStallLogged = false;

    // El diagnostico de mpv solo se escribe cuando el debug esta activado.
    // Con el desactivado no se crea mpv-debug.log y se borra cualquiera que
    // hubiera quedado de una sesion anterior.
    if (!gEnableDebugOverlay) {
        std::remove(MPV_DIAGNOSTIC_LOG_PATH);
        return;
    }

    mkdir("sdmc:/switch", 0777);
    mkdir("sdmc:/switch/xplayer", 0777);

    logFile = std::fopen(MPV_DIAGNOSTIC_LOG_PATH, "wb");

    if (!logFile) {
        SDL_Log("XPLAYER MPV: could not open %s",
                MPV_DIAGNOSTIC_LOG_PATH);
        return;
    }

    std::fprintf(
        logFile,
        "XPLAYER MPV diagnostics\nmode=%s hwdec-requested=%s file=%s\n",
        debug.mpvProfile,
        config.hwdec,
        debug.fileName
    );
    std::fflush(logFile);
}

void writeMpvDiagnosticLog(FILE* logFile,
                           const mpv_event_log_message* message) {
    if (!logFile || !message || !message->text)
        return;

    const char* level = message->level ? message->level : "unknown";
    const char* prefix = message->prefix ? message->prefix : "mpv";
    const bool isError =
        strcmp(level, "fatal") == 0 ||
        strcmp(level, "error") == 0 ||
        strcmp(level, "warn") == 0;
    const bool isRenderStall =
        strcmp(prefix, "vo/libmpv") == 0 &&
        strstr(
            message->text,
            "mpv_render_context_render() not being called or stuck"
        ) != nullptr;
    const bool isDecoderInfo =
        strcmp(prefix, "vd") == 0 &&
        (strstr(message->text, "Using hardware decoding") != nullptr ||
         strstr(message->text, "Decoder format:") != nullptr);
    const bool isRenderConfig =
        strcmp(prefix, "vo/libmpv") == 0 &&
        strstr(message->text, "reconfig to") != nullptr;

    if (!isError && !isRenderStall && !isDecoderInfo && !isRenderConfig)
        return;

    if (isRenderStall) {
        if (mpvRenderStallLogged)
            return;

        mpvRenderStallLogged = true;
    }

    const long currentSize = std::ftell(logFile);

    if (currentSize < 0 || currentSize >= MPV_DIAGNOSTIC_LOG_MAX_BYTES)
        return;

    std::fprintf(
        logFile,
        "[%s] %s: %s",
        level,
        prefix,
        message->text
    );

    if (std::fflush(logFile) != 0)
        SDL_Log("XPLAYER MPV: failed to flush diagnostic log");
}

void writeMpvDiagnosticVideoInfo(FILE* logFile,
                                 const DebugInfo& debug) {
    if (!logFile)
        return;

    std::fprintf(logFile, "FILE_LOADED\n");
    std::fprintf(logFile, "codec=%s\n", debug.mpvCodec);
    std::fprintf(logFile, "hwdec-current=%s\n", debug.mpvHwdec);
    std::fprintf(logFile, "width=%d - ", debug.mpvWidth);
    std::fprintf(logFile, "height=%d\n", debug.mpvHeight);
    std::fprintf(logFile, "fps=%.3f\n", debug.mpvFps);

    if (std::fflush(logFile) != 0)
        SDL_Log("XPLAYER MPV: failed to flush diagnostic log");
}

std::string lowercaseSubtitleText(const std::string& text) {
    std::string normalized = text;
    std::transform(normalized.begin(), normalized.end(), normalized.begin(),
                   [](unsigned char ch) {
                       return static_cast<char>(std::tolower(ch));
                   });
    return normalized;
}

bool containsLanguageLabel(const std::string& text,
                           std::initializer_list<const char*> labels) {
    const std::string normalized = lowercaseSubtitleText(text);
    for (const char* label : labels) {
        if (normalized.find(label) != std::string::npos)
            return true;
    }
    return false;
}

bool trackLanguageCodeMatches(const std::string& trackLanguage,
                              const char* preferredLanguage) {
    if (!preferredLanguage)
        return false;

    std::string normalized = lowercaseSubtitleText(trackLanguage);
    const size_t separator = normalized.find_first_of("-_ \t");
    if (separator != std::string::npos)
        normalized.resize(separator);

    if (normalized.empty() || normalized == "und")
        return false;
    if (normalized == preferredLanguage)
        return true;

    const char* iso6393 = nullptr;
    const char* legacyIso6393 = nullptr;
    if (strcmp(preferredLanguage, "es") == 0) iso6393 = "spa";
    else if (strcmp(preferredLanguage, "en") == 0) iso6393 = "eng";
    else if (strcmp(preferredLanguage, "fr") == 0) {
        iso6393 = "fra";
        legacyIso6393 = "fre";
    } else if (strcmp(preferredLanguage, "de") == 0) {
        iso6393 = "deu";
        legacyIso6393 = "ger";
    } else if (strcmp(preferredLanguage, "it") == 0) iso6393 = "ita";
    else if (strcmp(preferredLanguage, "pt") == 0) iso6393 = "por";
    else if (strcmp(preferredLanguage, "ja") == 0) iso6393 = "jpn";
    else if (strcmp(preferredLanguage, "zh") == 0) {
        iso6393 = "zho";
        legacyIso6393 = "chi";
    } else if (strcmp(preferredLanguage, "ko") == 0) iso6393 = "kor";
    else if (strcmp(preferredLanguage, "ru") == 0) iso6393 = "rus";
    else if (strcmp(preferredLanguage, "nl") == 0) {
        iso6393 = "nld";
        legacyIso6393 = "dut";
    }

    return (iso6393 && normalized == iso6393) ||
           (legacyIso6393 && normalized == legacyIso6393);
}

bool trackLanguageLabelMatches(const std::string& value,
                               const char* preferredLanguage) {
    if (!preferredLanguage)
        return false;

    if (strcmp(preferredLanguage, "es") == 0)
        return containsLanguageLabel(value, {"spanish", "espanol", "español", "castellano"});
    if (strcmp(preferredLanguage, "en") == 0)
        return containsLanguageLabel(value, {"english", "ingles", "inglés"});
    if (strcmp(preferredLanguage, "fr") == 0)
        return containsLanguageLabel(value, {"french", "francais", "français",
                                              "francaise", "française"});
    if (strcmp(preferredLanguage, "de") == 0)
        return containsLanguageLabel(value, {"german", "deutsch"});
    if (strcmp(preferredLanguage, "it") == 0)
        return containsLanguageLabel(value, {"italian", "italiano"});
    if (strcmp(preferredLanguage, "pt") == 0)
        return containsLanguageLabel(value, {"portuguese", "portugues", "português"});
    if (strcmp(preferredLanguage, "ja") == 0)
        return containsLanguageLabel(value, {"japanese", "日本語"});
    if (strcmp(preferredLanguage, "zh") == 0)
        return containsLanguageLabel(value, {"chinese", "mandarin", "中文"});
    if (strcmp(preferredLanguage, "ko") == 0)
        return containsLanguageLabel(value, {"korean", "한국어"});
    if (strcmp(preferredLanguage, "ru") == 0)
        return containsLanguageLabel(value, {"russian", "русский"});
    if (strcmp(preferredLanguage, "nl") == 0)
        return containsLanguageLabel(value, {"dutch", "nederlands"});
    return false;
}

bool mediaTrackMatchesLanguage(const MediaTrack& track,
                               const char* preferredLanguage) {
    if (trackLanguageCodeMatches(track.language, preferredLanguage))
        return true;

    return trackLanguageLabelMatches(track.language, preferredLanguage);
}

int initialAudioStream(const PlayerResources& player) {
    const int mode = playbackAudioStartupMode();
    if (mode == XPlayerAudioStartupAuto || player.audioTracks.empty())
        return -1;

    if (mode == XPlayerAudioStartupPreferredLanguage) {
        const int language = playbackAudioLanguage();
        if (language == XPlayerAudioLanguageDefault)
            return -1;
        const char* preferredLanguage = playbackAudioLanguageCode(language);
        for (const MediaTrack& track : player.audioTracks) {
            if (mediaTrackMatchesLanguage(track, preferredLanguage))
                return track.streamIndex;
        }
        return -1;
    }

    // First available
    return player.audioTracks.front().streamIndex;
}

int initialSubtitleStream(const PlayerResources& player) {
    const int mode = playbackSubtitleStartupMode();
    if (mode == XPlayerSubtitleStartupOff || player.subtitleTracks.empty())
        return -1;

    if (mode == XPlayerSubtitleStartupPreferLanguage) {
        const char* preferredLanguage =
            playbackSubtitleLanguageCode(playbackSubtitlePreferredLanguage());
        for (const MediaTrack& track : player.subtitleTracks) {
            if (mediaTrackMatchesLanguage(track, preferredLanguage))
                return track.streamIndex;
        }
    }

    return player.subtitleTracks.front().streamIndex;
}

mpv_handle* gLastAspectMpvHandle = nullptr;
int gLastAspectMode = -1;

void resetMpvAspectRatioCache() {
    gLastAspectMpvHandle = nullptr;
    gLastAspectMode = -1;
}

void applyMpvAspectRatio(mpv_handle* mpv, bool force = false) {
    if (!mpv)
        return;

    const int mode = playbackAspectRatio();

    if (!force && mpv == gLastAspectMpvHandle && mode == gLastAspectMode)
        return;

    switch (mode) {
        case XPlayerAspectStretch:
            mpv_set_property_string(mpv, "keepaspect", "no");
            mpv_set_property_string(mpv, "video-aspect-override", "no");
            mpv_set_property_string(mpv, "panscan", "0.0");
            break;

        case XPlayerAspect16_9:
            mpv_set_property_string(mpv, "keepaspect", "yes");
            mpv_set_property_string(mpv, "video-aspect-override", "16:9");
            mpv_set_property_string(mpv, "panscan", "0.0");
            break;

        case XPlayerAspect4_3:
            mpv_set_property_string(mpv, "keepaspect", "yes");
            mpv_set_property_string(mpv, "video-aspect-override", "4:3");
            mpv_set_property_string(mpv, "panscan", "0.0");
            break;

        case XPlayerAspectFit:
        case XPlayerAspectAuto:
        default:
            mpv_set_property_string(mpv, "keepaspect", "yes");
            mpv_set_property_string(mpv, "video-aspect-override", "no");
            mpv_set_property_string(mpv, "panscan", "0.0");
            break;
    }

    gLastAspectMpvHandle = mpv;
    gLastAspectMode = mode;
}

mpv_handle* gLastSubtitleDisplayMpvHandle = nullptr;
int gLastSubtitleDisplaySize = -1;
int gLastSubtitleDisplayDelayMs = 0;
int gLastSubtitleDisplayPosition = -1;

mpv_handle* gLastVideoRotationMpvHandle = nullptr;
int gLastVideoRotation = -1;

void applyMpvSubtitleDisplaySettings(mpv_handle* mpv, bool force = false) {
    if (!mpv)
        return;

    const int size = playbackSubtitleSize();
    const int delayMs = playbackSubtitleDelayMs();
    const int position = playbackSubtitleMpvPosition();

    if (!force && mpv == gLastSubtitleDisplayMpvHandle &&
        size == gLastSubtitleDisplaySize &&
        delayMs == gLastSubtitleDisplayDelayMs &&
        position == gLastSubtitleDisplayPosition)
        return;

    char subScale[24];
    char subDelay[24];
    char subPos[24];
    snprintf(subScale, sizeof(subScale), "%.2f", size / 100.0);
    snprintf(subDelay, sizeof(subDelay), "%.3f", delayMs / 1000.0);
    snprintf(subPos, sizeof(subPos), "%d", position);

    mpv_set_property_string(mpv, "sub-scale", subScale);
    mpv_set_property_string(mpv, "sub-delay", subDelay);
    mpv_set_property_string(mpv, "sub-pos", subPos);

    gLastSubtitleDisplayMpvHandle = mpv;
    gLastSubtitleDisplaySize = size;
    gLastSubtitleDisplayDelayMs = delayMs;
    gLastSubtitleDisplayPosition = position;
}

void applyMpvVideoRotation(mpv_handle* mpv, bool force = false) {
    if (!mpv)
        return;

    const int rotation = playbackVideoRotation();
    if (!force && mpv == gLastVideoRotationMpvHandle &&
        rotation == gLastVideoRotation)
        return;

    const char* value = "0";
    switch (rotation) {
        case XPlayerVideoRotation90:  value = "90";  break;
        case XPlayerVideoRotation180: value = "180"; break;
        case XPlayerVideoRotation270: value = "270"; break;
        case XPlayerVideoRotationOff:
        default:                      value = "0";   break;
    }

    mpv_set_property_string(mpv, "video-rotate", value);

    gLastVideoRotationMpvHandle = mpv;
    gLastVideoRotation = rotation;
}

} // namespace

// ------------------------------------------------------------
// API DE CONTROL
// ------------------------------------------------------------

double currentPlaybackSeconds(const PlaybackState& playback) {
    return playback.timelineOffsetSec;
}

void setPlaybackPaused(
    PlayerResources& p,
    PlaybackState& playback,
    bool paused
) {
    playback.barVisible = true;
    playback.barLastInteractionTime = SDL_GetTicks();

    if (!p.mpv || playback.paused == paused) {
        playback.paused = paused;
        return;
    }

    int value = paused ? 1 : 0;

    if (mpv_set_property(
            p.mpv,
            "pause",
            MPV_FORMAT_FLAG,
            &value
        ) >= 0) {
        playback.paused = paused;
    }
}

void seekVideo(
    PlayerResources& p,
    PlaybackState& playback,
    double targetSec
) {
    if (!p.mpv || p.durationSeconds <= 0.0)
        return;

    targetSec = std::clamp(
        targetSec,
        0.0,
        p.durationSeconds
    );

    char target[48];
    snprintf(target, sizeof(target), "%.3f", targetSec);

    const char* command[] = {
        "seek",
        target,
        "absolute+exact",
        nullptr
    };

    if (mpv_command(p.mpv, command) >= 0) {
        playback.timelineOffsetSec = targetSec;
        playback.barVisible = true;
        playback.barLastInteractionTime = SDL_GetTicks();
    }
}

void setPlaybackSpeedValue(PlayerResources& p, PlaybackState& playback, float newSpeed) {
    const float clampedSpeed = std::clamp(newSpeed, 0.25f, 4.0f);
    playback.playbackSpeed = clampedSpeed;

    if (p.mpv) {
        double speed = static_cast<double>(clampedSpeed);

        mpv_set_property(
            p.mpv,
            "speed",
            MPV_FORMAT_DOUBLE,
            &speed
        );
    }

    char message[48];

    snprintf(
        message,
        sizeof(message),
        "Speed: %.2fx",
        clampedSpeed
    );

    playback.trackNotificationText = message;
    playback.trackNotificationTimer = SDL_GetTicks();
}

void cyclePlaybackSpeed(PlayerResources& p, PlaybackState& playback) {
    float nextSpeed = 0.5f;

    if (playback.playbackSpeed == 0.5f)
        nextSpeed = 1.0f;
    else if (playback.playbackSpeed == 1.0f)
        nextSpeed = 1.25f;
    else if (playback.playbackSpeed == 1.25f)
        nextSpeed = 1.5f;
    else if (playback.playbackSpeed == 1.5f)
        nextSpeed = 2.0f;
    else
        nextSpeed = 0.5f;

    setPlaybackSpeedValue(p, playback, nextSpeed);
}

// ------------------------------------------------------------
// CAMBIO DE PISTAS
// ------------------------------------------------------------

bool switchAudioTrack(
    PlayerResources& p,
    int streamIndex,
    PlaybackState& /*playback*/,
    DebugInfo& debug
) {
    return switchMpvAudioTrack(
        p,
        p.mpv,
        streamIndex,
        debug
    );
}

bool switchSubtitleTrack(
    PlayerResources& p,
    int streamIndex,
    DebugInfo& debug
) {
    if (!p.mpv)
        return false;

    int result = 0;

    if (streamIndex < 0) {
        result = mpv_set_property_string(
            p.mpv,
            "sid",
            "no"
        );
    } else {
        int64_t id = streamIndex;

        result = mpv_set_property(
            p.mpv,
            "sid",
            MPV_FORMAT_INT64,
            &id
        );
    }

    if (result >= 0) {
        int visible = streamIndex >= 0 ? 1 : 0;
        result = mpv_set_property(
            p.mpv,
            "sub-visibility",
            MPV_FORMAT_FLAG,
            &visible
        );
    }

    if (result < 0) {
        setError(debug, "Failed to switch subtitle track");
        return false;
    }

    p.selectedSubtitleTrack = streamIndex;

    clearSubtitleDisplay();

    return true;
}

// ------------------------------------------------------------
// RENDERIZADO DEL VÍDEO MPV + INTERFAZ
// ------------------------------------------------------------

// ------------------------------------------------------------
// RENDERIZADO DEL VÍDEO MPV + INTERFAZ
// ------------------------------------------------------------

// ------------------------------------------------------------
// RENDERIZADO DEL VÍDEO MPV + INTERFAZ
// ------------------------------------------------------------

// ------------------------------------------------------------
// RENDERIZADO DEL VÍDEO MPV + INTERFAZ
// ------------------------------------------------------------
static bool renderPlayerState(
    PlayerResources& p,
    DebugInfo& debug,
    PlaybackState& playback,
    PadState& /*pad*/,
    mpv_render_context* mpvGl
) {
    int outputW = 0;
    int outputH = 0;

    if (SDL_GetRendererOutputSize(
            p.renderer,
            &outputW,
            &outputH
        ) < 0 ||
        outputW <= 0 ||
        outputH <= 0) {
        return false;
    }

    static Uint32 lastFpsTick = 0;
    static int frameCount = 0;
    static int currentFps = 0;

    const Uint32 now = SDL_GetTicks();

    ++frameCount;

    if (now - lastFpsTick >= 1000) {
        currentFps = frameCount;
        frameCount = 0;
        lastFpsTick = now;
    }

    debug.currentFps = currentFps;

    SDL_SetRenderDrawBlendMode(
        p.renderer,
        SDL_BLENDMODE_NONE
    );

    SDL_SetRenderDrawColor(
        p.renderer,
        0, 0, 0, 255
    );

    SDL_RenderClear(p.renderer);

#if SDL_VERSION_ATLEAST(2, 0, 10)
    SDL_RenderFlush(p.renderer);
#endif

    mpv_opengl_fbo fbo{};
    fbo.fbo = 0;
    fbo.w = outputW;
    fbo.h = outputH;

    int flipY = 1;

    mpv_render_param renderParams[] = {
        { MPV_RENDER_PARAM_OPENGL_FBO, &fbo },
        { MPV_RENDER_PARAM_FLIP_Y, &flipY },
        { MPV_RENDER_PARAM_INVALID, nullptr }
    };

    if (mpvGl && SDL_GL_GetCurrentContext()) {
        if (mpv_render_context_render(mpvGl, renderParams) < 0)
            return false;

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    if (!renderPlayerUI(p, debug, playback, outputW, outputH))
        return false;

    if (mpvGl)
        mpv_render_context_report_swap(mpvGl);

    return true;
}

// ------------------------------------------------------------
// ENTRADA SDL TÁCTIL + MANDO
// ------------------------------------------------------------

static void applyMpvAudioSettings(mpv_handle* mpv, bool force = false) {
    if (!mpv) return;
    static mpv_handle* lastMpv = nullptr;
    static int lastDelay = 999999;
    static int lastNorm = -1;
    static int lastChannels = -1;

    const int delayMs = playbackAudioDelayMs();
    const int norm = playbackAudioNormalizationEnabled() ? 1 : 0;
    const int channels = playbackAudioChannels();

    if (force || mpv != lastMpv || delayMs != lastDelay) {
        const double sec = delayMs / 1000.0;
        mpv_set_property(mpv, "audio-delay", MPV_FORMAT_DOUBLE, (void*)&sec);
        lastDelay = delayMs;
    }
    if (force || mpv != lastMpv || norm != lastNorm) {
        if (norm)
            mpv_set_property_string(mpv, "af", "lavfi=[loudnorm=I=-16:TP=-1.5:LRA=11]");
        else
            mpv_set_property_string(mpv, "af", "");
        lastNorm = norm;
    }
    if (force || mpv != lastMpv || channels != lastChannels) {
        if (channels == XPlayerAudioChannelsMono)
            mpv_set_property_string(mpv, "audio-channels", "mono");
        else
            mpv_set_property_string(mpv, "audio-channels", "stereo");
        lastChannels = channels;
    }
    lastMpv = mpv;
}

static void applyMpvUserSettings(
    PlayerResources& p,
    const PlaybackState& playback,
    bool forceAspect = false
) {
    if (!p.mpv)
        return;

    applyMpvAudioVolume(p.mpv, playback);
    applyMpvAudioSettings(p.mpv, forceAspect);
    applyMpvAspectRatio(p.mpv, forceAspect);
    applyMpvSubtitleDisplaySettings(p.mpv, forceAspect);
    applyMpvVideoRotation(p.mpv, forceAspect);

    double speedValue = std::max(
        0.1,
        static_cast<double>(playback.playbackSpeed)
    );

    void* speedData = static_cast<void*>(&speedValue);

    mpv_set_property(
        p.mpv,
        "speed",
        MPV_FORMAT_DOUBLE,
        speedData
    );
}

// ------------------------------------------------------------
// DIAGNÓSTICO DE APERTURA MPV
// ------------------------------------------------------------

static bool stopPlayback(mpv_handle* mpv) {
    constexpr uint64_t stopId = 0x58505354;
    const char* command[] = {"stop", nullptr};
    if (mpv_command_async(mpv, stopId, command) < 0)
        return false;

    // A paused or buffering player also reports core-idle.
    const Uint32 start = SDL_GetTicks();
    bool acknowledged = false;
    while (SDL_GetTicks() - start < MPV_STOP_TIMEOUT_MS) {
        mpv_event* event = mpv_wait_event(mpv, 0.02);
        if (!event || event->event_id == MPV_EVENT_SHUTDOWN)
            return false;
        if (event->event_id == MPV_EVENT_COMMAND_REPLY && event->reply_userdata == stopId) {
            if (event->error < 0)
                return false;
            acknowledged = true;
        }
        // Drain events from the previous file before issuing another loadfile.
        if (acknowledged && event->event_id == MPV_EVENT_NONE) {
            int idle = 0;
            if (mpv_get_property(mpv, "idle-active", MPV_FORMAT_FLAG, &idle) >= 0 && idle)
                return true;
        }
    }
    return false;
}

static void logMpvEndFileEvent(
    const mpv_event_end_file* end
) {
    if (!end) {
        SDL_Log("XPLAYER MPV: END_FILE without event data");
        return;
    }

    const char* reasonText = "UNKNOWN";

    switch (end->reason) {
        case MPV_END_FILE_REASON_EOF:
            reasonText = "EOF";
            break;

        case MPV_END_FILE_REASON_STOP:
            reasonText = "STOP";
            break;

        case MPV_END_FILE_REASON_QUIT:
            reasonText = "QUIT";
            break;

        case MPV_END_FILE_REASON_ERROR:
            reasonText = "ERROR";
            break;

        case MPV_END_FILE_REASON_REDIRECT:
            reasonText = "REDIRECT";
            break;

        default:
            break;
    }

    SDL_Log(
        "XPLAYER MPV: END_FILE reason=%s (%d), error=%d (%s)",
        reasonText,
        static_cast<int>(end->reason),
        end->error,
        end->error < 0
            ? mpv_error_string(end->error)
            : "No error"
    );
}

static bool getNextQueuedVideoPath(const std::string& currentPath,
                                   std::string& nextPath) {
    BrowserSession& session = browserSession();
    if (session.playbackQueueIndex >= session.playbackQueue.size() ||
        session.playbackQueue[session.playbackQueueIndex] != currentPath ||
        session.playbackQueueIndex + 1 >= session.playbackQueue.size()) {
        return false;
    }

    ++session.playbackQueueIndex;
    nextPath = session.playbackQueue[session.playbackQueueIndex];
    return true;
}

// ------------------------------------------------------------
// PUNTO DE ENTRADA DEL REPRODUCTOR
// ------------------------------------------------------------

int runPlayer(SDL_Renderer* renderer, PadState& pad) {
    if (!renderer)
        return -1;

    initializePlayerStatusServices();

    MpvPlayerResources mpvResources;

    PlayerResources p;

    p.renderer = renderer;
    p.width = 1280;
    p.height = 720;

    PlaybackState playback;

    playback.barVisible = false;
    playback.lockIconVisible = false;

    playback.barLastInteractionTime = 0;
    playback.lockIconLastInteractionTime = 0;
    playback.lockIconHideDelay = 10000;

    const float maxVolLevel = playbackAudioMaxVolume() / 100.0f;
    playback.volumeLevel = std::clamp(playbackInitialVolume() / 100.0f, 0.0f, maxVolLevel);
    playback.preMuteVolume = playback.volumeLevel;
    playback.muted = playback.volumeLevel == 0.0f;
    playback.brightnessLevel = 1.0f;

    DebugInfo debug{};

    setState(debug, "STARTING");

    const AppletType appletType = appletGetAppletType();

    const bool appletMode =
        (appletType != AppletType_Application);

    const MpvConfig mpvConfig =
        getMpvConfig(appletMode);

    initializeMpvDebugInfo(
        debug,
        appletMode,
        mpvConfig
    );

    bool backToMenu = false;
    bool backToBrowser = false;
    bool mpvUsbMode = false;
    FILE* mpvDiagnosticLog = nullptr;
    std::string queuedVideoPath;

    while (appletMainLoop() && !backToMenu) {
        std::string videoPath;

        if (!queuedVideoPath.empty()) {
            videoPath = std::move(queuedVideoPath);
            queuedVideoPath.clear();
        } else if (!selectVideoFile(renderer, pad, videoPath)) {
            break;
        }

        // Guardar solo el nombre del archivo para la pestaña de info.
        {
            std::string fileName = videoPath;
            const size_t slash = fileName.find_last_of("/\\");
            if (slash != std::string::npos)
                fileName = fileName.substr(slash + 1);

            snprintf(
                debug.fileName,
                sizeof(debug.fileName),
                "%s",
                fileName.c_str()
            );
        }

        debug.fileSize = 0;

        copyDebugString(
            debug.mpvLastError,
            sizeof(debug.mpvLastError),
            "Nothing"
        );

        debug.mpvHwdec[0] = '\0';

        copyDebugString(
            debug.mpvHwdec,
            sizeof(debug.mpvHwdec),
            "Pending"
        );

        debug.mpvCodec[0] = '\0';

        copyDebugString(
            debug.mpvCodec,
            sizeof(debug.mpvCodec),
            "Unknown"
        );

        copyDebugString(
            debug.mpvFileFormat,
            sizeof(debug.mpvFileFormat),
            "Unknown"
        );

        debug.mpvWidth = 0;
        debug.mpvHeight = 0;
        debug.mpvFps = 0.0f;
        debug.mpvInfoAvailable = false;

        clearSubtitleDisplay();

        SDL_Log("XPLAYER MPV: requesting file: %s", videoPath.c_str());

        const bool isUsbPath = videoPath.rfind("ums", 0) == 0;
        bool usbDisconnectedDuringPlayback = false;

        if (!mpvResources.mpv || mpvUsbMode != isUsbPath) {
            if (mpvResources.mpv) {
                resetMpvAspectRatioCache();
                cleanupMpvPlayerResources(mpvResources);
                p.mpv = nullptr;
            }

            if (!initializeMpvPlayerResources(
                    mpvResources,
                    renderer,
                    debug,
                    mpvConfig,
                    isUsbPath,
                    appletMode,
                    static_cast<int>(appletType)
                )) {
                cleanupPlayerStatusServices();
                return -1;
            }

            mpvUsbMode = isUsbPath;
            p.mpv = mpvResources.mpv;
        }

        beginMpvDiagnosticLog(
            mpvDiagnosticLog,
            debug,
            mpvConfig
        );

        // File-local options revert automatically when libmpv unloads the file.
        const bool isSambaPath = videoPath.rfind("smb://", 0) == 0;

        std::string demuxOptions = isUsbPath
            ? "cache=no,demuxer-readahead-secs=0,"
              "demuxer-max-bytes=2097152,demuxer-max-back-bytes=524288"
            : isSambaPath
                ? "cache=yes,demuxer-readahead-secs=2.0,"
                  "demuxer-max-bytes=16M,demuxer-max-back-bytes=8M"
                : std::string("cache=") + mpvConfig.cache +
                  ",demuxer-readahead-secs=" + mpvConfig.demuxerReadahead +
                  ",demuxer-max-bytes=" + mpvConfig.demuxerMaxBytes +
                  ",demuxer-max-back-bytes=" + mpvConfig.demuxerMaxBackBytes;


        auto reportFailure = [&](const std::string& message) {
            if (isUsbPath && !isUsbPathConnected(videoPath)) {
                usbDisconnectedDuringPlayback = true;
                notifyUsbDriveDisconnected();
            } else {
                browserSession().playbackError = message;
            }
            playback.running = false;
            backToBrowser = true;
        };
        mpv_set_property_string(p.mpv, "pause", "no");

        const char* loadCommand[] = {
            "loadfile",
            videoPath.c_str(),
            "replace",
            "0",
            demuxOptions.c_str(),
            nullptr
        };

        const int loadResult =
            mpv_command(mpvResources.mpv, loadCommand);

        if (loadResult < 0) {
            setMpvDebugErrorCode(debug, loadResult);

            SDL_Log(
                "XPLAYER MPV: loadfile command failed: %s (%d)",
                mpv_error_string(loadResult),
                loadResult
            );

            reportFailure(std::string("Cannot open file: ") + mpv_error_string(loadResult));
            if (usbDisconnectedDuringPlayback) {
                if (!stopPlayback(p.mpv))
                    SDL_Log("XPLAYER: could not stop MPV after USB load failure");
                p.mpv = nullptr;
                resetMpvAspectRatioCache();
                cleanupMpvPlayerResources(mpvResources);
            }
            closeMpvDiagnosticLog(mpvDiagnosticLog);
            continue;
        }

        SDL_Log(
            "XPLAYER MPV: loadfile command accepted, waiting for START_FILE / FILE_LOADED"
        );

        if (SDL_GL_MakeCurrent(
                mpvResources.window,
                mpvResources.glContext
            ) != 0) {
            SDL_Log(
                "XPLAYER: failed to reactivate OpenGL after selecting the file: %s",
                SDL_GetError()
            );
            break;
        }

        resetPlayerInput(playback);
        applyMpvUserSettings(p, playback, true);
        resetTrackSelector();

        debug.displayMode = 0;
        debug.visible = false;
        debug.activeTab = 0;
        debug.selectedTrackIndex = 0;

        p.durationSeconds = 0.0;

        p.audioTracks.clear();
        p.subtitleTracks.clear();

        p.selectedAudioTrack = -1;
        p.selectedSubtitleTrack = -1;
        p.audioIndex = -1;

        backToBrowser = false;

        bool metadataLoaded = false;
        bool startFileReceived = false;

        const Uint32 loadAttemptStartTick = SDL_GetTicks();

        Uint32 lastPositionUpdate = 0;
        Uint32 lastMpvDebugUpdate = 0;
        Uint32 lastSubtitleUpdate = 0;
        Uint32 lastUsbCheck = 0;

        setState(debug, "PLAYING");

        bool mediaPlaybackStateEnabled = false;
        bool completedNormally = false;
        Uint32 lastResumeSaveTick = SDL_GetTicks();

        const Result mediaPlaybackStartResult =
            appletSetMediaPlaybackState(true);

        if (R_SUCCEEDED(mediaPlaybackStartResult)) {
            mediaPlaybackStateEnabled = true;
        } else {
            SDL_Log(
                "XPLAYER: failed to enable media playback state: 0x%08X",
                static_cast<unsigned int>(mediaPlaybackStartResult)
            );
        }

        while (playback.running &&
               !backToMenu &&
               !backToBrowser &&
               appletMainLoop()) {

            for (;;) {
                mpv_event* event =
                    mpv_wait_event(mpvResources.mpv, 0.0);

                if (!event ||
                    event->event_id == MPV_EVENT_NONE) {
                    break;
                }

                if (event->event_id == MPV_EVENT_LOG_MESSAGE) {
                    writeMpvDiagnosticLog(
                        mpvDiagnosticLog,
                        static_cast<const mpv_event_log_message*>(
                            event->data
                        )
                    );

                } else if (event->event_id == MPV_EVENT_START_FILE) {
                    startFileReceived = true;

                    SDL_Log(
                        "XPLAYER MPV: START_FILE received. Opening: %s",
                        videoPath.c_str()
                    );

                } else if (event->event_id == MPV_EVENT_FILE_LOADED) {
                    metadataLoaded = true;

                    if (appletMode) {
                        mpv_set_option_string(mpvResources.mpv, "vd-lavc-threads", "1");
                        mpv_set_property_string(mpvResources.mpv, "framedrop", "vo");
                    }

                    SDL_Log(
                        "XPLAYER MPV: FILE_LOADED received. File opened successfully."
                    );

                    refreshMpvMetadata(
                        p,
                        mpvResources.mpv
                    );

                    updateMpvDebugInfo(
                        mpvResources.mpv,
                        debug
                    );

                    writeMpvDiagnosticVideoInfo(
                        mpvDiagnosticLog,
                        debug
                    );

                    logMpvVideoInfo(
                        mpvResources.mpv,
                        appletMode
                    );

                    const int audio = initialAudioStream(p);
                    if (audio >= 0 &&
                        !switchAudioTrack(p, audio, playback, debug)) {
                        SDL_Log("XPLAYER AUDIO: failed to select preferred language track");
                    }

                    const int subtitle = initialSubtitleStream(p);
                    switchSubtitleTrack(p, subtitle, debug);
                    applyMpvUserSettings(p, playback, true);

                    clearSubtitleDisplay();

                    playback.timelineOffsetSec = 0.0;
                    playback.resumePromptActive = false;
                    playback.resumePromptPath.clear();

                    if (playbackResumeEnabled()) {
                        double savedPosition = 0.0;
                        bool hasSavedPosition = false;
                        if (!loadPlaybackResumePosition(
                                videoPath, savedPosition, hasSavedPosition)) {
                            SDL_Log("XPLAYER: failed to load resume point");
                        } else if (hasSavedPosition) {
                            if (savedPosition > 5.0 &&
                                p.durationSeconds > 0.0 &&
                                savedPosition < p.durationSeconds - 5.0) {
                                playback.resumePromptActive = true;
                                playback.resumePromptChoiceResume = true;
                                playback.resumePromptPositionSeconds = savedPosition;
                                playback.resumePromptPath = videoPath;
                                setPlaybackPaused(p, playback, true);
                            } else if (savedPosition <= 5.0 ||
                                       (p.durationSeconds > 0.0 &&
                                        savedPosition >= p.durationSeconds - 5.0)) {
                                if (!clearPlaybackResumePosition(videoPath))
                                    SDL_Log("XPLAYER: failed to clear stale resume point");
                            }
                        }
                    }

                    lastPositionUpdate = 0;
                    lastMpvDebugUpdate = 0;
                    lastSubtitleUpdate = 0;

                } else if (
                    event->event_id == MPV_EVENT_VIDEO_RECONFIG) {

                    updateMpvDebugInfo(
                        mpvResources.mpv,
                        debug
                    );

                } else if (
                    event->event_id == MPV_EVENT_END_FILE) {

                    mpv_event_end_file* end =
                        static_cast<mpv_event_end_file*>(
                            event->data
                        );

                    logMpvEndFileEvent(end);

                    if (end &&
                        end->reason == MPV_END_FILE_REASON_EOF) {

                        completedNormally = true;
                        if (playbackResumeEnabled() &&
                            !clearPlaybackResumePosition(videoPath))
                            SDL_Log("XPLAYER: failed to clear resume point at end of video");

                        const int endAction = playbackEndAction();
                        switch (endAction) {
                            case XPlayerEndActionNextVideo:
                                getNextQueuedVideoPath(videoPath, queuedVideoPath);
                                break;
                            case XPlayerEndActionRepeatVideo:
                                queuedVideoPath = videoPath;
                                break;
                            case XPlayerEndActionPauseAtEnd:
                                setPlaybackPaused(p, playback, true);
                                break;
                            case XPlayerEndActionReturnBrowser:
                            default:
                                break;
                        }

                        if (endAction != XPlayerEndActionPauseAtEnd) {
                            backToBrowser = true;
                            playback.running = false;
                        }
                    }

                    clearSubtitleDisplay();

                    if (end && end->reason == MPV_END_FILE_REASON_ERROR) {

                        setMpvDebugErrorCode(
                            debug,
                            end->error
                        );

                        SDL_Log(
                            "XPLAYER MPV: file opening/playback error: %s (%d)",
                            mpv_error_string(end->error),
                            end->error
                        );

                        reportFailure(std::string("Playback failed: ") + mpv_error_string(end->error));
                        break;
                    }
                }
            }

            if (backToBrowser || !playback.running)
                break;

            const Uint32 loopTick = SDL_GetTicks();

            if (isUsbPath &&
                (lastUsbCheck == 0 ||
                 loopTick - lastUsbCheck >= 250)) {

                lastUsbCheck = loopTick;

                if (!isUsbPathConnected(videoPath)) {
                    usbDisconnectedDuringPlayback = true;
                    notifyUsbDriveDisconnected();
                    backToBrowser = true;
                    playback.running = false;
                    break;
                }
            }

            if (!metadataLoaded &&
                loopTick - loadAttemptStartTick >= MPV_OPEN_TIMEOUT_MS) {

                const char* timeoutMessage =
                    startFileReceived
                        ? "MPV timeout: START_FILE received but FILE_LOADED not received after 15 seconds"
                        : "MPV timeout: START_FILE not received after 15 seconds";

                copyDebugString(
                    debug.mpvLastError,
                    sizeof(debug.mpvLastError),
                    timeoutMessage
                );

                SDL_Log(
                    "XPLAYER MPV: OPEN TIMEOUT after %u ms",
                    static_cast<unsigned int>(
                        loopTick - loadAttemptStartTick
                    )
                );

                SDL_Log(
                    "XPLAYER MPV: START_FILE received: %s",
                    startFileReceived ? "YES" : "NO"
                );

                SDL_Log(
                    "XPLAYER MPV: FILE_LOADED received: NO"
                );
                reportFailure("Opening timed out after 15 seconds");
                break;
            }

            if (metadataLoaded &&
                (lastPositionUpdate == 0 ||
                 loopTick - lastPositionUpdate >= 33)) {

                updatePlaybackPosition(
                    p,
                    playback,
                    mpvResources.mpv
                );

                lastPositionUpdate = loopTick;
            }

            if (playbackResumeEnabled() && metadataLoaded &&
                !playback.resumePromptActive &&
                !playback.paused &&
                loopTick - lastResumeSaveTick >= 5000) {
                if (playback.timelineOffsetSec >= 1.0 &&
                    (p.durationSeconds <= 0.0 ||
                     playback.timelineOffsetSec < p.durationSeconds - 5.0)) {
                    if (!savePlaybackResumePosition(
                            videoPath, playback.timelineOffsetSec)) {
                        SDL_Log("XPLAYER: failed to save resume point");
                    }
                } else if (p.durationSeconds > 0.0 &&
                           playback.timelineOffsetSec >= p.durationSeconds - 5.0) {
                    if (!clearPlaybackResumePosition(videoPath))
                        SDL_Log("XPLAYER: failed to clear near-complete resume point");
                }
                lastResumeSaveTick = loopTick;
            }

            if (metadataLoaded && gEnableDebugOverlay && debug.displayMode != 0 &&
                (lastMpvDebugUpdate == 0 ||
                 loopTick - lastMpvDebugUpdate >= 500)) {

                updateMpvDebugInfo(
                    mpvResources.mpv,
                    debug
                );

                lastMpvDebugUpdate = loopTick;
            }

            if (metadataLoaded && gEnableDebugOverlay && debug.displayMode != 0 &&
                (lastSubtitleUpdate == 0 ||
                 loopTick - lastSubtitleUpdate >= 100)) {

                updateSubtitleDisplay(mpvResources.mpv);

                lastSubtitleUpdate = loopTick;
            }

            processPlayerInput(
                p,
                playback,
                debug,
                pad,
                backToMenu,
                backToBrowser
            );

            if (!gEnableDebugOverlay) {
                debug.displayMode = 0;
                debug.visible = false;
            }

            if (!playback.running ||
                backToMenu ||
                backToBrowser) {
                break;
            }

            applyMpvAudioVolume(p.mpv, playback);
            applyMpvAspectRatio(p.mpv);
            applyMpvSubtitleDisplaySettings(p.mpv);
            applyMpvVideoRotation(p.mpv);

            mpv_render_context_update(
                mpvResources.mpvGl
            );

            if (!renderPlayerState(p, debug, playback, pad, mpvResources.mpvGl)) {
                reportFailure("Could not render video");
                break;
            }

            if (playback.paused || !metadataLoaded)
                SDL_Delay(5);
        }

        closeMpvDiagnosticLog(mpvDiagnosticLog);

        if (mediaPlaybackStateEnabled) {
            const Result mediaPlaybackStopResult =
                appletSetMediaPlaybackState(false);

            if (R_FAILED(mediaPlaybackStopResult)) {
                SDL_Log(
                    "XPLAYER: failed to disable media playback state: 0x%08X",
                    static_cast<unsigned int>(mediaPlaybackStopResult)
                );
            }
        }

        resetTrackSelector();

        clearSubtitleDisplay();

        if (playbackResumeEnabled() && metadataLoaded && !completedNormally &&
            !usbDisconnectedDuringPlayback && !playback.resumePromptActive) {
            updatePlaybackPosition(p, playback, mpvResources.mpv);
            if (playback.timelineOffsetSec >= 1.0 &&
                (p.durationSeconds <= 0.0 ||
                 playback.timelineOffsetSec < p.durationSeconds - 5.0)) {
                if (!savePlaybackResumePosition(
                        videoPath, playback.timelineOffsetSec)) {
                    SDL_Log("XPLAYER: failed to save resume point on exit");
                }
            } else if (p.durationSeconds > 0.0 &&
                       playback.timelineOffsetSec >= p.durationSeconds - 5.0) {
                if (!clearPlaybackResumePosition(videoPath))
                    SDL_Log("XPLAYER: failed to clear near-complete resume point on exit");
            }
        }

        if (usbDisconnectedDuringPlayback) {
            SDL_Log("XPLAYER: USB disconnected during playback, stopping MPV before releasing the playback context");

            if (p.mpv && !stopPlayback(p.mpv))
                SDL_Log("XPLAYER: MPV did not confirm stop after USB disconnect");

            if (mpvResources.window && mpvResources.glContext)
                SDL_GL_MakeCurrent(mpvResources.window, mpvResources.glContext);

            p.mpv = nullptr;
            resetMpvAspectRatioCache();
            cleanupMpvPlayerResources(mpvResources);

            if (!backToMenu)
                SDL_Delay(25);
        } else {
            mpv_set_property_string(p.mpv, "pause", "yes");
        }

        if (!usbDisconnectedDuringPlayback && p.mpv && !stopPlayback(p.mpv)) {
            SDL_Log("XPLAYER: stop not confirmed, resetting the playback context");
            p.mpv = nullptr;
            resetMpvAspectRatioCache();
            if (!backToBrowser || backToMenu ||
                !resetMpvPlayerResources(mpvResources, renderer, debug, mpvConfig,
                                         isUsbPath,
                                         appletMode, static_cast<int>(appletType)))
                break;
            p.mpv = mpvResources.mpv;
        }

        if (backToBrowser &&
            !backToMenu &&
            appletMainLoop()) {
            playback.running = true;
            continue;
        }

        break;
    }

    setState(debug, "STOPPING");

    resetTrackSelector();

    clearSubtitleDisplay();

    resetMpvAspectRatioCache();
    cleanupMpvPlayerResources(mpvResources);
    cleanupPlayerStatusServices();

    return 0;
}