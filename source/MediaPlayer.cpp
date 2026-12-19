#include "MediaPlayer.h"
#include "RomfsIO.h"
#include "DebugOverlay.h"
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

#include <switch.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengles2.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <algorithm>
#include <cmath>
#include <vector>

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

#if SDL_VERSION_ATLEAST(2, 0, 10)
    SDL_RenderFlush(p.renderer);
#endif

    if (!gEnableDebugOverlay) {
        debug.displayMode = 0;
        debug.visible = false;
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

static void applyMpvUserSettings(
    PlayerResources& p,
    const PlaybackState& playback
) {
    if (!p.mpv)
        return;

    applyMpvAudioVolume(p.mpv, playback);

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

    playback.volumeLevel = playbackInitialVolume() / 100.0f;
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

    if (!initializeMpvPlayerResources(
            mpvResources,
            renderer,
            debug,
            mpvConfig,
            appletMode,
            static_cast<int>(appletType)
        )) {
        cleanupPlayerStatusServices();
        return -1;
    }

    p.mpv = mpvResources.mpv;

    bool backToMenu = false;
    bool backToBrowser = false;

    while (appletMainLoop() && !backToMenu) {
        std::string videoPath;

        if (!selectVideoFile(renderer, pad, videoPath))
            break;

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
        // File-local options revert automatically when libmpv unloads the file.
        const bool isSambaPath = videoPath.rfind("smb://", 0) == 0;

        std::string demuxOptions = isUsbPath
            ? "cache=no,demuxer-thread=no,demuxer-readahead-secs=0,"
              "demuxer-max-bytes=2097152,demuxer-max-back-bytes=524288"
            : isSambaPath
                ? "cache=yes,demuxer-thread=yes,demuxer-readahead-secs=2.0,"
                  "demuxer-max-bytes=16M,demuxer-max-back-bytes=8M"
                : std::string("cache=") + mpvConfig.cache +
                  ",demuxer-thread=yes,demuxer-readahead-secs=" + mpvConfig.demuxerReadahead +
                  ",demuxer-max-bytes=" + mpvConfig.demuxerMaxBytes +
                  ",demuxer-max-back-bytes=" + mpvConfig.demuxerMaxBackBytes;


        auto reportFailure = [&](const std::string& message) {
            if (isUsbPath && !isUsbPathConnected(videoPath))
                notifyUsbDriveDisconnected();
            else
                browserSession().playbackError = message;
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
        applyMpvUserSettings(p, playback);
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
        bool usbDisconnectedDuringPlayback = false;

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

                if (event->event_id == MPV_EVENT_START_FILE) {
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

                    logMpvVideoInfo(
                        mpvResources.mpv,
                        appletMode
                    );

                    const int subtitle = playbackFirstSubtitle() && !p.subtitleTracks.empty()
                        ? p.subtitleTracks.front().streamIndex : -1;
                    switchSubtitleTrack(p, subtitle, debug);
                    applyMpvUserSettings(p, playback);

                    clearSubtitleDisplay();

                    playback.timelineOffsetSec = 0.0;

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

                        backToBrowser = true;
                        playback.running = false;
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
                    mpv_set_property_string(p.mpv, "pause", "yes");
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

        if (usbDisconnectedDuringPlayback) {
            SDL_Log("XPLAYER: USB disconnected during playback, discarding the playback context immediately");

            if (p.mpv)
                mpv_set_property_string(p.mpv, "pause", "yes");

            if (mpvResources.window && mpvResources.glContext)
                SDL_GL_MakeCurrent(mpvResources.window, mpvResources.glContext);

            p.mpv = nullptr;
            cleanupMpvPlayerResources(mpvResources);

            if (!backToMenu)
                SDL_Delay(25);
        } else {
            mpv_set_property_string(p.mpv, "pause", "yes");
        }

        if (!usbDisconnectedDuringPlayback && p.mpv && !stopPlayback(p.mpv)) {
            SDL_Log("XPLAYER: stop not confirmed, resetting the playback context");
            p.mpv = nullptr;
            if (!backToBrowser || backToMenu ||
                !resetMpvPlayerResources(mpvResources, renderer, debug, mpvConfig,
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

    cleanupMpvPlayerResources(mpvResources);
    cleanupPlayerStatusServices();

    return 0;
}