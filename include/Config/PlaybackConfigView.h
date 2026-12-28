#ifndef XPLAYER_PLAYBACK_CONFIG_VIEW_H
#define XPLAYER_PLAYBACK_CONFIG_VIEW_H

#include <switch.h>
#include <SDL2/SDL.h>

bool playbackConfigViewHandleBack();

void handlePlaybackConfigViewInput(bool focused,
                                   u64 buttonsDown,
                                   bool left,
                                   bool right,
                                   bool up,
                                   bool down,
                                   bool& sidebarFocused);

void handlePlaybackConfigViewTouch(float touchX,
                                   float touchY,
                                   bool& sidebarFocused);

int playbackConfigViewScrollY();
int playbackConfigViewMaxScrollY();
void playbackConfigViewSetScrollY(int targetY);

void drawPlaybackConfigViewContent(SDL_Renderer* renderer,
                                   bool focused,
                                   const SDL_Color& textColor,
                                   const SDL_Color& mutedColor);

void cleanupPlaybackConfigViewFontCache();

#endif
