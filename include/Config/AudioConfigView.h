#ifndef XPLAYER_AUDIO_CONFIG_VIEW_H
#define XPLAYER_AUDIO_CONFIG_VIEW_H

#include <switch.h>
#include <SDL2/SDL.h>

void handleAudioConfigViewInput(bool focused,
                                u64 buttonsDown,
                                bool left,
                                bool right,
                                bool up,
                                bool down,
                                bool& sidebarFocused);

void handleAudioConfigViewTouch(float touchX,
                                float touchY,
                                bool& sidebarFocused);

int audioConfigViewScrollY();
int audioConfigViewMaxScrollY();
void audioConfigViewSetScrollY(int targetY);

void drawAudioConfigViewContent(SDL_Renderer* renderer,
                                bool focused,
                                const SDL_Color& textColor,
                                const SDL_Color& mutedColor);
bool audioConfigViewHandleBack();
void cleanupAudioConfigViewFontCache();

#endif
