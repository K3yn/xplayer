#pragma once

#include "PlayerUI.h"
#include <SDL2/SDL.h>

void processScreenshotRequest(PlayerResources& p, PlaybackState& playback,
                              int outputW, int outputH);
void drawScreenshotFlash(SDL_Renderer* renderer, int outputW, int outputH);
void flushPendingScreenshotSave(PlaybackState& playback);