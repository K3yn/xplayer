#include "MPV/MpvPlayerCore.h"

#include "Audio.h"
#include "DebugOverlay.h"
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
    bool appletMode,
    int appletType
) {
    cleanupMpvPlayerResources(resources);
    return initializeMpvPlayerResources(
        resources,
        renderer,
        debug,
        config,
        appletMode,
        appletType
    );
}

bool initializeMpvPlayerResources(
    MpvPlayerResources& resources,
    SDL_Renderer* renderer,
    DebugInfo& debug,
    const MpvConfig& config,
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
    mpv_set_option_string(resources.mpv, "hwdec", config.hwdec);
    mpv_set_option_string(resources.mpv, "demuxer-thread", "yes");
    mpv_set_option_string(resources.mpv, "cache", config.cache);
    mpv_set_option_string(
        resources.mpv,
        "demuxer-max-bytes",
        config.demuxerMaxBytes
    );
    mpv_set_option_string(
        resources.mpv,
        "demuxer-max-back-bytes",
        config.demuxerMaxBackBytes
    );
    mpv_set_option_string(
        resources.mpv,
        "demuxer-readahead-secs",
        config.demuxerReadahead
    );
    mpv_set_option_string(resources.mpv, "sid", "no");
    mpv_set_option_string(resources.mpv, "sub-visibility", "yes");
    mpv_set_option_string(resources.mpv, "sub-ass", "yes");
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
        mpv_set_option_string(resources.mpv, "vd-lavc-dr", "no");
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
        "XPLAYER MPV: perfil %s (tipo applet=%d, decoder=%s, demux=%s, back=%s, readahead=%ss, framedrop=%s)",
        appletMode
            ? "APPLET / MEMORIA REDUCIDA"
            : "APPLICATION / RENDIMIENTO",
        appletType,
        config.decoderThreads,
        config.demuxerMaxBytes,
        config.demuxerMaxBackBytes,
        config.demuxerReadahead,
        config.framedrop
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
