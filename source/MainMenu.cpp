#include <switch.h>
#include <SDL2/SDL.h>
#include <string>
#include <vector>

#include "UIFonts.h"
#include "DebugMsgs.h"
#include "xplayer_images.h"

// Devuelve true si el usuario decide continuar.
// En Applet Mode, EXIT es la opcion seleccionada por defecto.
static bool showAppletModeWarning(SDL_Renderer* renderer, PadState& pad) {
    if (!renderer)
        return false;

    int selectedOption = 1; // 0 = CONTINUE, 1 = EXIT

    padUpdate(&pad);
    u64 previousButtons = padGetButtons(&pad);

    SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);

    while (appletMainLoop()) {
        padUpdate(&pad);

        const u64 buttons = padGetButtons(&pad);
        const u64 buttonsDown = buttons & ~previousButtons;
        previousButtons = buttons;

        if (buttonsDown & (HidNpadButton_Left | HidNpadButton_StickLLeft))
            selectedOption = 0;

        if (buttonsDown & (HidNpadButton_Right | HidNpadButton_StickLRight))
            selectedOption = 1;

        if (buttonsDown & HidNpadButton_B)
            return false;

        if (buttonsDown & HidNpadButton_A)
            return selectedOption == 0;

        SDL_Event event;

        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT)
                return false;

            if (event.type == SDL_FINGERDOWN ||
                event.type == SDL_MOUSEBUTTONDOWN) {
                int renderW = 1280;
                int renderH = 720;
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

                const SDL_Rect continueRect = {350, 535, 270, 70};
                const SDL_Rect exitRect = {660, 535, 270, 70};

                if (touchX >= continueRect.x &&
                    touchX <= continueRect.x + continueRect.w &&
                    touchY >= continueRect.y &&
                    touchY <= continueRect.y + continueRect.h) {
                    return true;
                }

                if (touchX >= exitRect.x &&
                    touchX <= exitRect.x + exitRect.w &&
                    touchY >= exitRect.y &&
                    touchY <= exitRect.y + exitRect.h) {
                    return false;
                }
            }
        }

        SDL_SetRenderDrawColor(renderer, 9, 13, 23, 255);
        SDL_RenderClear(renderer);

        const SDL_Rect panelRect = {190, 135, 900, 490};
        SDL_SetRenderDrawColor(renderer, 25, 34, 50, 255);
        SDL_RenderFillRect(renderer, &panelRect);

        SDL_SetRenderDrawColor(renderer, 190, 55, 55, 255);
        SDL_RenderDrawRect(renderer, &panelRect);

        const SDL_Color warningColor = {255, 75, 75, 255};
        const SDL_Color headingColor = {255, 255, 255, 255};
        const SDL_Color bodyColor = {220, 226, 236, 255};
        const SDL_Color hintColor = {165, 180, 200, 255};

        drawUITextCentered(
            renderer,
            "WARNING - APPLET MODE",
            185,
            38,
            warningColor,
            true
        );

        drawUITextCentered(
            renderer,
            "XPLAYER is running with limited system memory.",
            270,
            23,
            headingColor,
            true
        );

        const char* warningLines[] = {
            "Applet Mode may cause playback instability, errors",
            "or unexpected application crashes.",
            "In demanding situations, it may even cause the",
            "console to become unstable or stop responding.",
            "",
            "For the best experience, use Application Mode.",
            "Launch an installed forwarder, or open the",
            "Homebrew Menu from a game while holding R."
        };

        const int warningLineCount =
            sizeof(warningLines) / sizeof(warningLines[0]);

        for (int i = 0; i < warningLineCount; ++i) {
            if (warningLines[i][0] == '\0')
                continue;

            drawUITextCentered(
                renderer,
                warningLines[i],
                320 + i * 27,
                20,
                bodyColor,
                false
            );
        }

        const SDL_Rect continueRect = {350, 535, 270, 70};
        const SDL_Rect exitRect = {660, 535, 270, 70};

        SDL_SetRenderDrawColor(
            renderer,
            selectedOption == 0 ? 40 : 30,
            selectedOption == 0 ? 110 : 40,
            selectedOption == 0 ? 200 : 60,
            255
        );
        SDL_RenderFillRect(renderer, &continueRect);

        SDL_SetRenderDrawColor(
            renderer,
            selectedOption == 1 ? 40 : 30,
            selectedOption == 1 ? 110 : 40,
            selectedOption == 1 ? 200 : 60,
            255
        );
        SDL_RenderFillRect(renderer, &exitRect);

        const SDL_Color buttonTextColor = {255, 255, 255, 255};

        // Etiquetas de los botones.
        drawUIText(
            renderer,
            "CONTINUE",
            continueRect.x + 72,
            continueRect.y + 20,
            25,
            buttonTextColor,
            true
        );

        drawUIText(
            renderer,
            "EXIT",
            exitRect.x + 105,
            exitRect.y + 20,
            25,
            buttonTextColor,
            true
        );

        drawUITextCentered(
            renderer,
            "LEFT / RIGHT to select   -   A to confirm   -   B to exit",
            665,
            17,
            hintColor,
            false
        );

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    return false;
}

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

    // Detectar si estamos en modo applet.
    const bool isApplet = (appletGetAppletType() != AppletType_Application);

    // Cargar imagen del titulo.
    const bool titleImageLoaded = loadXPlayerImages(renderer);

    // Liberar automaticamente la textura al salir del menu.
    struct ImageCleanup {
        ~ImageCleanup() {
            unloadXPlayerImages();
        }
    } imageCleanup;

    SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);

    // Advertir antes de mostrar el menu si se esta ejecutando en Applet Mode.
    if (isApplet && !showAppletModeWarning(renderer, pad))
        return 3;

    // Evitar que la pulsacion que acepto el aviso active una opcion del menu.
    padUpdate(&pad);
    previousButtons = padGetButtons(&pad);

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

        // Titulo principal: imagen o texto alternativo.
        if (titleImageLoaded) {
            drawMainTitleImage(
                renderer,
                640,
                55,
                600,
                135
            );
        }
        else {
            const SDL_Color titleColor = {144, 238, 144, 255};

            drawUITextCentered(
                renderer,
                "XPLAYER",
                80,
                48,
                titleColor,
                true
            );
        }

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

        // Indicador persistente de Applet Mode y explicacion resumida.
        if (isApplet) {
            const SDL_Color appletWarningColor = {255, 70, 70, 255};
            const SDL_Color appletHintColor = {235, 155, 155, 255};

            drawUITextCentered(
                renderer,
                "Limited memory - instability or crashes may occur",
                625,
                18,
                appletHintColor,
                false
            );

            int textX = 970;
            int textY = 660;

            SDL_SetRenderDrawColor(renderer, 255, 50, 50, 255);
            SDL_Rect leftDot = { textX - 18, textY + 12, 10, 10 };
            SDL_RenderFillRect(renderer, &leftDot);

            drawUIText(
                renderer,
                "applet mode",
                textX,
                textY,
                36,
                appletWarningColor
            );

            int textApproxWidth = 200;
            SDL_Rect rightDot = {
                textX + textApproxWidth + 8,
                textY + 12,
                10,
                10
            };
            SDL_RenderFillRect(renderer, &rightDot);
        }

        // Los mensajes de depuracion se dibujan desde DebugOverlay.
        drawMainMenuDebug(renderer, debugMessage, selectedIndex);

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    return 3;
}
