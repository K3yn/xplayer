#include "MPV/MpvStateSync.h"

#include "Audio.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>

extern "C" {
#include <mpv/client.h>
}

namespace {

double getMpvDouble(
    mpv_handle* mpv,
    const char* property,
    double fallback = 0.0
) {
    if (!mpv)
        return fallback;

    double value = fallback;

    if (mpv_get_property(
            mpv,
            property,
            MPV_FORMAT_DOUBLE,
            &value
        ) < 0) {
        return fallback;
    }

    return value;
}

const mpv_node* getNodeMapValue(
    const mpv_node& node,
    const char* key
) {
    if (node.format != MPV_FORMAT_NODE_MAP || !node.u.list || !key)
        return nullptr;

    for (int i = 0; i < node.u.list->num; ++i) {
        const char* currentKey =
            node.u.list->keys ? node.u.list->keys[i] : nullptr;

        if (currentKey && std::strcmp(currentKey, key) == 0)
            return &node.u.list->values[i];
    }

    return nullptr;
}

std::string getNodeString(const mpv_node* node) {
    if (!node ||
        node->format != MPV_FORMAT_STRING ||
        !node->u.string) {
        return std::string();
    }

    return node->u.string;
}

int64_t getNodeInt64(
    const mpv_node* node,
    int64_t fallback = -1
) {
    if (!node)
        return fallback;

    if (node->format == MPV_FORMAT_INT64)
        return node->u.int64;

    if (node->format == MPV_FORMAT_STRING && node->u.string)
        return std::strtoll(node->u.string, nullptr, 10);

    return fallback;
}

bool getNodeFlag(const mpv_node* node) {
    return node &&
           node->format == MPV_FORMAT_FLAG &&
           node->u.flag != 0;
}

// La lista de audio se mantiene delegada en Audio.cpp.
// Este módulo sincroniza aquí las pistas de subtítulos.
void refreshMpvTrackList(
    PlayerResources& p,
    mpv_handle* mpv
) {
    p.subtitleTracks.clear();
    p.selectedSubtitleTrack = -1;

    if (!mpv) {
        p.audioTracks.clear();
        p.selectedAudioTrack = -1;
        p.audioIndex = -1;
        return;
    }

    refreshMpvAudioTracks(p, mpv);

    mpv_node root{};
    if (mpv_get_property(
            mpv,
            "track-list",
            MPV_FORMAT_NODE,
            &root
        ) < 0) {
        return;
    }

    if (root.format == MPV_FORMAT_NODE_ARRAY && root.u.list) {
        for (int i = 0; i < root.u.list->num; ++i) {
            const mpv_node& item = root.u.list->values[i];

            const std::string type =
                getNodeString(getNodeMapValue(item, "type"));

            const int64_t id =
                getNodeInt64(getNodeMapValue(item, "id"));

            if (id < 0)
                continue;

            if (type != "sub")
                continue;

            MediaTrack track{};

            track.streamIndex = static_cast<int>(id);
            track.language =
                getNodeString(getNodeMapValue(item, "lang"));
            track.title =
                getNodeString(getNodeMapValue(item, "title"));
            track.codec =
                getNodeString(getNodeMapValue(item, "codec"));

            const bool selected =
                getNodeFlag(getNodeMapValue(item, "selected"));

            p.subtitleTracks.push_back(track);

            if (selected)
                p.selectedSubtitleTrack = track.streamIndex;
        }
    }

    mpv_free_node_contents(&root);
}

} // namespace

void refreshMpvMetadata(
    PlayerResources& p,
    mpv_handle* mpv
) {
    p.durationSeconds =
        std::max(0.0, getMpvDouble(mpv, "duration", 0.0));

    refreshMpvTrackList(p, mpv);
}

void updatePlaybackPosition(
    PlayerResources& p,
    PlaybackState& playback,
    mpv_handle* mpv
) {
    const double position =
        getMpvDouble(mpv, "time-pos", playback.timelineOffsetSec);

    if (std::isfinite(position) && position >= 0.0)
        playback.timelineOffsetSec = position;

    const double duration =
        getMpvDouble(mpv, "duration", p.durationSeconds);

    if (std::isfinite(duration) && duration > 0.0)
        p.durationSeconds = duration;

    int pausedValue = 0;

    if (mpv &&
        mpv_get_property(
            mpv,
            "pause",
            MPV_FORMAT_FLAG,
            &pausedValue
        ) >= 0) {
        playback.paused = (pausedValue != 0);
    }
}
