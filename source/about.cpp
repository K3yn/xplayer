#include <switch.h>
#include <SDL2/SDL.h>
#include "UIFonts.h"
#include "DebugOverlay.h"
#include "About.h"

void showAbout(SDL_Renderer* renderer, PadState& pad) {
    if (!renderer) {
        return;
    }

    // Evita interpretar como una nueva pulsación un botón
    // que ya estuviera mantenido al entrar en esta pantalla.
    padUpdate(&pad);
    u64 previousButtons = padGetButtons(&pad);

    SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);

    while (appletMainLoop()) {
        padUpdate(&pad);
        const u64 buttons = padGetButtons(&pad);
        const u64 buttonsDown = buttons & ~previousButtons;
        previousButtons = buttons;

        // B vuelve al menú principal.
        if (buttonsDown & HidNpadButton_B) {
            return;
        }

        // Mantiene el comportamiento habitual ante el cierre de SDL.
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                return;
            }
        }

        SDL_SetRenderDrawColor(renderer, 15, 20, 32, 255);
        SDL_RenderClear(renderer);

        const SDL_Color titleColor = {90, 190, 255, 255};
        const SDL_Color hintColor = {255, 255, 255, 255};
		drawUIText(
            renderer,
            "ACERCA DE",
            80,
            50,
            48,
            titleColor,
            true // true para negrita en el título principal
        );

        drawUIText(
            renderer,
            "Pulsa B para volver al menu principal",
            300,
            610,
            24,
            hintColor,
            false // false para texto normal de ayuda
        );

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }
}
