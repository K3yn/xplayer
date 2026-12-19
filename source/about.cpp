
#include <switch.h>
#include <SDL2/SDL.h>
#include <algorithm>
#include <string>

#include "UIFonts.h"
#include "DebugOverlay.h"
#include "About.h"
#include "XPlayerStyle.h"
#include "xplayer_images.h"
#include "InterfaceConfig.h"
#include "UI/Icons/XPlayerIcons.h"

namespace {

int selectAboutPresetSize(int preset, int smallSize, int mediumSize, int largeSize) {
    switch (preset) {
        case InterfaceFontSizeSmall:
            return smallSize;
        case InterfaceFontSizeLarge:
            return largeSize;
        case InterfaceFontSizeMedium:
        default:
            return mediumSize;
    }
}

int aboutFallbackTitleFontSize(int preset) {
    return selectAboutPresetSize(preset, 40, 42, 44);
}

int aboutHeaderFontSize(int preset) {
    return selectAboutPresetSize(preset, 36, 38, 40);
}

int aboutTabFontSize(int preset) {
    return selectAboutPresetSize(preset, 20, 22, 24);
}

int aboutSectionHeadingFontSize(int preset) {
    return selectAboutPresetSize(preset, 20, 22, 24);
}

int aboutVersionFontSize(int preset) {
    return selectAboutPresetSize(preset, 18, 20, 22);
}

int aboutBodyFontSize(int preset) {
    return selectAboutPresetSize(preset, 16, 18, 20);
}

int aboutHintFontSize(int preset) {
    return selectAboutPresetSize(preset, 16, 18, 20);
}

int aboutDisclaimerTextFontSize(int preset) {
    return selectAboutPresetSize(preset, 14, 16, 18);
}

int aboutReqTextFontSize(int preset) {
    return selectAboutPresetSize(preset, 14, 16, 18);
}

const char* activeFontPathOrNull() {
    const std::string& activePath = getActiveUIFont();
    return activePath.empty() ? nullptr : activePath.c_str();
}

constexpr SDL_Rect kAboutExitRect = {1180, 638, 52, 52};

bool isInsideRect(float x, float y, const SDL_Rect& rect) {
    return x >= rect.x &&
           x <= rect.x + rect.w &&
           y >= rect.y &&
           y <= rect.y + rect.h;
}

} // namespace

