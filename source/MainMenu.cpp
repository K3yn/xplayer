#include <switch.h>
#include <SDL2/SDL.h>
#include <algorithm>
#include <string>
#include <vector>

#include "UIFonts.h"
#include "DebugMsgs.h"
#include "xplayer_images.h"
#include "XPlayerStyle.h"
#include "InterfaceConfig.h"

namespace {

int scaleMenuFontSize(int baseSize, int preset, int minSize, int maxSize) {
    int delta = 0;
    switch (preset) {
        case InterfaceFontSizeSmall:
            delta = 2;
            break;
        case InterfaceFontSizeLarge:
            delta = 9;
            break;
        case InterfaceFontSizeMedium:
        default:
            delta = 5;
            break;
    }
    return std::clamp(baseSize + delta, minSize, maxSize);
}

const char* activeFontPathOrNull() {
    const std::string& activePath = getActiveUIFont();
    return activePath.empty() ? nullptr : activePath.c_str();
}

} // namespace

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

        const int sizePreset = getSavedInterfaceFontSizePreset();
        const char* fontPath = activeFontPathOrNull();

        const int warnTitleSize = scaleMenuFontSize(34, sizePreset, 30, 43);
        const int warnHeadingSize = scaleMenuFontSize(20, sizePreset, 18, 26);
        const int warnBodySize = scaleMenuFontSize(16, sizePreset, 15, 22);
        const int warnBtnSize = scaleMenuFontSize(22, sizePreset, 20, 28);
        const int warnHintSize = scaleMenuFontSize(15, sizePreset, 14, 20);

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

        drawUITextStyled(renderer, "WARNING - APPLET MODE", fontPath,
                         640, 178, warnTitleSize,
                         warningColor, true, UITextAlign::CenterAtX, 640);

        drawUITextStyled(renderer, "XPLAYER is running with limited system memory.", fontPath,
                         640, 262, warnHeadingSize,
                         headingColor, true, UITextAlign::CenterAtX, 640);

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
        const int lineStep = std::max(23, warnBodySize + 5);

        for (int i = 0; i < warningLineCount; ++i) {
            if (warningLines[i][0] == '\0')
                continue;

            drawUITextStyled(renderer, warningLines[i], fontPath,
                             640, 310 + i * lineStep, warnBodySize,
                             bodyColor, false, UITextAlign::CenterAtX, 640);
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
        const int btnTextY = continueRect.y + std::max(8, (continueRect.h - warnBtnSize) / 2 - 2);

        drawUITextStyled(renderer, "CONTINUE", fontPath,
                         continueRect.x + continueRect.w / 2, btnTextY,
                         warnBtnSize, buttonTextColor, true,
                         UITextAlign::CenterAtX, continueRect.x + continueRect.w / 2);

        drawUITextStyled(renderer, "EXIT", fontPath,
                         exitRect.x + exitRect.w / 2, btnTextY,
                         warnBtnSize, buttonTextColor, true,
                         UITextAlign::CenterAtX, exitRect.x + exitRect.w / 2);

        drawUITextStyled(renderer, "LEFT / RIGHT to select   -   A to confirm   -   B to exit",
                         fontPath, 640, 665, warnHintSize,
                         hintColor, false, UITextAlign::CenterAtX, 640);

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    return false;
}

