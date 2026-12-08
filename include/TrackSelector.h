
#pragma once

#include "MediaPlayer.h"

#include <string>

struct DebugInfo;

// Apertura y estado del selector.
void openAudioTrackSelector(PlayerResources& p);
void openSubtitleTrackSelector(PlayerResources& p);

TrackSelectorType getTrackSelectorType();
void setTrackSelectorType(TrackSelectorType type);

int getTrackSelectorIndex();
void setTrackSelectorIndex(int index);

int getTrackSelectorPreviousDirection();
void setTrackSelectorPreviousDirection(int dir);

Uint32 getTrackSelectorNextNavTick();
void setTrackSelectorNextNavTick(Uint32 tick);

int getTrackSelectorCount(PlayerResources& p);

// Información que necesita PlayerUI para dibujar el selector.
int getTrackSelectorActiveIndex(const PlayerResources& p);
std::string getTrackSelectorLabel(
    const PlayerResources& p,
    int index
);

// Confirmación y mantenimiento del selector.
void confirmTrackSelection(
    PlayerResources& p,
    PlaybackState& playback,
    DebugInfo& debug,
    PadState& pad,
    Uint32 delayMs
);

void updateTrackSelectorTimeout();
bool isTrackSelectorFeedbackActive();
void markTrackSelectorInteraction();
void closeTrackSelector();
void resetTrackSelector();
