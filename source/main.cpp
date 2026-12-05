
#include <switch.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <string>

#include "UIFonts.h"
#include "DebugOverlay.h"
#include "Config.h"
#include "About.h"

// Funciones principales
int showMainMenu(SDL_Renderer* renderer, PadState& pad);
int runPlayer(SDL_Renderer* renderer, PadState& pad);

int main(int argc, char* argv[]) {
	appletSetCpuBoostMode(ApmCpuBoostMode_FastLoad);
    Result rc = romfsInit();

    if (SDL_Init(SDL_INIT_VIDEO |
                 SDL_INIT_AUDIO |
                 SDL_INIT_GAMECONTROLLER) < 0) {
        if (R_SUCCEEDED(rc)) {
            romfsExit();
        }
        return -1;
    }

    // Inicializar fuentes antiguas (DebugOverlay)
    initFonts();

    // Inicializar fuentes propias del programa
    if (!initUIFonts()) {
        cleanupUIFonts();
        cleanupFonts();
        SDL_Quit();

        if (R_SUCCEEDED(rc)) {
            romfsExit();
        }
        return -1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "MediaPlayer NX",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        1280,
        720,
        SDL_WINDOW_SHOWN
    );

    if (!window) {
        cleanupUIFonts();
        cleanupFonts();
        SDL_Quit();

        if (R_SUCCEEDED(rc)) {
            romfsExit();
        }
        return -1;
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");

	SDL_Renderer* renderer = SDL_CreateRenderer(
		window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
	);

    if (!renderer) {
        renderer = SDL_CreateRenderer(
            window, -1, SDL_RENDERER_SOFTWARE
        );
    }

    if (!renderer) {
        SDL_DestroyWindow(window);
        cleanupUIFonts();
        cleanupFonts();
        SDL_Quit();

        if (R_SUCCEEDED(rc)) {
            romfsExit();
        }
        return -1;
    }

    PadState pad;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);

    bool appRunning = true;
    int exitCode = 0;

    while (appRunning && appletMainLoop()) {
        const int choice = showMainMenu(renderer, pad);

        switch (choice) {
            case 0:
                exitCode = runPlayer(renderer, pad);
                break;

            case 1:
                showConfig(renderer, pad);
                break;

            case 2:
                showAbout(renderer, pad);
                break;

            case 3:
            default:
                appRunning = false;
                break;
        }
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);

    // Liberar fuentes propias del programa
    cleanupUIFonts();

    // Liberar fuentes antiguas y cerrar SDL_ttf
    cleanupFonts();

    SDL_Quit();

    if (R_SUCCEEDED(rc)) {
        romfsExit();
    }

    return exitCode;
}
