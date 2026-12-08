#include <switch.h>
#include <SDL2/SDL.h>
#include <string>
#include <vector>

#include "UIFonts.h"
#include "DebugOverlay.h"
#include "Config.h"

void showConfig(SDL_Renderer* renderer, PadState& pad) {
    if (!renderer) {
        return;
    }

    // Evita interpretar como una nueva pulsacion un boton
    // que ya estuviera mantenido al entrar en esta pantalla.
    padUpdate(&pad);
    u64 previousButtons = padGetButtons(&pad);

    SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);

    const std::vector<std::string> categories = {
        "Playback",
        "Audio",
        "Subtitles",
        "Interface"
    };

    int selectedCategory = 0;
    int renderW = 1280;
    int renderH = 720;

    while (appletMainLoop()) {
        padUpdate(&pad);
        const u64 buttons = padGetButtons(&pad);
        const u64 buttonsDown = buttons & ~previousButtons;
        previousButtons = buttons;

        // B vuelve al menu principal.
        if (buttonsDown & HidNpadButton_B) {
            return;
        }

        // Navegacion vertical por la columna lateral.
        if (buttonsDown & HidNpadButton_Down) {
            selectedCategory =
                (selectedCategory + 1) % static_cast<int>(categories.size());
        }

        if (buttonsDown & HidNpadButton_Up) {
            selectedCategory =
                (selectedCategory + static_cast<int>(categories.size()) - 1) %
                static_cast<int>(categories.size());
        }

        if (buttonsDown & HidNpadButton_StickLDown) {
            selectedCategory =
                (selectedCategory + 1) % static_cast<int>(categories.size());
        }

        if (buttonsDown & HidNpadButton_StickLUp) {
            selectedCategory =
                (selectedCategory + static_cast<int>(categories.size()) - 1) %
                static_cast<int>(categories.size());
        }

        // Mantiene el comportamiento habitual ante el cierre de SDL.
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                return;
            }

            if (event.type == SDL_MOUSEBUTTONDOWN ||
                event.type == SDL_FINGERDOWN) {
                SDL_GetRendererOutputSize(renderer, &renderW, &renderH);

                float touchX = 0.0f;
                float touchY = 0.0f;

                if (event.type == SDL_FINGERDOWN) {
                    touchX = event.tfinger.x * renderW;
                    touchY = event.tfinger.y * renderH;
                } else {
                    touchX = static_cast<float>(event.button.x);
                    touchY = static_cast<float>(event.button.y);
                }

                const int sidebarX = 70;
                const int sidebarY = 180;
                const int sidebarWidth = 290;
                const int itemHeight = 82;
                const int itemGap = 12;

                if (touchX >= sidebarX &&
                    touchX <= sidebarX + sidebarWidth) {
                    for (size_t i = 0; i < categories.size(); ++i) {
                        const int itemY =
                            sidebarY + static_cast<int>(i) *
                            (itemHeight + itemGap);

                        if (touchY >= itemY &&
                            touchY <= itemY + itemHeight) {
                            selectedCategory = static_cast<int>(i);
                            break;
                        }
                    }
                }
            }
        }

        SDL_SetRenderDrawColor(renderer, 15, 20, 32, 255);
        SDL_RenderClear(renderer);

        const SDL_Color titleColor = {90, 190, 255, 255};
        const SDL_Color textColor = {235, 240, 248, 255};
        const SDL_Color mutedColor = {155, 170, 190, 255};
        const SDL_Color accentColor = {90, 190, 255, 255};

        // Titulo de la pantalla.
        drawUIText(
            renderer,
            "CONFIGURATION",
            80,
            50,
            48,
            titleColor,
            true
        );

        // Columna lateral.
        const SDL_Rect sidebarRect = {70, 155, 290, 445};
        SDL_SetRenderDrawColor(renderer, 24, 32, 48, 255);
        SDL_RenderFillRect(renderer, &sidebarRect);

        SDL_SetRenderDrawColor(renderer, 65, 85, 115, 255);
        SDL_RenderDrawRect(renderer, &sidebarRect);

        const int sidebarX = 85;
        const int sidebarY = 175;
        const int itemWidth = 260;
        const int itemHeight = 82;
        const int itemGap = 12;

        for (size_t i = 0; i < categories.size(); ++i) {
            const int itemY =
                sidebarY + static_cast<int>(i) * (itemHeight + itemGap);

            const SDL_Rect itemRect = {
                sidebarX,
                itemY,
                itemWidth,
                itemHeight
            };

            if (static_cast<int>(i) == selectedCategory) {
                SDL_SetRenderDrawColor(renderer, 40, 110, 200, 255);
            } else {
                SDL_SetRenderDrawColor(renderer, 30, 40, 60, 255);
            }

            SDL_RenderFillRect(renderer, &itemRect);

            if (static_cast<int>(i) == selectedCategory) {
                SDL_SetRenderDrawColor(renderer, 115, 185, 255, 255);
                SDL_RenderDrawRect(renderer, &itemRect);
            }

            drawUIText(
                renderer,
                categories[i].c_str(),
                sidebarX + 24,
                itemY + 25,
                27,
                textColor,
                static_cast<int>(i) == selectedCategory
            );
        }

        // Panel derecho: contenido de la categoria seleccionada.
        const SDL_Rect contentRect = {390, 155, 820, 445};
        SDL_SetRenderDrawColor(renderer, 24, 32, 48, 255);
        SDL_RenderFillRect(renderer, &contentRect);

        SDL_SetRenderDrawColor(renderer, 65, 85, 115, 255);
        SDL_RenderDrawRect(renderer, &contentRect);

        drawUIText(
            renderer,
            categories[selectedCategory].c_str(),
            430,
            185,
            36,
            accentColor,
            true
        );

        SDL_SetRenderDrawColor(renderer, 65, 85, 115, 255);
        SDL_RenderDrawLine(renderer, 430, 240, 1170, 240);

        // En esta primera version solo presentamos la estructura visual.
        // Los ajustes reales se incorporaran posteriormente.
        switch (selectedCategory) {
            case 0:
                drawUIText(renderer, "Playback preferences", 435, 275, 27,
                           textColor, true);
                drawUIText(renderer, "Playback options will be available here.",
                           435, 320, 22, mutedColor, false);
                break;

            case 1:
                drawUIText(renderer, "Audio preferences", 435, 275, 27,
                           textColor, true);
                drawUIText(renderer, "Audio options will be available here.",
                           435, 320, 22, mutedColor, false);
                break;

            case 2:
                drawUIText(renderer, "Subtitle preferences", 435, 275, 27,
                           textColor, true);
                drawUIText(renderer, "Subtitle options will be available here.",
                           435, 320, 22, mutedColor, false);
                break;

            case 3:
                drawUIText(renderer, "Interface preferences", 435, 275, 27,
                           textColor, true);
                drawUIText(renderer, "Interface options will be available here.",
                           435, 320, 22, mutedColor, false);
                break;
        }

        // Ayuda inferior.
        const SDL_Color hintColor = {255, 255, 255, 255};
        drawUITextCentered(
            renderer,
            "UP / DOWN to navigate   -   B to return to the main menu",
            635,
            22,
            hintColor,
            false
        );

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }
}