int showMainMenu(SDL_Renderer* renderer, PadState& pad) {
    static bool appletWarningAccepted = false;

    std::vector<std::string> options = {
        "File Browser",
        "Configuration",
        "About",
        "Exit"
    };

    const int optionCount = static_cast<int>(options.size());
    static int selectedIndex = 0;
    int renderW = 1280;
    int renderH = 720;
    const int menuX = 76;
    const int menuStartY = 233;
    const int menuButtonWidth = 420;
    const int menuButtonHeight = 64;
    const int menuButtonSpacing = 82;
    auto menuOptionRect = [&](int index) {
        return SDL_Rect{menuX, menuStartY + index * menuButtonSpacing,
                        menuButtonWidth, menuButtonHeight};
    };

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

    // Mostrar el aviso una sola vez durante la ejecucion del programa.
    if (isApplet && !appletWarningAccepted) {
        if (!showAppletModeWarning(renderer, pad))
            return 3;
        appletWarningAccepted = true;
    }

    // Evitar que la pulsacion que acepto el aviso active una opcion del menu.
    padUpdate(&pad);
    previousButtons = padGetButtons(&pad);

    while (appletMainLoop()) {

        padUpdate(&pad);
        const u64 buttons = padGetButtons(&pad);
        const u64 buttonsDown = buttons & ~previousButtons;
        previousButtons = buttons;

        if (buttonsDown & (HidNpadButton_Right | HidNpadButton_StickLRight)) {
            if (selectedIndex != optionCount - 1)
                return selectedIndex;
        }

        if (buttonsDown & HidNpadButton_A) {
            debugMessage = "BUTTON 'A' DETECTED";
            return selectedIndex;
        }

        if (buttonsDown & HidNpadButton_Down) {
            selectedIndex = (selectedIndex + 1) % optionCount;
            debugMessage = "D-PAD DOWN";
        }

        if (buttonsDown & HidNpadButton_Up) {
            selectedIndex = (selectedIndex + optionCount - 1) % optionCount;
            debugMessage = "D-PAD UP";
        }

        if (buttonsDown & HidNpadButton_StickLDown) {
            selectedIndex = (selectedIndex + 1) % optionCount;
            debugMessage = "STICK DOWN";
        }

        if (buttonsDown & HidNpadButton_StickLUp) {
            selectedIndex = (selectedIndex + optionCount - 1) % optionCount;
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

                for (size_t i = 0; i < options.size(); i++) {
                    const SDL_Rect button = menuOptionRect(static_cast<int>(i));

                    if (touchX >= button.x &&
                        touchX <= button.x + button.w &&
                        touchY >= button.y &&
                        touchY <= button.y + button.h) {
                        selectedIndex = static_cast<int>(i);
                        return selectedIndex;
                    }
                }
            }
        }

        drawXPlayerBackdrop(renderer, 1280, 720);
        const XPlayerThemePalette& theme = xPlayerPalette(xPlayerCurrentTheme());
        const int sizePreset = getSavedInterfaceFontSizePreset();
        const char* fontPath = activeFontPathOrNull();

        const int fallbackTitleSize = scaleMenuFontSize(42, sizePreset, 40, 54);
        const int menuHeadingSize = scaleMenuFontSize(32, sizePreset, 30, 42);
        const int optionFontSize = scaleMenuFontSize(23, sizePreset, 22, 32);
        const int detailIconSize = scaleMenuFontSize(54, sizePreset, 48, 66);
        const int detailLabelSize = scaleMenuFontSize(13, sizePreset, 13, 20);
        const int detailTitleSize = scaleMenuFontSize(25, sizePreset, 24, 34);
        const int detailDescSize = scaleMenuFontSize(15, sizePreset, 15, 21);
        const int appletBannerSize = scaleMenuFontSize(18, sizePreset, 18, 26);
        const int appletBadgeSize = scaleMenuFontSize(27, sizePreset, 26, 36);
        const int footerHelpSize = scaleMenuFontSize(14, sizePreset, 14, 20);

        // Mantener el logo original y colocarlo en la cabecera izquierda.
        if (titleImageLoaded) {
            drawMainTitleImage(
                renderer,
                290,
                18,
                640,
                145
            );
        }
        else {
            drawUITextStyled(renderer, "XPLAYER", fontPath,
                             76, 80, fallbackTitleSize,
                             {120, 205, 255, 255}, true, UITextAlign::Left, -1);
        }

        drawUITextStyled(renderer, "MAIN MENU", fontPath,
                         menuX, 164, menuHeadingSize,
                         theme.accentBlue, true, UITextAlign::Left, -1);

        for (size_t i = 0; i < options.size(); i++) {
            const SDL_Rect button = menuOptionRect(static_cast<int>(i));
            const bool selected = static_cast<int>(i) == selectedIndex;
            if (selected) {
                drawXPlayerGradientRect(renderer, button,
                                        theme.darkBlue,
                                        theme.darkRed);
            } else {
                SDL_SetRenderDrawColor(renderer, 14, 21, 34, 245);
                SDL_RenderFillRect(renderer, &button);
            }

            if (selected) {
                drawXPlayerActiveFrame(renderer, button);
                SDL_Rect accent = {button.x + 5, button.y + 6, 4, button.h - 12};
                drawXPlayerGradientRect(renderer, accent,
                                        theme.accentBlue,
                                        theme.accentRed);
            } else {
                SDL_SetRenderDrawColor(renderer, 54, 68, 91, 255);
                SDL_RenderDrawRect(renderer, &button);
            }

            const int btnLabelY = button.y + std::max(8, (button.h - optionFontSize) / 2 - 2);
            drawUITextStyled(renderer, options[i].c_str(), fontPath,
                             button.x + 28, btnLabelY, optionFontSize,
                             selected ? SDL_Color{250, 252, 255, 255}
                                      : SDL_Color{205, 216, 233, 255},
                             selected, UITextAlign::Left, -1);
        }

        const SDL_Rect detailsPanel = {548, 202, 656, 392};
        // El panel de detalle no añade fondo: deja ver el fondo general del menú.
        drawXPlayerBrowserFrame(renderer, detailsPanel, 3);

        const char* detailIcon = selectedIndex == 0 ? ">"
                               : selectedIndex == 1 ? "S"
                               : selectedIndex == 2 ? "i"
                                                    : "X";
        SDL_Rect iconFrame = {594, 302, 112, 112};
        drawXPlayerGradientRect(renderer, iconFrame,
                                theme.darkBlue,
                                theme.darkRed);
        SDL_SetRenderDrawColor(renderer, theme.frameBlue.r,
                               theme.frameBlue.g, theme.frameBlue.b, 255);
        SDL_RenderDrawRect(renderer, &iconFrame);

        const int iconTextX = iconFrame.x + iconFrame.w / 2;
        const int iconTextY = iconFrame.y + std::max(8, (iconFrame.h - detailIconSize) / 2 - 3);
        drawUITextStyled(renderer, detailIcon, fontPath,
                         iconTextX, iconTextY, detailIconSize,
                         {245, 249, 255, 255}, true,
                         UITextAlign::CenterAtX, iconTextX);

        const int detailX = 752;
        drawUITextStyled(renderer, "SELECTED", fontPath,
                         detailX, 262, detailLabelSize,
                         {126, 177, 220, 255}, true, UITextAlign::Left, -1);

        const int detailTitleY = 286;
        drawUITextStyled(renderer, options[selectedIndex].c_str(), fontPath,
                         detailX, detailTitleY, detailTitleSize,
                         {245, 248, 255, 255}, true, UITextAlign::Left, -1);

        const char* detailLine1 = "";
        const char* detailLine2 = "";
        switch (selectedIndex) {
            case 0:
                detailLine1 = "Browse videos from Local";
                detailLine2 = "Storage, Network or USB.";
                break;
            case 1:
                detailLine1 = "Adjust playback and";
                detailLine2 = "application settings.";
                break;
            case 2:
                detailLine1 = "Project information and";
                detailLine2 = "version details for XPlayer.";
                break;
            default:
                detailLine1 = "Close XPlayer and return to";
                detailLine2 = "the Nintendo Switch Home menu.";
                break;
        }
        const int descStartY = detailTitleY + detailTitleSize + 14;
        const int descLineStep = std::max(24, detailDescSize + 6);
        drawUITextStyled(renderer, detailLine1, fontPath,
                         detailX, descStartY, detailDescSize,
                         {174, 189, 209, 255}, false, UITextAlign::Left, -1);
        drawUITextStyled(renderer, detailLine2, fontPath,
                         detailX, descStartY + descLineStep, detailDescSize,
                         {174, 189, 209, 255}, false, UITextAlign::Left, -1);

        SDL_Rect detailUnderline = {594, 492, 562, 2};
        drawXPlayerGradientRect(renderer, detailUnderline,
                                theme.accentBlue,
                                theme.accentRed);

        // Indicador persistente de Applet Mode y explicacion resumida.
        if (isApplet) {
            const SDL_Color appletWarningColor = {255, 70, 70, 255};
            const SDL_Color appletHintColor = {235, 155, 155, 255};

            drawUITextStyled(renderer,
                             "Limited memory - instability or crashes may occur",
                             fontPath, 640, 616, appletBannerSize,
                             appletHintColor, true, UITextAlign::CenterAtX, 640);

            const int badgeCenterX = 1070;
            const int badgeY = 652;
            const int badgeSpan = std::max(140, appletBadgeSize * 5);

            SDL_SetRenderDrawColor(renderer, 255, 50, 50, 255);
            SDL_Rect leftDot = {
                badgeCenterX - badgeSpan / 2 - 18,
                badgeY + std::max(6, appletBadgeSize / 3),
                10,
                10
            };
            SDL_RenderFillRect(renderer, &leftDot);

            drawUITextStyled(renderer, "applet mode", fontPath,
                             badgeCenterX, badgeY, appletBadgeSize,
                             appletWarningColor, true,
                             UITextAlign::CenterAtX, badgeCenterX);

            SDL_Rect rightDot = {
                badgeCenterX + badgeSpan / 2 + 8,
                badgeY + std::max(6, appletBadgeSize / 3),
                10,
                10
            };
            SDL_RenderFillRect(renderer, &rightDot);
        }

        drawUITextStyled(renderer, "A / RIGHT  Open     UP / DOWN  Navigate     +  Exit",
                         fontPath, 76, 681, footerHelpSize,
                         {160, 178, 202, 255}, false, UITextAlign::Left, -1);

        // Los mensajes de depuracion se dibujan desde DebugOverlay.
        drawMainMenuDebug(renderer, debugMessage, selectedIndex);

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    return 3;
}