#pragma once

#include "PlayerUI.h"
#include <SDL2/SDL.h>
#include <cstddef>

void formatPlaybackTime(double seconds, char* buffer, std::size_t bufferSize);
void resyncOverlayGLState(SDL_Renderer* renderer);
void drawMinimalDebugOverlay(SDL_Renderer* renderer, const DebugInfo& debug,
                             const PlaybackState& playback, const PlayerResources& p,
                             int outputW);
void drawProgressTimeline(SDL_Renderer* renderer, int outputW, int outputH,
                          double currentSeconds, double durationSeconds);
void drawPlaybackFocusFrame(SDL_Renderer* renderer, int x, int y,
                            bool speedControl, bool wideControl = false);
void drawCircularPlaybackFocusFrame(SDL_Renderer* renderer, int centerX,
                                    int centerY, bool adjustMode);
void drawTrackSelectorUI(PlayerResources& p);