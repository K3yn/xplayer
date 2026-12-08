
#include "MediaPlayer.h"
#include "RomfsIO.h"
#include "DebugOverlay.h"
#include "FileBrowser.h"
#include "PadControls.h"
#include "Subtitles.h"
#include "Audio.h"
#include "PlayerUI.h"
#include "MpvCore.h"
#include "MpvPlayerCore.h"
#include "MpvStateSync.h"
#include "PlayerInput.h"
#include "TrackSelector.h"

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


// ------------------------------------------------------------
// API DE CONTROL
// ------------------------------------------------------------

double currentPlaybackSeconds(const PlaybackState& playback) {
    return playback.timelineOffsetSec;
}

void setPlaybackPaused(
    PlayerResources& /*p*/,
    PlaybackState& playback,
    bool paused
) {
    playback.barVisible = true;
    playback.barLastInteractionTime = SDL_GetTicks();

    if (!getActiveMpvHandle() || playback.paused == paused) {
        playback.paused = paused;
        return;
    }

    int value = paused ? 1 : 0;

    if (mpv_set_property(
            getActiveMpvHandle(),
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
    if (!getActiveMpvHandle() || p.durationSeconds <= 0.0)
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

    if (mpv_command(getActiveMpvHandle(), command) >= 0) {
        playback.timelineOffsetSec = targetSec;
        playback.barVisible = true;
        playback.barLastInteractionTime = SDL_GetTicks();
    }
}

void cyclePlaybackSpeed(PlaybackState& playback) {
    if (playback.playbackSpeed == 0.5f)
        playback.playbackSpeed = 1.0f;
    else if (playback.playbackSpeed == 1.0f)
        playback.playbackSpeed = 1.25f;
    else if (playback.playbackSpeed == 1.25f)
        playback.playbackSpeed = 1.5f;
    else if (playback.playbackSpeed == 1.5f)
        playback.playbackSpeed = 2.0f;
    else
        playback.playbackSpeed = 0.5f;

    if (getActiveMpvHandle()) {
        double speed = playback.playbackSpeed;

        mpv_set_property(
            getActiveMpvHandle(),
            "speed",
            MPV_FORMAT_DOUBLE,
            &speed
        );
    }

    char message[48];

    snprintf(
        message,
        sizeof(message),
        "Velocidad: %.2fx",
        playback.playbackSpeed
    );

    playback.trackNotificationText = message;
    playback.trackNotificationTimer = SDL_GetTicks();
}

// ------------------------------------------------------------
// CAMBIO DE PISTAS
// ------------------------------------------------------------

// El selector solicita el cambio a estas funciones.
// La operación real de audio está implementada en Audio.cpp.
bool switchAudioTrack(
    PlayerResources& p,
    int streamIndex,
    PlaybackState& /*playback*/,
    DebugInfo& debug
) {
    return switchMpvAudioTrack(
        p,
        getActiveMpvHandle(),
        streamIndex,
        debug
    );
}

bool switchSubtitleTrack(
    PlayerResources& p,
    int streamIndex,
    DebugInfo& debug
) {
    if (!getActiveMpvHandle())
        return false;

    int result = 0;

    if (streamIndex < 0) {
        result = mpv_set_property_string(
            getActiveMpvHandle(),
            "sid",
            "no"
        );
    } else {
        int64_t id = streamIndex;

        result = mpv_set_property(
            getActiveMpvHandle(),
            "sid",
            MPV_FORMAT_INT64,
            &id
        );
    }

    if (result < 0) {
        setError(debug, "No se pudo cambiar la pista de subtitulos");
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
	//bool appletMode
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

    // Limpiar el framebuffer.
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

    // Renderizar el fotograma de MPV mediante OpenGL.
    mpv_opengl_fbo fbo{};
    fbo.fbo = 0;
	
	//Codigo sin prevencion
    fbo.w = outputW;
    fbo.h = outputH;
	
	// En modo Applet limitamos las dimensiones del renderizado de MPV.
    //fbo.w = appletMode ? std::min(outputW, 1280) : outputW;
    //fbo.h = appletMode ? std::min(outputH, 720) : outputH;

    int flipY = 1;

    mpv_render_param renderParams[] = {
        { MPV_RENDER_PARAM_OPENGL_FBO, &fbo },
        { MPV_RENDER_PARAM_FLIP_Y, &flipY },
        { MPV_RENDER_PARAM_INVALID, nullptr }
    };

    if (mpvGl) {
        mpv_render_context_render(mpvGl, renderParams);

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }

#if SDL_VERSION_ATLEAST(2, 0, 10)
    SDL_RenderFlush(p.renderer);
#endif

    // Toda la interfaz visual se dibuja desde PlayerUI.cpp.
    if (!renderPlayerUI(p, debug, playback, outputW, outputH))
        return false;

    // Notificar a MPV que el framebuffer ya se ha presentado.
    if (mpvGl)
        mpv_render_context_report_swap(mpvGl);

    return true;
}

// ------------------------------------------------------------
// ENTRADA SDL TÁCTIL + MANDO
// ------------------------------------------------------------

// El volumen se delega a Audio.cpp.
// La velocidad de reproducción permanece aquí.
static void applyMpvUserSettings(
    const PlaybackState& playback
) {
    if (!getActiveMpvHandle())
        return;

    applyMpvAudioVolume(getActiveMpvHandle(), playback);

    static double previousSpeed = -1.0;

    double speedValue = std::max(
        0.1,
        static_cast<double>(playback.playbackSpeed)
    );

    if (std::fabs(speedValue - previousSpeed) > 0.001) {
        void* speedData = static_cast<void*>(&speedValue);

        mpv_set_property(
            getActiveMpvHandle(),
            "speed",
            MPV_FORMAT_DOUBLE,
            speedData
        );

        previousSpeed = speedValue;
    }
}

// ------------------------------------------------------------
// PUNTO DE ENTRADA DEL REPRODUCTOR
// ------------------------------------------------------------

int runPlayer(SDL_Renderer* renderer, PadState& pad) {
    if (!renderer)
        return -1;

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

    playback.volumeLevel = 1.0f;
    playback.brightnessLevel = 1.0f;

    DebugInfo debug{};

    setState(debug, "STARTING");

    // Detectar modo de ejecución.
    const AppletType appletType = appletGetAppletType();

    const bool appletMode =
        (appletType != AppletType_Application);

    const MpvConfig mpvConfig =
        getMpvConfig(appletMode);

    // Inicializar diagnóstico.
    initializeMpvDebugInfo(
        debug,
        appletMode,
        mpvConfig
    );

    // Inicialización y ciclo de vida de MPV delegados a MpvPlayerCore.
    if (!initializeMpvPlayerResources(
            mpvResources,
            renderer,
            debug,
            mpvConfig,
            appletMode,
            static_cast<int>(appletType)
        )) {
        return -1;
    }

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

        // El tamaño lo consulta MPV en cuanto termina de cargar el archivo.
        debug.fileSize = 0;

        // Reiniciar diagnóstico para el nuevo vídeo.
        copyDebugString(
            debug.mpvLastError,
            sizeof(debug.mpvLastError),
            "NINGUNO"
        );

        debug.mpvHwdec[0] = '\0';

        copyDebugString(
            debug.mpvHwdec,
            sizeof(debug.mpvHwdec),
            "PENDIENTE"
        );

        debug.mpvCodec[0] = '\0';

        copyDebugString(
            debug.mpvCodec,
            sizeof(debug.mpvCodec),
            "UNKNOWN"
        );

        copyDebugString(
            debug.mpvFileFormat,
            sizeof(debug.mpvFileFormat),
            "UNKNOWN"
        );

        debug.mpvWidth = 0;
        debug.mpvHeight = 0;
        debug.mpvFps = 0.0f;
        debug.mpvInfoAvailable = false;

        // Limpiar el texto del subtítulo del vídeo anterior.
        clearSubtitleDisplay();

        const char* loadCommand[] = {
            "loadfile",
            videoPath.c_str(),
            nullptr
        };

        const int loadResult =
            mpv_command(mpvResources.mpv, loadCommand);

        if (loadResult < 0) {
            setMpvDebugErrorCode(debug, loadResult);

            SDL_Log(
                "XPLAYER: MPV no pudo abrir el archivo: %s",
                mpv_error_string(loadResult)
            );

            break;
        }

        if (SDL_GL_MakeCurrent(
                mpvResources.window,
                mpvResources.glContext
            ) != 0) {
            SDL_Log(
                "XPLAYER: no se pudo reactivar OpenGL despues de seleccionar el archivo: %s",
                SDL_GetError()
            );
            break;
        }

        playback.running = true;
        playback.paused = false;
        playback.timelineOffsetSec = 0.0;

        playback.barVisible = false;
        playback.lockIconVisible = false;
        playback.screenLocked = false;

        playback.barLastInteractionTime = 0;
        playback.lockIconLastInteractionTime = 0;
        playback.lockIconHideDelay = 10000;

        playback.trackNotificationText.clear();

        // Reiniciar selector de pistas.
        resetTrackSelector();

        // Reiniciar modo de depuración.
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

        Uint32 lastPositionUpdate = 0;
        Uint32 lastMpvDebugUpdate = 0;
        Uint32 lastSubtitleUpdate = 0;

        setState(debug, "PLAYING");

        // Informar a Horizon OS de que XPLAYER esta reproduciendo contenido.
        // Esto evita el atenuado de pantalla y la suspension automatica.
        bool mediaPlaybackStateEnabled = false;
        const Result mediaPlaybackStartResult =
            appletSetMediaPlaybackState(true);

        if (R_SUCCEEDED(mediaPlaybackStartResult)) {
            mediaPlaybackStateEnabled = true;
        } else {
            SDL_Log(
                "XPLAYER: no se pudo activar el estado de reproduccion multimedia: 0x%08X",
                static_cast<unsigned int>(mediaPlaybackStartResult)
            );
        }

        while (playback.running &&
               !backToMenu &&
               !backToBrowser &&
               appletMainLoop()) {

            // Procesar eventos MPV.
            for (;;) {
                mpv_event* event =
                    mpv_wait_event(mpvResources.mpv, 0.0);

                if (!event ||
                    event->event_id == MPV_EVENT_NONE) {
                    break;
                }

                if (event->event_id == MPV_EVENT_FILE_LOADED) {
                    metadataLoaded = true;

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

                    mpv_set_property_string(
                        mpvResources.mpv,
                        "sid",
                        "no"
                    );

                    p.selectedSubtitleTrack = -1;

                    // El vídeo empieza sin subtítulos seleccionados.
                    clearSubtitleDisplay();

                    playback.timelineOffsetSec = 0.0;

                    lastPositionUpdate = 0;
                    lastMpvDebugUpdate = 0;
                    lastSubtitleUpdate = 0;

                } else if (
                    event->event_id == MPV_EVENT_VIDEO_RECONFIG) {

                    // En este momento MPV puede disponer ya
                    // de información real del decodificador.
                    updateMpvDebugInfo(
                        mpvResources.mpv,
                        debug
                    );

                } else if (
                    event->event_id == MPV_EVENT_END_FILE) {

                    playback.paused = true;

                    // No conservar el último subtítulo al terminar.
                    clearSubtitleDisplay();

                    mpv_event_end_file* end =
                        static_cast<mpv_event_end_file*>(
                            event->data
                        );

                    if (end &&
                        end->reason == MPV_END_FILE_REASON_ERROR &&
                        end->error < 0) {
                        setMpvDebugErrorCode(
                            debug,
                            end->error
                        );
                    }
                }
            }

            const Uint32 loopTick = SDL_GetTicks();

            // Actualizar posición.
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

            // Actualizar diagnóstico MPV cada 500 ms.
            if (metadataLoaded &&
                (lastMpvDebugUpdate == 0 ||
                 loopTick - lastMpvDebugUpdate >= 500)) {

                updateMpvDebugInfo(
                    mpvResources.mpv,
                    debug
                );

                lastMpvDebugUpdate = loopTick;
            }

            // Consultar el texto del subtítulo visible cada 100 ms.
            // La decodificación, sincronización y renderizado
            // siguen siendo responsabilidad exclusiva de MPV.
            if (metadataLoaded &&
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

            if (!playback.running ||
                backToMenu ||
                backToBrowser) {
                break;
            }

            applyMpvUserSettings(playback);

            mpv_render_context_update(
                mpvResources.mpvGl
            );

            renderPlayerState(
                p,
                debug,
                playback,
                pad,
                mpvResources.mpvGl
            );

            if (playback.paused || !metadataLoaded)
                SDL_Delay(5);
        }

        // Restaurar el comportamiento normal del sistema al salir del video.
        if (mediaPlaybackStateEnabled) {
            const Result mediaPlaybackStopResult =
                appletSetMediaPlaybackState(false);

            if (R_FAILED(mediaPlaybackStopResult)) {
                SDL_Log(
                    "XPLAYER: no se pudo desactivar el estado de reproduccion multimedia: 0x%08X",
                    static_cast<unsigned int>(mediaPlaybackStopResult)
                );
            }
        }

        // Cerrar y reiniciar el selector de pistas.
        resetTrackSelector();

        // Limpiar el texto antes de detener el vídeo.
        clearSubtitleDisplay();

        const char* stopCommand[] = {
            "stop",
            nullptr
        };

        mpv_command(mpvResources.mpv, stopCommand);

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

    return 0;
}
