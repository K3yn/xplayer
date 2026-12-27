#include "Audio.h"
#include "DebugSupport.h"
#include "Config/PlaybackConfig.h"

#include <SDL2/SDL.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <algorithm>
#include <cmath>

extern "C" {
#include <mpv/client.h>
}

static mpv_handle* previousMpv = nullptr;
static double previousVolume = -1.0;

// ------------------------------------------------------------
// FUNCIONES AUXILIARES PARA LEER TRACK-LIST
// ------------------------------------------------------------

static const mpv_node* getAudioNodeMapValue(
    const mpv_node& node,
    const char* key
) {
    if (node.format != MPV_FORMAT_NODE_MAP ||
        !node.u.list ||
        !key) {
        return nullptr;
    }

    for (int i = 0; i < node.u.list->num; ++i) {
        const char* currentKey =
            node.u.list->keys
                ? node.u.list->keys[i]
                : nullptr;

        if (currentKey &&
            strcmp(currentKey, key) == 0) {
            return &node.u.list->values[i];
        }
    }

    return nullptr;
}

static std::string getAudioNodeString(
    const mpv_node* node
) {
    if (!node ||
        node->format != MPV_FORMAT_STRING ||
        !node->u.string) {
        return std::string();
    }

    return node->u.string;
}

static int64_t getAudioNodeInt64(
    const mpv_node* node,
    int64_t fallback = -1
) {
    if (!node)
        return fallback;

    if (node->format == MPV_FORMAT_INT64)
        return node->u.int64;

    if (node->format == MPV_FORMAT_STRING &&
        node->u.string) {
        return strtoll(node->u.string, nullptr, 10);
    }

    return fallback;
}

static bool getAudioNodeFlag(
    const mpv_node* node
) {
    return node &&
           node->format == MPV_FORMAT_FLAG &&
           node->u.flag != 0;
}

// ------------------------------------------------------------
// CONFIGURACIÓN DE AUDIO
// ------------------------------------------------------------

int configureMpvAudio(mpv_handle* mpv) {
    if (!mpv)
        return MPV_ERROR_INVALID_PARAMETER;

    // Reiniciar la caché para la nueva instancia de MPV.
    previousMpv = mpv;
    previousVolume = -1.0;

    // Se configura antes de mpv_initialize().
    return mpv_set_option_string(
        mpv,
        "audio-channels",
        "stereo"
    );
}

// ------------------------------------------------------------
// ACTUALIZAR PISTAS DE AUDIO
// ------------------------------------------------------------

void refreshMpvAudioTracks(
    PlayerResources& p,
    mpv_handle* mpv
) {
    p.audioTracks.clear();
    p.selectedAudioTrack = -1;
    p.audioIndex = -1;

    if (!mpv)
        return;

    mpv_node root{};

    const int result = mpv_get_property(
        mpv,
        "track-list",
        MPV_FORMAT_NODE,
        &root
    );

    if (result < 0)
        return;

    if (root.format == MPV_FORMAT_NODE_ARRAY &&
        root.u.list) {

        for (int i = 0; i < root.u.list->num; ++i) {
            const mpv_node& item =
                root.u.list->values[i];

            const std::string type =
                getAudioNodeString(
                    getAudioNodeMapValue(item, "type")
                );

            if (type != "audio")
                continue;

            const int64_t id =
                getAudioNodeInt64(
                    getAudioNodeMapValue(item, "id")
                );

            if (id < 0)
                continue;

            MediaTrack track{};

            track.streamIndex =
                static_cast<int>(id);

            track.language =
                getAudioNodeString(
                    getAudioNodeMapValue(item, "lang")
                );

            track.title =
                getAudioNodeString(
                    getAudioNodeMapValue(item, "title")
                );

            track.codec =
                getAudioNodeString(
                    getAudioNodeMapValue(item, "codec")
                );

            const bool selected =
                getAudioNodeFlag(
                    getAudioNodeMapValue(item, "selected")
                );

            p.audioTracks.push_back(track);

            if (selected) {
                p.selectedAudioTrack =
                    track.streamIndex;

                p.audioIndex =
                    track.streamIndex;
            }
        }
    }

    mpv_free_node_contents(&root);
}

// ------------------------------------------------------------
// CAMBIAR PISTA DE AUDIO
// ------------------------------------------------------------

bool switchMpvAudioTrack(
    PlayerResources& p,
    mpv_handle* mpv,
    int streamIndex,
    DebugInfo& debug
) {
    if (!mpv)
        return false;

    int64_t id = streamIndex;

    const int result = mpv_set_property(
        mpv,
        "aid",
        MPV_FORMAT_INT64,
        &id
    );

    if (result < 0) {
        setError(
            debug,
            "No se pudo cambiar la pista de audio"
        );

        SDL_Log(
            "XPLAYER AUDIO: error al cambiar pista: %s",
            mpv_error_string(result)
        );

        return false;
    }

    p.selectedAudioTrack = streamIndex;
    p.audioIndex = streamIndex;

    return true;
}

// ------------------------------------------------------------
// CONTROL DE VOLUMEN
// ------------------------------------------------------------

void applyMpvAudioVolume(
    mpv_handle* mpv,
    const PlaybackState& playback
) {
    if (!mpv)
        return;

    // Detectar una nueva instancia de MPV.
    if (previousMpv != mpv) {
        previousMpv = mpv;
        previousVolume = -1.0;
    }

    const double maxVol = static_cast<double>(playbackAudioMaxVolume());
    mpv_set_property(mpv, "volume-max", MPV_FORMAT_DOUBLE, (void*)&maxVol);

    const double maxLevel = maxVol / 100.0;
    double volumeValue =
        std::clamp(
            playback.muted ? 0.0 : static_cast<double>(playback.volumeLevel),
            0.0,
            maxLevel
        ) * 100.0;

    if (std::fabs(volumeValue - previousVolume) <= 0.01)
        return;

    const int result = mpv_set_property(
        mpv,
        "volume",
        MPV_FORMAT_DOUBLE,
        &volumeValue
    );

    if (result >= 0) {
        previousVolume = volumeValue;
    } else {
        SDL_Log(
            "XPLAYER AUDIO: no se pudo aplicar el volumen: %s",
            mpv_error_string(result)
        );
    }
}