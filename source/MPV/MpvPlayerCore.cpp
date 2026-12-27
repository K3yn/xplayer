#include "MPV/MpvPlayerCore.h"

#include "Audio.h"
#include "Config/PlaybackConfig.h"
#include "DebugSupport.h"
#include "Network/SambaStream.h"
#include "Subtitles.h"

#include <stdio.h>

extern "C" {
#include <mpv/render_gl.h>
}

namespace {

void* get_proc_address(void* /*fnCtx*/, const char* name) {
    return SDL_GL_GetProcAddress(name);
}

void on_update(void* /*ctx*/) {
}

} // namespace

void cleanupMpvPlayerResources(MpvPlayerResources& resources) {
    if (resources.window && resources.glContext)
        SDL_GL_MakeCurrent(resources.window, resources.glContext);

    if (resources.mpvGl)
        mpv_render_context_report_swap(resources.mpvGl);

    if (resources.mpvGl) {
        mpv_render_context_free(resources.mpvGl);
        resources.mpvGl = nullptr;
    }

    if (resources.mpv) {
        mpv_terminate_destroy(resources.mpv);
        resources.mpv = nullptr;
    }

    clearSubtitleDisplay();
}

bool resetMpvPlayerResources(
    MpvPlayerResources& resources,
    SDL_Renderer* renderer,
    DebugInfo& debug,
    const MpvConfig& config,
    bool usbSource,
    bool appletMode,
    int appletType
) {
    cleanupMpvPlayerResources(resources);
    return initializeMpvPlayerResources(
        resources,
        renderer,
        debug,
        config,
        usbSource,
        appletMode,
        appletType
    );
}

