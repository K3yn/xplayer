
#define ENABLE_DEBUG_MESSAGES 0

#include <cstdint>
#include <switch.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <string>
#include <stdio.h>
#include <string.h>

#include "UIFonts.h"
#include "DebugOverlay.h"
#include "Config.h"
#include "About.h"

// Interruptor global para los mensajes de debug del menú y FileBrowser.
extern const bool gEnableDebugMessages = (ENABLE_DEBUG_MESSAGES != 0);

// Funciones principales
int showMainMenu(SDL_Renderer* renderer, PadState& pad);
int runPlayer(SDL_Renderer* renderer, PadState& pad);

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    // FastLoad limita la GPU al minimo; XPLAYER usa OpenGL para presentar video.
    appletSetCpuBoostMode(ApmCpuBoostMode_Normal);

    // Inicializar RomFS.
    romfsInit();

    if (SDL_Init(SDL_INIT_VIDEO |
                 SDL_INIT_AUDIO |
                 SDL_INIT_GAMECONTROLLER) < 0) {
        return -1;
    }

    // Inicializar fuentes antiguas (DebugOverlay)
    initFonts();

    // Inicializar fuentes propias del programa
    if (!initUIFonts()) {
        cleanupUIFonts();
        cleanupFonts();
        SDL_Quit();
        return -1;
    }

    // Forzar el renderer OpenGL ES de SDL antes de crear el renderer.
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengles2");
#if SDL_VERSION_ATLEAST(2, 0, 10)
    SDL_SetHint(SDL_HINT_RENDER_BATCHING, "0");
#endif
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");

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
        return -1;
    }

    // SDL crea y administra el contexto OpenGL ES interno de este renderer.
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
        return -1;
    }

    if (SDL_GL_MakeCurrent(window, glContext) != 0) {
        SDL_Log("No se pudo activar el contexto OpenGL: %s", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        cleanupUIFonts();
        cleanupFonts();
        SDL_Quit();
        return -1;
    }

    PadState pad;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);

    bool appRunning = true;
    int exitCode = 0;

    while (appRunning && appletMainLoop()) {
        SDL_GL_MakeCurrent(window, glContext);

        const int choice = showMainMenu(renderer, pad);

        switch (choice) {
            case 0:
                SDL_GL_MakeCurrent(window, glContext);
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

    // Liberar renderer y ventana
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);

    // Liberar fuentes propias del programa
    cleanupUIFonts();

    // Liberar fuentes antiguas y cerrar SDL_ttf
    cleanupFonts();

    SDL_Quit();

    return exitCode;
}
