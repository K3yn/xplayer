#include "TrackSelector.h"

#include "DebugOverlay.h"

#include <SDL2/SDL.h>

#include <string>

// ------------------------------------------------------------
// ESTADO INTERNO
// ------------------------------------------------------------

static TrackSelectorType trackSelectorType = TrackSelectorType::None;
static int trackSelectorIndex = 0;
static int trackSelectorPreviousDirection = 0;
static Uint32 trackSelectorNextNavTick = 0;
static Uint32 trackSelectorLastInteractionTime = 0;
static Uint32 trackSelectorCloseAt = 0;

static constexpr Uint32 TRACK_SELECTOR_FEEDBACK_MS = 2000;
static constexpr Uint32 TRACK_SELECTOR_TIMEOUT_MS = 4000;

// ------------------------------------------------------------
// GETTERS / SETTERS
// ------------------------------------------------------------

TrackSelectorType getTrackSelectorType() {
    return trackSelectorType;
}

void setTrackSelectorType(TrackSelectorType type) {
    trackSelectorType = type;

    if (type == TrackSelectorType::None) {
        trackSelectorCloseAt = 0;
    }
}

int getTrackSelectorIndex() {
    return trackSelectorIndex;
}

void setTrackSelectorIndex(int index) {
    // Reiniciar el tiempo de inactividad cuando cambia realmente
    // la opcion resaltada del selector.
    if (index != trackSelectorIndex) {
        trackSelectorIndex = index;

        // No alterar el periodo de feedback posterior a confirmar
        // una pista: durante ese tiempo manda trackSelectorCloseAt.
        if (trackSelectorType != TrackSelectorType::None &&
            trackSelectorCloseAt == 0) {
            trackSelectorLastInteractionTime = SDL_GetTicks();
        }
    }
}

int getTrackSelectorPreviousDirection() {
    return trackSelectorPreviousDirection;
}

void setTrackSelectorPreviousDirection(int dir) {
    trackSelectorPreviousDirection = dir;
}

Uint32 getTrackSelectorNextNavTick() {
    return trackSelectorNextNavTick;
}

void setTrackSelectorNextNavTick(Uint32 tick) {
    trackSelectorNextNavTick = tick;
}

// ------------------------------------------------------------
// ÍNDICE DE LA PISTA ACTIVA
// ------------------------------------------------------------

int getTrackSelectorActiveIndex(const PlayerResources& p) {
    if (trackSelectorType == TrackSelectorType::Audio) {
        for (size_t i = 0; i < p.audioTracks.size(); ++i) {
            if (p.audioTracks[i].streamIndex == p.selectedAudioTrack) {
                return static_cast<int>(i);
            }
        }
    } else if (trackSelectorType == TrackSelectorType::Subtitle) {
        if (p.selectedSubtitleTrack < 0)
            return 0;

        for (size_t i = 0; i < p.subtitleTracks.size(); ++i) {
            if (p.subtitleTracks[i].streamIndex == p.selectedSubtitleTrack) {
                return static_cast<int>(i) + 1;
            }
        }
    }

    return 0;
}

// ------------------------------------------------------------
// APERTURA DEL SELECTOR
// ------------------------------------------------------------

static void openTrackSelector(
    PlayerResources& p,
    TrackSelectorType type
) {
    trackSelectorType = type;
    trackSelectorIndex = getTrackSelectorActiveIndex(p);

    trackSelectorPreviousDirection = 0;
    trackSelectorNextNavTick = 0;

    trackSelectorLastInteractionTime = SDL_GetTicks();
    trackSelectorCloseAt = 0;
}

void openAudioTrackSelector(PlayerResources& p) {
    if (p.audioTracks.size() > 1) {
        openTrackSelector(p, TrackSelectorType::Audio);
    }
}

void openSubtitleTrackSelector(PlayerResources& p) {
    if (!p.subtitleTracks.empty()) {
        openTrackSelector(p, TrackSelectorType::Subtitle);
    }
}

// ------------------------------------------------------------
// NÚMERO DE OPCIONES
// ------------------------------------------------------------

int getTrackSelectorCount(PlayerResources& p) {
    if (trackSelectorType == TrackSelectorType::Audio) {
        return static_cast<int>(p.audioTracks.size());
    }

    if (trackSelectorType == TrackSelectorType::Subtitle) {
        // La primera opción permite desactivar los subtítulos.
        return static_cast<int>(p.subtitleTracks.size()) + 1;
    }

    return 0;
}

// ------------------------------------------------------------
// ETIQUETAS DE LAS PISTAS
// ------------------------------------------------------------

