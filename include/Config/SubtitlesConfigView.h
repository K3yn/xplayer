#ifndef XPLAYER_SUBTITLES_CONFIG_VIEW_H
#define XPLAYER_SUBTITLES_CONFIG_VIEW_H

#include <switch.h>
#include <SDL2/SDL.h>

void handleSubtitlesConfigViewInput(bool focused,
                                    u64 buttonsDown,
                                    bool left,
                                    bool right,
                                    bool up,
                                    bool down,
                                    bool& sidebarFocused);

void handleSubtitlesConfigViewTouch(float touchX,
                                    float touchY,
                                    bool& sidebarFocused);

int subtitlesConfigViewScrollY();
int subtitlesConfigViewMaxScrollY();
void subtitlesConfigViewSetScrollY(int targetY);

void drawSubtitlesConfigViewContent(SDL_Renderer* renderer,
                                    bool focused,
                                    const SDL_Color& textColor,
                                    const SDL_Color& mutedColor);
bool subtitlesConfigViewHandleBack();
void cleanupSubtitlesConfigViewFontCache();

#endif
