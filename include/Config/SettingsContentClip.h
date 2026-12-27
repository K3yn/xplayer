#ifndef XPLAYER_SETTINGS_CONTENT_CLIP_H
#define XPLAYER_SETTINGS_CONTENT_CLIP_H

#include <SDL2/SDL.h>

namespace SettingsLayout {

// Regla bajo el título de sección: ocupa las filas 176, 177 y 178.
constexpr int kHeadingRuleY = 176;
constexpr int kHeadingRuleH = 3;

// El contenido con scroll nunca puede dibujarse encima de la regla ni
// tocarla: empieza en y = 190, por debajo de su borde inferior (179).
constexpr int kContentClipTop = 190;
constexpr int kContentClipBottom = 660;

constexpr SDL_Rect kContentClip = {
    286,
    kContentClipTop,
    974,
    kContentClipBottom - kContentClipTop
};

} // namespace SettingsLayout

#endif