std::string getTrackSelectorLabel(
    const PlayerResources& p,
    int index
) {
    if (trackSelectorType == TrackSelectorType::Subtitle &&
        index == 0) {
        return "Disabled";
    }

    const MediaTrack* track = nullptr;

    if (trackSelectorType == TrackSelectorType::Audio) {
        if (index >= 0 &&
            index < static_cast<int>(p.audioTracks.size())) {
            track = &p.audioTracks[static_cast<size_t>(index)];
        }
    } else if (trackSelectorType == TrackSelectorType::Subtitle) {
        const int trackIndex = index - 1;

        if (trackIndex >= 0 &&
            trackIndex < static_cast<int>(p.subtitleTracks.size())) {
            track = &p.subtitleTracks[static_cast<size_t>(trackIndex)];
        }
    }

    if (!track)
        return "Unknown track";

    if (!track->title.empty())
        return track->title;

    if (!track->language.empty())
        return track->language;

    return "Track " + std::to_string(index + 1);
}

// ------------------------------------------------------------
// CONFIRMACIÓN DE LA SELECCIÓN
// ------------------------------------------------------------

void confirmTrackSelection(
    PlayerResources& p,
    PlaybackState& playback,
    DebugInfo& debug,
    PadState& /*pad*/,
    Uint32 delayMs
) {
    (void)delayMs;

    bool changed = false;
    std::string label;

    if (trackSelectorType == TrackSelectorType::Audio &&
        trackSelectorIndex >= 0 &&
        trackSelectorIndex < static_cast<int>(p.audioTracks.size())) {

        const MediaTrack& track =
            p.audioTracks[static_cast<size_t>(trackSelectorIndex)];

        label = !track.title.empty()
            ? track.title
            : track.language;

        if (label.empty())
            label = "Audio Track";

        changed = switchAudioTrack(
            p,
            track.streamIndex,
            playback,
            debug
        );

        if (changed) {
            playback.trackNotificationText = "Audio: " + label;
        }

    } else if (
        trackSelectorType == TrackSelectorType::Subtitle &&
        trackSelectorIndex >= 0 &&
        trackSelectorIndex <
            static_cast<int>(p.subtitleTracks.size()) + 1) {

        const int streamIndex = (trackSelectorIndex == 0)
            ? -1
            : p.subtitleTracks[
                static_cast<size_t>(trackSelectorIndex - 1)
              ].streamIndex;

        label = (streamIndex < 0)
            ? "Disabled"
            : getTrackSelectorLabel(p, trackSelectorIndex);

        changed = switchSubtitleTrack(
            p,
            streamIndex,
            debug
        );

        if (changed) {
            playback.trackNotificationText = "Subtitles: " + label;
        }
    }

    if (changed) {
        const Uint32 now = SDL_GetTicks();

        playback.trackNotificationTimer = now;

        trackSelectorCloseAt =
            now + TRACK_SELECTOR_FEEDBACK_MS;

        trackSelectorLastInteractionTime = now;
        trackSelectorPreviousDirection = 0;
        trackSelectorNextNavTick = 0;
    }
}

// ------------------------------------------------------------
// TEMPORIZADORES Y CIERRE
// ------------------------------------------------------------

void updateTrackSelectorTimeout() {
    if (trackSelectorType == TrackSelectorType::None)
        return;

    const Uint32 now = SDL_GetTicks();

    // Después de confirmar una pista, se mantiene visible
    // durante el tiempo reservado para mostrar el resultado.
    if (trackSelectorCloseAt != 0) {
        if (now >= trackSelectorCloseAt) {
            closeTrackSelector();
        }

        return;
    }

    // Cierre automático por inactividad. Cada cambio de opción
    // reinicia trackSelectorLastInteractionTime desde el setter.
    if (now - trackSelectorLastInteractionTime >
        TRACK_SELECTOR_TIMEOUT_MS) {
        closeTrackSelector();
    }
}

bool isTrackSelectorFeedbackActive() {
    return trackSelectorCloseAt != 0;
}

void markTrackSelectorInteraction() {
    trackSelectorLastInteractionTime = SDL_GetTicks();
}

void closeTrackSelector() {
    trackSelectorType = TrackSelectorType::None;
    trackSelectorPreviousDirection = 0;
    trackSelectorNextNavTick = 0;
    trackSelectorCloseAt = 0;
}

void resetTrackSelector() {
    trackSelectorType = TrackSelectorType::None;
    trackSelectorIndex = 0;
    trackSelectorPreviousDirection = 0;
    trackSelectorNextNavTick = 0;
    trackSelectorLastInteractionTime = 0;
    trackSelectorCloseAt = 0;
}
