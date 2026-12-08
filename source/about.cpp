#include <switch.h>
#include <SDL2/SDL.h>

#include "UIFonts.h"
#include "DebugOverlay.h"
#include "About.h"
#include "xplayer_images.h"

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

    // 0 = Credits, 1 = Disclaimer, 2 = System Requirements.
    int selectedTab = 0;

    while (appletMainLoop()) {
        padUpdate(&pad);
        const u64 buttons = padGetButtons(&pad);
        const u64 buttonsDown = buttons & ~previousButtons;
        previousButtons = buttons;

        if (buttonsDown & HidNpadButton_B)
            return;

        if (buttonsDown & HidNpadButton_Left)
            selectedTab = (selectedTab + 2) % 3;

        if (buttonsDown & HidNpadButton_Right)
            selectedTab = (selectedTab + 1) % 3;

        if (buttonsDown & HidNpadButton_L)
            selectedTab = 0;

        if (buttonsDown & HidNpadButton_R)
            selectedTab = 2;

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

                const int tabsX = 190;
                const int tabsY = 245;
                const int tabWidth = 300;
                const int tabHeight = 55;

                if (touchY >= tabsY && touchY <= tabsY + tabHeight) {
                    for (int i = 0; i < 3; ++i) {
                        const int left = tabsX + i * tabWidth;
                        if (touchX >= left && touchX <= left + tabWidth) {
                            selectedTab = i;
                            break;
                        }
                    }
                }
            }
        }

        SDL_SetRenderDrawColor(renderer, 15, 20, 32, 255);
        SDL_RenderClear(renderer);

        if (titleImageLoaded) {
            drawMainTitleImage(renderer, 640, 75, 420, 95);
        } else {
            const SDL_Color titleColor = {144, 238, 144, 255};
            drawUITextCentered(
                renderer,
                "XPLAYER",
                65,
                51,
                titleColor,
                true
            );
        }

        const SDL_Rect panelRect = {160, 220, 960, 390};
        SDL_SetRenderDrawColor(renderer, 24, 32, 48, 255);
        SDL_RenderFillRect(renderer, &panelRect);

        SDL_SetRenderDrawColor(renderer, 65, 85, 115, 255);
        SDL_RenderDrawRect(renderer, &panelRect);

        const int tabsX = 190;
        const int tabsY = 245;
        const int tabWidth = 300;
        const int tabHeight = 55;

        const SDL_Rect tabs[3] = {
            {tabsX, tabsY, tabWidth, tabHeight},
            {tabsX + tabWidth, tabsY, tabWidth, tabHeight},
            {tabsX + tabWidth * 2, tabsY, tabWidth, tabHeight}
        };

        for (int i = 0; i < 3; ++i) {
            if (i == selectedTab)
                SDL_SetRenderDrawColor(renderer, 40, 110, 200, 255);
            else
                SDL_SetRenderDrawColor(renderer, 30, 40, 60, 255);

            SDL_RenderFillRect(renderer, &tabs[i]);
            SDL_SetRenderDrawColor(renderer, 65, 85, 115, 255);
            SDL_RenderDrawRect(renderer, &tabs[i]);
        }

        const SDL_Color tabTextColor = {255, 255, 255, 255};
        // Etiquetas de las tres pestanas.
        drawUIText(renderer, "CREDITS", tabsX + 88, tabsY + 12, 28,
                   tabTextColor, true);
        drawUIText(renderer, "DISCLAIMER", tabsX + tabWidth + 58,
                   tabsY + 12, 28, tabTextColor, true);
        drawUIText(renderer, "SYSTEM REQUIREMENTS",
                   tabsX + tabWidth * 2 + 14, tabsY + 15, 21,
                   tabTextColor, true);

        const SDL_Color contentColor = {210, 218, 230, 255};
        const SDL_Color headingColor = {90, 190, 255, 255};

        if (selectedTab == 0) {
            drawUITextCentered(renderer, "PROJECT DEVELOPER", 325, 24,
                               headingColor, true);
            drawUITextCentered(renderer, "XPLAYER - Developed by K3yn.",
                               350, 22, contentColor, false);

            drawUITextCentered(renderer, "TECHNOLOGIES", 385, 24,
                               headingColor, true);
            drawUITextCentered(
                renderer,
                "devkitPro / libnx   -   SDL2   -   FFmpeg   -   libmpv",
                410, 22, contentColor, false
            );

            drawUITextCentered(renderer, "SPECIAL THANKS", 445, 24,
                               headingColor, true);
            drawUITextCentered(
                renderer,
                "The Nintendo Switch homebrew community.",
                470, 21, contentColor, false
            );
            drawUITextCentered(
                renderer,
                "The developers and maintainers of the open-source libraries",
                493, 21, contentColor, false
            );
            drawUITextCentered(
                renderer,
                "used by XPLAYER, and AI tools for assistance during development.",
                516, 21, contentColor, false
            );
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

            for (int i = 0; i < lineCount; ++i) {
                drawUITextCentered(
                    renderer,
                    disclaimerLines[i],
                    340 + i * 28,
                    23,
                    contentColor,
                    false
                );
            }
        }
        else {
            drawUITextCentered(
                renderer,
                "APPLICATION MODE IS STRONGLY RECOMMENDED",
                320, 24, headingColor, true
            );

            const char* requirementLines[] = {
                "Applet Mode has limited available system memory.",
                "High-resolution videos and demanding media files",
                "may exceed the available resources and cause",
                "playback instability, errors or application crashes.",
                "In rare cases, the console may become unstable",
                "or stop responding.",
                "",
                "For the best experience, launch XPLAYER in Application Mode.",
                "Use an installed forwarder, or open the Homebrew Menu",
                "from a game while holding R."
            };

            const int lineCount =
                sizeof(requirementLines) / sizeof(requirementLines[0]);

            for (int i = 0; i < lineCount; ++i) {
                if (requirementLines[i][0] == '\0')
                    continue;

                drawUITextCentered(
                    renderer,
                    requirementLines[i],
                    355 + i * 24,
                    20,
                    contentColor,
                    false
                );
            }
        }

        const SDL_Color versionColor = {170, 185, 205, 255};
        drawUITextCentered(renderer, "Version 0.1", 625, 24,
                           versionColor, false);

        const SDL_Color hintColor = {255, 255, 255, 255};
        drawUITextCentered(
            renderer,
            "LEFT / RIGHT or L / R to change tab   -   B to return",
            675, 20, hintColor, false
        );

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }
}
