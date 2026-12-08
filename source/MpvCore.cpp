
#include "MpvCore.h"
#include "DebugOverlay.h"

#include <SDL2/SDL.h>
#include <stdio.h>
#include <cmath>

// ------------------------------------------------------------
// CONFIGURACIÓN DE MPV
// ------------------------------------------------------------

MpvConfig getMpvConfig(bool appletMode) {
    if (appletMode) {
        return { // PERFIL MUY RECORTADO
			 /*"2M",    // demuxerMaxBytes: reducido de 4M a 2M
            "0.2",   // demuxerReadahead: reducido de 0.5 a 0.2 segundos
            "1",     // decoderThreads: 1 hilo (mínimo consumo de CPU/RAM)
            "vo",    // framedrop: prioriza no bloquear el renderizado
            "512K",  // demuxerMaxBackBytes: reducido de 1M a 512K
            "audio", // videoSync
            "auto",  // hwdec
            "no"     // cache*/
           "4M",
            "0.5",
            "1",
            "vo",
            "1M",
            "audio",
            "auto",
            "no"
        };
    }

    return {
        "24M",
        "3.0",
        "4",
        "vo",
        "5M",
        "audio",
        "auto",
        "no"
    };
}

// ------------------------------------------------------------
// DIAGNÓSTICO MPV
// ------------------------------------------------------------

void copyDebugString(char* destination,
                     size_t destinationSize,
                     const char* source) {
    if (!destination || destinationSize == 0)
        return;

    snprintf(destination, destinationSize, "%s",
             source ? source : "NO DISPONIBLE");
}

void setMpvDebugError(DebugInfo& debug, const char* message) {
    copyDebugString(debug.mpvLastError,
                    sizeof(debug.mpvLastError),
                    message ? message : "ERROR DESCONOCIDO");

    SDL_Log("XPLAYER MPV ERROR: %s", debug.mpvLastError);
}

void setMpvDebugErrorCode(DebugInfo& debug, int error) {
    const char* message = mpv_error_string(error);
    setMpvDebugError(debug,
                     message ? message : "ERROR MPV DESCONOCIDO");
}

void initializeMpvDebugInfo(DebugInfo& debug,
                             bool appletMode,
                             const MpvConfig& config) {
    copyDebugString(debug.mpvProfile,
                    sizeof(debug.mpvProfile),
                    appletMode ? "APPLET" : "APPLICATION");

    copyDebugString(debug.mpvHwdec,
                    sizeof(debug.mpvHwdec),
                    "PENDIENTE");

    copyDebugString(debug.mpvCodec,
                    sizeof(debug.mpvCodec),
                    "UNKNOWN");

    copyDebugString(debug.mpvFileFormat,
                    sizeof(debug.mpvFileFormat),
                    "UNKNOWN");

    copyDebugString(debug.mpvDecoderThreads,
                    sizeof(debug.mpvDecoderThreads),
                    config.decoderThreads);

    copyDebugString(debug.mpvDemuxerMaxBytes,
                    sizeof(debug.mpvDemuxerMaxBytes),
                    config.demuxerMaxBytes);

    copyDebugString(debug.mpvDemuxerMaxBackBytes,
                    sizeof(debug.mpvDemuxerMaxBackBytes),
                    config.demuxerMaxBackBytes);

    copyDebugString(debug.mpvReadahead,
                    sizeof(debug.mpvReadahead),
                    config.demuxerReadahead);

    copyDebugString(debug.mpvFramedrop,
                    sizeof(debug.mpvFramedrop),
                    config.framedrop);

    copyDebugString(debug.mpvLastError,
                    sizeof(debug.mpvLastError),
                    "NINGUNO");

    debug.mpvWidth = 0;
    debug.mpvHeight = 0;
    debug.mpvFps = 0.0f;
    debug.mpvInfoAvailable = false;
}

// Actualiza las propiedades reales de vídeo de MPV.
// Se llama periódicamente, no en cada fotograma.
void updateMpvDebugInfo(mpv_handle* mpv, DebugInfo& debug) {
    if (!mpv)
        return;

    bool hasVideoInfo = false;

    char* codec = mpv_get_property_string(mpv, "video-codec");

    if (codec) {
        if (codec[0] != '\0') {
            copyDebugString(debug.mpvCodec,
                            sizeof(debug.mpvCodec),
                            codec);

            hasVideoInfo = true;
        }

        mpv_free(codec);
    }

    int64_t fileSize = 0;

    if (mpv_get_property(
            mpv,
            "file-size",
            MPV_FORMAT_INT64,
            &fileSize
        ) >= 0 && fileSize > 0) {

        debug.fileSize = static_cast<int64_t>(fileSize);
    }

    char* fileFormat = mpv_get_property_string(mpv, "file-format");

    if (fileFormat) {
        if (fileFormat[0] != '\0') {
            copyDebugString(debug.mpvFileFormat,
                            sizeof(debug.mpvFileFormat),
                            fileFormat);
        }

        mpv_free(fileFormat);
    }

    // hwdec-current indica el decodificador realmente activo.
    // No debe confundirse con la opción hwdec=auto solicitada.
    char* hwdec = mpv_get_property_string(mpv, "hwdec-current");

    if (hwdec) {
        if (hwdec[0] != '\0') {
            copyDebugString(debug.mpvHwdec,
                            sizeof(debug.mpvHwdec),
                            hwdec);
        }

        mpv_free(hwdec);
    }

    int64_t width = 0;

    if (mpv_get_property(mpv, "width",
                         MPV_FORMAT_INT64, &width) >= 0 &&
        width > 0) {
        debug.mpvWidth = static_cast<int>(width);
        hasVideoInfo = true;
    }

    int64_t height = 0;

    if (mpv_get_property(mpv, "height",
                         MPV_FORMAT_INT64, &height) >= 0 &&
        height > 0) {
        debug.mpvHeight = static_cast<int>(height);
        hasVideoInfo = true;
    }

    double fps = 0.0;

    if (mpv_get_property(mpv, "container-fps",
                         MPV_FORMAT_DOUBLE, &fps) >= 0 &&
        std::isfinite(fps) && fps > 0.0) {
        debug.mpvFps = static_cast<float>(fps);
        hasVideoInfo = true;
    }

    if (hasVideoInfo)
        debug.mpvInfoAvailable = true;
}

void logMpvVideoInfo(mpv_handle* mpv, bool appletMode) {
    if (!mpv)
        return;

    char* codec = mpv_get_property_string(mpv, "video-codec");
    char* hwdec = mpv_get_property_string(mpv, "hwdec-current");

    int64_t width = 0;
    int64_t height = 0;
    double fps = 0.0;

    mpv_get_property(mpv, "width", MPV_FORMAT_INT64, &width);
    mpv_get_property(mpv, "height", MPV_FORMAT_INT64, &height);
    mpv_get_property(mpv, "container-fps", MPV_FORMAT_DOUBLE, &fps);

    SDL_Log(
        "XPLAYER MPV: modo=%s, video=%s, %lldx%lld, %.3f fps, hwdec=%s",
        appletMode ? "APPLET" : "APPLICATION",
        codec ? codec : "desconocido",
        static_cast<long long>(width),
        static_cast<long long>(height),
        fps,
        hwdec ? hwdec : "no disponible"
    );

    if (codec)
        mpv_free(codec);

    if (hwdec)
        mpv_free(hwdec);
}
