#include <switch.h>
#include <SDL2/SDL.h>
#include <string>
#include <vector>
#include "UIFonts.h"
#include "DebugOverlay.h"

int showMainMenu(SDL_Renderer* renderer, PadState& pad) {

    std::vector<std::string> options = {
        "Explore videos",
        "Configuration",
        "About",
        "Exit"
    };

    int selectedIndex = 0;
    int renderW = 1280;
    int renderH = 720;

    std::string debugMessage = "Waiting for entry...";
    u64 previousButtons = 0;

    SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);

    while (appletMainLoop()) {

        padUpdate(&pad);
        const u64 buttons = padGetButtons(&pad);
        const u64 buttonsDown = buttons & ~previousButtons;
        previousButtons = buttons;

        if (buttonsDown & HidNpadButton_A) {
            debugMessage = "BUTTON 'A' DETECTED";
            return selectedIndex;
        }

        if (buttonsDown & HidNpadButton_Down) {
            selectedIndex = (selectedIndex + 1) % 4;
            debugMessage = "D-PAD DOWN";
        }

        if (buttonsDown & HidNpadButton_Up) {
            selectedIndex = (selectedIndex + 3) % 4;
            debugMessage = "D-PAD UP";
        }

        if (buttonsDown & HidNpadButton_StickLDown) {
            selectedIndex = (selectedIndex + 1) % 4;
            debugMessage = "STICK DOWN";
        }

        if (buttonsDown & HidNpadButton_StickLUp) {
            selectedIndex = (selectedIndex + 3) % 4;
            debugMessage = "STICK UP";
        }

        if (buttonsDown & HidNpadButton_Plus) {
            return 3;
        }

        SDL_Event event;

        while (SDL_PollEvent(&event)) {

            if (event.type == SDL_QUIT) {
                return 3;
            }

            if (event.type == SDL_FINGERDOWN ||
                event.type == SDL_MOUSEBUTTONDOWN) {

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

                const int startY = 250;
                const int btnWidth = 600;
                const int btnHeight = 70;
                const int btnX = (renderW - btnWidth) / 2;

                for (size_t i = 0; i < options.size(); i++) {
                    const int currentY = startY + static_cast<int>(i) * 90;

                    if (touchX >= btnX &&
                        touchX <= btnX + btnWidth &&
                        touchY >= currentY &&
                        touchY <= currentY + btnHeight) {
                        return static_cast<int>(i);
                    }
                }
            }
        }

        SDL_SetRenderDrawColor(renderer, 15, 20, 32, 255);
        SDL_RenderClear(renderer);

        // Titulo
        const SDL_Color titleColor = {144, 238, 144, 255};

        drawUITextCentered(
            renderer,
            "XPLAYER",
            80,
            48,
            titleColor,
            true
        );

        // Opciones del menu
        const int startY = 250;
        const int btnWidth = 600;
        const int btnHeight = 70;
        const int btnX = (1280 - btnWidth) / 2;

        for (size_t i = 0; i < options.size(); i++) {

            const int currentY = startY + static_cast<int>(i) * 90;

            SDL_Rect btnRect = {
                btnX,
                currentY,
                btnWidth,
                btnHeight
            };

            if (static_cast<int>(i) == selectedIndex) {
                SDL_SetRenderDrawColor(renderer, 40, 110, 200, 255);
            } else {
                SDL_SetRenderDrawColor(renderer, 30, 40, 60, 255);
            }

            SDL_RenderFillRect(renderer, &btnRect);

            const SDL_Color textColor = {255, 255, 255, 255};

            drawUIText(
                renderer,
                options[i].c_str(),
                btnX + 40,
                currentY + 18,
                28,
                textColor
            );
        }

        // Informacion de depuracion con DebugOverlay
        const SDL_Color debugColor = {255, 220, 80, 255};

        const std::string debugLine = "DEBUG: " + debugMessage;
        const std::string indexLine =
            "INDEX: " + std::to_string(selectedIndex);

        drawTextDebugTTF(
            renderer,
            debugLine,
            30,
            650,
            20,
            debugColor
        );

        drawTextDebugTTF(
            renderer,
            indexLine,
            900,
            650,
            20,
            debugColor
        );

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    return 3;
}