bool initializeMpvPlayerResources(
    MpvPlayerResources& resources,
    SDL_Renderer* renderer,
    DebugInfo& debug,
    const MpvConfig& config,
    bool usbSource,
    bool appletMode,
    int appletType
) {
    if (!renderer)
        return false;

    resources.renderer = renderer;
    resources.window = SDL_RenderGetWindow(renderer);
    resources.glContext = SDL_GL_GetCurrentContext();

    if (!resources.window || !resources.glContext) {
        SDL_Log(
            "XPLAYER: no hay ventana/contexto OpenGL activo para libmpv"
        );
        return false;
    }

    if (SDL_GL_MakeCurrent(
            resources.window,
            resources.glContext
        ) != 0) {
        SDL_Log(
            "XPLAYER: no se pudo activar el contexto OpenGL: %s",
            SDL_GetError()
        );
        return false;
    }

    resources.mpv = mpv_create();

    if (!resources.mpv) {
        setMpvDebugError(debug, "mpv_create fallo");
        SDL_Log("XPLAYER: mpv_create fallo");
        return false;
    }

    // Opciones generales. Se conservan los mismos valores y el mismo orden.
    mpv_set_option_string(resources.mpv, "terminal", "no");
    mpv_set_option_string(resources.mpv, "vo", "libmpv");
    const int hwdecResult = mpv_set_option_string(
        resources.mpv,
        "hwdec",
        config.hwdec
    );

    if (hwdecResult < 0) {
        setMpvDebugErrorCode(debug, hwdecResult);
        SDL_Log(
            "XPLAYER: no se pudo configurar hwdec=%s: %s",
            config.hwdec,
            mpv_error_string(hwdecResult)
        );
    }

    mpv_set_option_string(
        resources.mpv,
        "demuxer-thread",
        usbSource || appletMode ? "no" : "yes"
    );
    mpv_set_option_string(
        resources.mpv,
        "cache",
        usbSource ? "no" : config.cache
    );
    mpv_set_option_string(
        resources.mpv,
        "demuxer-max-bytes",
        usbSource ? "2097152" : config.demuxerMaxBytes
    );
    mpv_set_option_string(
        resources.mpv,
        "demuxer-max-back-bytes",
        usbSource ? "524288" : config.demuxerMaxBackBytes
    );
    mpv_set_option_string(
        resources.mpv,
        "demuxer-readahead-secs",
        usbSource ? "0" : config.demuxerReadahead
    );
    mpv_set_option_string(resources.mpv, "sid", "no");
    mpv_set_option_string(resources.mpv, "sub-visibility", "yes");
    mpv_set_option_string(resources.mpv, "sub-ass", "yes");
    {
        char subScale[24];
        char subDelay[24];
        char subPos[24];
        snprintf(subScale, sizeof(subScale), "%.2f",
                 playbackSubtitleSize() / 100.0);
        snprintf(subDelay, sizeof(subDelay), "%.3f",
                 playbackSubtitleDelayMs() / 1000.0);
        snprintf(subPos, sizeof(subPos), "%d", playbackSubtitleMpvPosition());
        mpv_set_option_string(resources.mpv, "sub-scale", subScale);
        mpv_set_option_string(resources.mpv, "sub-delay", subDelay);
        mpv_set_option_string(resources.mpv, "sub-pos", subPos);
    }
    {
        const char* rotation = "0";
        switch (playbackVideoRotation()) {
            case XPlayerVideoRotation90:  rotation = "90";  break;
            case XPlayerVideoRotation180: rotation = "180"; break;
            case XPlayerVideoRotation270: rotation = "270"; break;
            case XPlayerVideoRotationOff:
            default:                      rotation = "0";   break;
        }
        mpv_set_option_string(resources.mpv, "video-rotate", rotation);
    }
    {
        char audioDelay[24];
        snprintf(audioDelay, sizeof(audioDelay), "%.3f", playbackAudioDelayMs() / 1000.0);
        mpv_set_option_string(resources.mpv, "audio-delay", audioDelay);
        char maxVol[24];
        snprintf(maxVol, sizeof(maxVol), "%d", playbackAudioMaxVolume());
        mpv_set_option_string(resources.mpv, "volume-max", maxVol);
        mpv_set_option_string(resources.mpv, "audio-channels",
            playbackAudioChannels() == XPlayerAudioChannelsMono ? "mono" : "stereo");
        if (playbackAudioNormalizationEnabled())
            mpv_set_option_string(resources.mpv, "af", "lavfi=[loudnorm=I=-16:TP=-1.5:LRA=11]");
    }
    mpv_set_option_string(
        resources.mpv,
        "keep-open",
        playbackEndAction() == XPlayerEndActionPauseAtEnd ? "yes" : "no"
    );
    mpv_set_option_string(resources.mpv, "video-sync", config.videoSync);
    mpv_set_option_string(
        resources.mpv,
        "vd-lavc-threads",
        config.decoderThreads
    );
    mpv_set_option_string(resources.mpv, "framedrop", config.framedrop);
    mpv_set_option_string(resources.mpv, "osd-level", "0");

    if (appletMode) {
        // Reduce pressure on the small applet GPU/CPU memory pool.
        const int fboFormatResult = mpv_set_option_string(
            resources.mpv,
            "fbo-format",
            "rgba8"
        );

        if (fboFormatResult < 0) {
            SDL_Log(
                "XPLAYER: no se pudo seleccionar fbo-format=rgba8 para Applet Mode: %s",
                mpv_error_string(fboFormatResult)
            );
        }

        mpv_set_option_string(resources.mpv, "video-latency-hacks", "yes");
        mpv_set_option_string(resources.mpv, "opengl-pbo", "no");
    }

    // Configuración de audio: después de mpv_create() y antes de initialize.
    const int audioConfigResult = configureMpvAudio(resources.mpv);

    if (audioConfigResult < 0) {
        setMpvDebugErrorCode(debug, audioConfigResult);

        SDL_Log(
            "XPLAYER: no se pudo configurar el audio de MPV: %s",
            mpv_error_string(audioConfigResult)
        );

        cleanupMpvPlayerResources(resources);
        return false;
    }

    SDL_Log(
        "XPLAYER MPV: perfil %s (tipo applet=%d, decoder=%s, demux=%s, back=%s, readahead=%ss, framedrop=%s, demuxer-thread=%s)",
        appletMode
            ? "APPLET / MEMORIA REDUCIDA"
            : "APPLICATION / RENDIMIENTO",
        appletType,
        config.decoderThreads,
        config.demuxerMaxBytes,
        config.demuxerMaxBackBytes,
        config.demuxerReadahead,
        config.framedrop,
        usbSource || appletMode ? "no" : "yes"
    );

    const int initializeResult = mpv_initialize(resources.mpv);

    if (initializeResult < 0) {
        setMpvDebugErrorCode(debug, initializeResult);

        SDL_Log(
            "XPLAYER: mpv_initialize fallo: %s",
            mpv_error_string(initializeResult)
        );

        cleanupMpvPlayerResources(resources);
        return false;
    }

    mpv_request_log_messages(resources.mpv, "warn");

    // Los ficheros smb:// se leen con la conexion libsmb2 del navegador.
    registerSambaStream(resources.mpv);

    // Crear el contexto OpenGL de MPV.
    mpv_opengl_init_params glInitParams{};
    glInitParams.get_proc_address = get_proc_address;

    mpv_render_param createParams[] = {
        {
            MPV_RENDER_PARAM_API_TYPE,
            const_cast<char*>(MPV_RENDER_API_TYPE_OPENGL)
        },
        {
            MPV_RENDER_PARAM_OPENGL_INIT_PARAMS,
            &glInitParams
        },
        {
            MPV_RENDER_PARAM_INVALID,
            nullptr
        }
    };

    const int renderCreateResult = mpv_render_context_create(
        &resources.mpvGl,
        resources.mpv,
        createParams
    );

    if (renderCreateResult < 0) {
        setMpvDebugErrorCode(debug, renderCreateResult);

        SDL_Log(
            "XPLAYER: no se pudo crear el contexto de renderizado de MPV: %s",
            mpv_error_string(renderCreateResult)
        );

        cleanupMpvPlayerResources(resources);
        return false;
    }

    mpv_render_context_set_update_callback(
        resources.mpvGl,
        on_update,
        nullptr
    );

    return true;
}
