#ifndef XPLAYER_PLAYBACK_CONFIG_H
#define XPLAYER_PLAYBACK_CONFIG_H

#include <switch.h>
#include <SDL2/SDL.h>

enum XPlayerAutoHideOption {
    XPlayerAutoHideOff = 0,
    XPlayerAutoHide3Sec = 1,
    XPlayerAutoHide4Sec = 2,
    XPlayerAutoHide6Sec = 3,
    XPlayerAutoHide8Sec = 4,
    XPlayerAutoHideCount = 5
};

int playbackAutoHideOption();
bool playbackSetAutoHideOption(int option);
Uint32 playbackAutoHideDelayMs();
const char* playbackAutoHideLabel(int option);
int playbackInitialVolume();
bool playbackSetInitialVolume(int percent);
bool playbackFirstSubtitle();
bool playbackSetFirstSubtitle(bool enabled);


#endif
