#define ENABLE_DEBUG_OVERLAY 0

#include <cstdint>
#include <switch.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <string>
#include <stdio.h>
#include <string.h>

#include "UIFonts.h"
#include "DebugSupport.h"
#include "Config/Config.h"
#include "InterfaceConfig.h"
#include "Config/ConfigView.h"
#include "Config/InterfaceConfigView.h"
#include "Config/PlaybackConfigView.h"
#include "Config/AudioConfigView.h"
#include "Config/SubtitlesConfigView.h"
#include "About.h"
#include "FileBrowser/UsbBrowser.h"
#include "Network/SambaConnection.h"

extern const bool gEnableDebugOverlay = (ENABLE_DEBUG_OVERLAY != 0);

int showMainMenu(SDL_Renderer* renderer, PadState& pad);
int runPlayer(SDL_Renderer* renderer, PadState& pad);

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    appletSetCpuBoostMode(ApmCpuBoostMode_Normal);

    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengles2");
#if SDL_VERSION_ATLEAST(2, 0, 10)
    SDL_SetHint(SDL_HINT_RENDER_BATCHING, "0");
#endif
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");

    if (R_FAILED(romfsInit())) {
        SDL_Log("Could not mount RomFS");
        return -1;
    }

    const Result socketInitResult = socketInitializeDefault();
    if (R_FAILED(socketInitResult)) {
        SDL_Log("No se pudo inicializar la red (socketInitializeDefault): 0x%08X",
                static_cast<unsigned int>(socketInitResult));
    }
    const bool networkReady = R_SUCCEEDED(socketInitResult);
    setSambaNetworkReady(networkReady);

    if (SDL_Init(SDL_INIT_VIDEO |
                 SDL_INIT_AUDIO |
                 SDL_INIT_GAMECONTROLLER) < 0) {
        SDL_Log("Error en SDL_Init: %s", SDL_GetError());
        if (networkReady) socketExit();
        romfsExit();
        return -1;
    }

    if (!initFonts() || !initUIFonts()) {
        cleanupUIFonts();
        cleanupFonts();
        SDL_Quit();
        if (networkReady) socketExit();
        romfsExit();
        return -1;
    }

    applySavedInterfaceConfigOnStartup();

    SDL_Window* window = SDL_CreateWindow(
        "XPLAYER",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        1280,
        720,
        SDL_WINDOW_SHOWN
    );

    if (!window) {
        SDL_Log("Error creando ventana: %s", SDL_GetError());
        cleanupUIFonts();
        cleanupFonts();
        SDL_Quit();
        if (networkReady) socketExit();
        romfsExit();
        return -1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(
        window,
        -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
    );

    if (!renderer) {
        SDL_Log("Error creando renderer OpenGL ES: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        cleanupUIFonts();
        cleanupFonts();
        SDL_Quit();
        if (networkReady) socketExit();
        romfsExit();
        return -1;
    }

    SDL_RendererInfo rendererInfo = {};
    if (SDL_GetRendererInfo(renderer, &rendererInfo) != 0 ||
        !rendererInfo.name ||
        strstr(rendererInfo.name, "opengl") == nullptr) {
        SDL_Log("SDL no ha creado un renderer OpenGL ES. Renderer: %s",
                rendererInfo.name ? rendererInfo.name : "desconocido");

        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        cleanupUIFonts();
        cleanupFonts();
        SDL_Quit();
        if (networkReady) socketExit();
        romfsExit();
        return -1;
    }

    SDL_Log("SDL Renderer: %s", rendererInfo.name);

    SDL_GLContext glContext = SDL_GL_GetCurrentContext();
    if (!glContext) {
        SDL_Log("El renderer SDL no ha dejado un contexto OpenGL activo.");
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        cleanupUIFonts();
        cleanupFonts();
        SDL_Quit();
        if (networkReady) socketExit();
        romfsExit();
        return -1;
    }

    if (SDL_GL_MakeCurrent(window, glContext) != 0) {
        SDL_Log("No se pudo activar el contexto OpenGL: %s", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        cleanupUIFonts();
        cleanupFonts();
        SDL_Quit();
        if (networkReady) socketExit();
        romfsExit();
        return -1;
    }

    PadState pad;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);

    bool appRunning = true;
    int exitCode = 0;

    while (appRunning && appletMainLoop()) {
        if (SDL_GL_GetCurrentContext() != glContext &&
            SDL_GL_MakeCurrent(window, glContext) != 0) {
            SDL_Log("OpenGL context lost: %s", SDL_GetError());
            exitCode = -1;
            break;
        }

        const int choice = showMainMenu(renderer, pad);

        switch (choice) {
            case 0: {
                if (SDL_GL_MakeCurrent(window, glContext) != 0) {
                    SDL_Log("OpenGL context lost: %s", SDL_GetError());
                    exitCode = -1;
                    appRunning = false;
                    break;
                }
                const int playerResult = runPlayer(renderer, pad);

                if (playerResult < 0) {
                    SDL_Log("runPlayer devolvio un error fatal (%d), cerrando XPLAYER.", playerResult);
                    exitCode = playerResult;
                    appRunning = false;
                } else {
                    exitCode = playerResult;
                }
                break;
            }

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

    cleanupUIFonts();
    cleanupConfigViewFontCache();
    cleanupInterfaceConfigViewFontCache();
    cleanupPlaybackConfigViewFontCache();
    cleanupAudioConfigViewFontCache();
    cleanupSubtitlesConfigViewFontCache();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);

    cleanupFonts();

    SDL_Quit();

    shutdownUsbBrowser();

    if (networkReady) socketExit();
    romfsExit();

    return exitCode;
}