void showAbout(SDL_Renderer* renderer, PadState& pad) {
    if (!renderer) {
        return;
    }

    padUpdate(&pad);
    u64 previousButtons = padGetButtons(&pad);

    const bool titleImageLoaded = loadXPlayerImages(renderer);

    struct ImageCleanup {
        ~ImageCleanup() {
            unloadXPlayerImages();
        }
    } imageCleanup;

    SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);

    // 0 = Credits, 1 = Disclaimer, 2 = Requirements.
    // 3 = Exit.
    int selectedTab = 0;
    bool exitSelected = false;

    constexpr int tabsX = 190;
    constexpr int tabsY = 245;
    constexpr int tabWidth = 289;
    constexpr int tabHeight = 55;
    constexpr int tabGap = 16;

    while (appletMainLoop()) {
        padUpdate(&pad);

        const u64 buttons = padGetButtons(&pad);
        const u64 buttonsDown = buttons & ~previousButtons;
        previousButtons = buttons;

        // B vuelve directamente al menú principal.
        if (buttonsDown & HidNpadButton_B)
            return;

        // Navegación entre las pestañas y Exit.
        if (buttonsDown & HidNpadButton_Left) {
            if (exitSelected) {
                exitSelected = false;
                selectedTab = 2;
            } else if (selectedTab > 0) {
                --selectedTab;
            }
        }

        if (buttonsDown & HidNpadButton_Right) {
            if (exitSelected) {
                // Ya estamos en Exit.
            } else if (selectedTab < 2) {
                ++selectedTab;
            } else {
                exitSelected = true;
            }
        }

        if (buttonsDown & HidNpadButton_L) {
            selectedTab = 0;
            exitSelected = false;
        }

        if (buttonsDown & HidNpadButton_R) {
            selectedTab = 2;
            exitSelected = false;
        }

        // A activa la opción seleccionada.
        if (buttonsDown & HidNpadButton_A) {
            if (exitSelected)
                return;
        }

        SDL_Event event;

        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT)
                return;

            if (event.type == SDL_MOUSEBUTTONDOWN ||
                event.type == SDL_FINGERDOWN) {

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

                // Pulsar Exit vuelve al menú principal.
                if (isInsideRect(touchX, touchY, kAboutExitRect))
                    return;

                // Selección táctil de las tres pestañas.
                if (touchY >= tabsY &&
                    touchY <= tabsY + tabHeight) {

                    for (int i = 0; i < 3; ++i) {
                        const int left = tabsX + i * (tabWidth + tabGap);

                        if (touchX >= left &&
                            touchX <= left + tabWidth) {
                            selectedTab = i;
                            exitSelected = false;
                            break;
                        }
                    }
                }
            }
        }

        const int sizePreset = getSavedInterfaceFontSizePreset();
        const char* fontPath = activeFontPathOrNull();

        const int headerFontSize = aboutHeaderFontSize(sizePreset);
        const int fallbackTitleSize = aboutFallbackTitleFontSize(sizePreset);
        const int tabFontSize = aboutTabFontSize(sizePreset);
        const int reqTabFontSize = aboutTabFontSize(sizePreset);
        const int sectionHeadingSize = aboutSectionHeadingFontSize(sizePreset);
        const int bodyTextSize = aboutBodyFontSize(sizePreset);
        const int disclaimerTextSize = aboutDisclaimerTextFontSize(sizePreset);
        const int reqTextSize = aboutReqTextFontSize(sizePreset);
        const int versionFontSize = aboutVersionFontSize(sizePreset);
        const int hintFontSize = aboutHintFontSize(sizePreset);

        drawXPlayerBackdrop(renderer, 1280, 720);

        const XPlayerThemePalette& theme =
            xPlayerPalette(xPlayerCurrentTheme());

        drawXPlayerBrowserFrame(renderer, {24, 16, 1232, 688}, 5);

        drawUITextStyled(renderer, "ABOUT", fontPath,
                         70, 58, headerFontSize,
                         theme.accentBlue, true, UITextAlign::Left, -1);

        if (titleImageLoaded) {
            drawMainTitleImage(renderer, 640, 75, 420, 95);
        } else {
            const SDL_Color titleColor = {144, 238, 144, 255};

            drawUITextStyled(renderer, "XPLAYER", fontPath,
                             640, 62, fallbackTitleSize,
                             titleColor, true,
                             UITextAlign::CenterAtX, 640);
        }

        const SDL_Rect panelRect = {160, 220, 960, 390};

        SDL_SetRenderDrawColor(renderer, 24, 32, 48, 255);
        SDL_RenderFillRect(renderer, &panelRect);

        drawXPlayerBrowserFrame(renderer, panelRect, 4);

        const SDL_Rect tabs[3] = {
            {tabsX, tabsY, tabWidth, tabHeight},
            {tabsX + (tabWidth + tabGap), tabsY, tabWidth, tabHeight},
            {tabsX + (tabWidth + tabGap) * 2, tabsY, tabWidth, tabHeight}
        };

        for (int i = 0; i < 3; ++i) {
            if (i == selectedTab && !exitSelected) {
                drawXPlayerGradientRect(renderer, tabs[i],
                                        theme.darkBlue, theme.darkRed);
                drawXPlayerActiveFrame(renderer, tabs[i]);
            } else {
                SDL_SetRenderDrawColor(renderer, 30, 40, 60, 255);
                SDL_RenderFillRect(renderer, &tabs[i]);

                drawXPlayerBrowserFrame(renderer, tabs[i], 2);
            }
        }

        const SDL_Color tabTextColor = {235, 240, 248, 255};

        const int tabLabelY =
            tabsY + std::max(8, (tabHeight - tabFontSize) / 2 - 2);

        const int reqLabelY =
            tabsY + std::max(8, (tabHeight - reqTabFontSize) / 2 - 2);

        drawUITextStyled(renderer, "CREDITS", fontPath,
                         tabs[0].x + tabWidth / 2, tabLabelY, tabFontSize,
                         tabTextColor, true,
                         UITextAlign::CenterAtX,
                         tabs[0].x + tabWidth / 2);

        drawUITextStyled(renderer, "DISCLAIMER", fontPath,
                         tabs[1].x + tabWidth / 2, tabLabelY, tabFontSize,
                         tabTextColor, true,
                         UITextAlign::CenterAtX,
                         tabs[1].x + tabWidth / 2);

        drawUITextStyled(renderer, "REQUIREMENTS", fontPath,
                         tabs[2].x + tabWidth / 2, reqLabelY, reqTabFontSize,
                         tabTextColor, true,
                         UITextAlign::CenterAtX,
                         tabs[2].x + tabWidth / 2);

        SDL_Rect headingRule = {190, 312, 900, 3};

        drawXPlayerGradientRect(renderer, headingRule,
                                theme.accentBlue, theme.accentRed);

        const SDL_Color contentColor = {210, 218, 230, 255};
        const SDL_Color headingColor = theme.accentBlue;

        if (selectedTab == 0) {
            int y = 354;

            const int headGap = std::max(20, sectionHeadingSize + 2);
            const int bodyGap = std::max(20, bodyTextSize + 3);
            const int blockGap = std::max(5, bodyTextSize / 4);

            drawUITextStyled(renderer, "PROJECT DEVELOPER", fontPath,
                             640, y, sectionHeadingSize,
                             headingColor, true,
                             UITextAlign::CenterAtX, 640);

            y += headGap;

            drawUITextStyled(renderer, "XPLAYER - Developed by K3yn.", fontPath,
                             640, y, bodyTextSize,
                             contentColor, false,
                             UITextAlign::CenterAtX, 640);

            y += bodyGap + blockGap;

            drawUITextStyled(renderer, "TECHNOLOGIES", fontPath,
                             640, y, sectionHeadingSize,
                             headingColor, true,
                             UITextAlign::CenterAtX, 640);

            y += headGap;

            drawUITextStyled(renderer,
                             "devkitPro / libnx   -   SDL2   -   FFmpeg   -   libmpv",
                             fontPath, 640, y, bodyTextSize,
                             contentColor, false,
                             UITextAlign::CenterAtX, 640);

            y += bodyGap + blockGap;

            drawUITextStyled(renderer, "SPECIAL THANKS", fontPath,
                             640, y, sectionHeadingSize,
                             headingColor, true,
                             UITextAlign::CenterAtX, 640);

            y += headGap;

            drawUITextStyled(renderer,
                             "The Nintendo Switch homebrew community.",
                             fontPath, 640, y, bodyTextSize,
                             contentColor, false,
                             UITextAlign::CenterAtX, 640);

            y += bodyGap;

            drawUITextStyled(renderer,
                             "The developers and maintainers of the open-source libraries",
                             fontPath, 640, y, bodyTextSize,
                             contentColor, false,
                             UITextAlign::CenterAtX, 640);

            y += bodyGap;

            drawUITextStyled(renderer,
                             "used by XPLAYER, and AI tools for assistance during development.",
                             fontPath, 640, y, bodyTextSize,
                             contentColor, false,
                             UITextAlign::CenterAtX, 640);
        }
        else if (selectedTab == 1) {
            const char* disclaimerLines[] = {
                "XPLAYER is an independent homebrew multimedia player",
                "for Nintendo Switch.",
                "Developed with the assistance of Artificial Intelligence",
                "(AI) tools for coding, problem-solving and debugging.",
                "The ideas, decisions, integration and direction belong",
                "to its developer. AI is a development assistant,",
                "not a replacement for human creativity and supervision.",
                "Provided as is, without guarantees of functionality",
                "or compatibility."
            };

            const int lineCount =
                sizeof(disclaimerLines) / sizeof(disclaimerLines[0]);

            const int lineStep = std::max(20, disclaimerTextSize + 2);

            for (int i = 0; i < lineCount; ++i) {
                drawUITextStyled(renderer, disclaimerLines[i], fontPath,
                                 640, 362 + i * lineStep, disclaimerTextSize,
                                 contentColor, false,
                                 UITextAlign::CenterAtX, 640);
            }
        }
        else {
            const int reqHeadingY = 358;

            drawUITextStyled(renderer,
                             "TITLE OVERRIDE IS STRONGLY RECOMMENDED",
                             fontPath, 640, reqHeadingY, sectionHeadingSize,
                             headingColor, true,
                             UITextAlign::CenterAtX, 640);

            const char* requirementLines[] = {
                "Applet Mode has limited available system memory.",
                "High-resolution videos and demanding media files may",
                "exceed available resources and cause crashes or errors.",
                "",
                "For the best experience, use Title Override via an",
                "installed forwarder or Homebrew Menu from a game with R."
            };

            const int lineCount =
                sizeof(requirementLines) / sizeof(requirementLines[0]);

            const int lineStep = std::max(21, reqTextSize + 3);

            const int listStartY =
                reqHeadingY + std::max(24, sectionHeadingSize + 5);

            for (int i = 0; i < lineCount; ++i) {
                if (requirementLines[i][0] == '\0')
                    continue;

                drawUITextStyled(renderer, requirementLines[i], fontPath,
                                 640, listStartY + i * lineStep, reqTextSize,
                                 contentColor, false,
                                 UITextAlign::CenterAtX, 640);
            }
        }

        const SDL_Color versionColor = {170, 185, 205, 255};

        drawUITextStyled(renderer, "Version 0.3", fontPath,
                         640, 622, versionFontSize,
                         versionColor, false,
                         UITextAlign::CenterAtX, 640);

        // Icono Exit: esquina inferior derecha.
        SDL_SetRenderDrawColor(renderer, 16, 23, 38, 255);
        SDL_RenderFillRect(renderer, &kAboutExitRect);

        if (exitSelected) {
            drawXPlayerActiveFrame(renderer, kAboutExitRect);
        } else {
            drawXPlayerBrowserFrame(renderer, kAboutExitRect, 2);
        }

        const SDL_Rect aboutExitIconRect = {
            kAboutExitRect.x + 4,
            kAboutExitRect.y + 4,
            kAboutExitRect.w - 8,
            kAboutExitRect.h - 8
        };

        drawXPlayerExitIcon(renderer, aboutExitIconRect, exitSelected);

        const SDL_Color hintColor = {255, 255, 255, 255};

        drawUITextStyled(renderer,
                         "LEFT / RIGHT or L / R to change tab   -   A to select   -   B to return",
                         fontPath, 640, 660, hintFontSize,
                         hintColor, false,
                         UITextAlign::CenterAtX, 640);

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }
}
