#include "DebugMsgs.h"
#include "UIFonts.h"

extern const bool gEnableDebugMessages;

// ============================================================
// MENSAJES DE DEPURACION DEL MENU PRINCIPAL Y FILE BROWSER
// ============================================================

void drawMainMenuDebug(
    SDL_Renderer* renderer,
    const std::string& message,
    int selectedIndex
) {
    if (!gEnableDebugMessages || !renderer) return;

    const SDL_Color debugColor = {255, 220, 80, 255};

    const std::string debugText = "MAIN DEBUG: " + message;
    drawUIText(renderer, debugText.c_str(), 30, 690, 20, debugColor);

    const std::string indexText = "INDEX: " + std::to_string(selectedIndex);
    drawUIText(renderer, indexText.c_str(), 1000, 690, 20, debugColor);
}

void drawFileBrowserDebug(
    SDL_Renderer* renderer,
    const std::string& message,
    int selectedIndex,
    int totalItems
) {
    if (!gEnableDebugMessages || !renderer) return;

    const SDL_Color debugColor = {255, 220, 80, 255};

    const std::string debugText = "DEBUG: " + message;
    drawUIText(renderer, debugText.c_str(), 30, 690, 20, debugColor);

    const std::string indexText =
        "INDEX: " + std::to_string(selectedIndex) + "/" +
        std::to_string(totalItems);

    drawUIText(renderer, indexText.c_str(), 1000, 690, 20, debugColor);
}

void drawDebugStatusMessage(
    SDL_Renderer* renderer,
    const std::string& message,
    SDL_Color color
) {
    if (!gEnableDebugMessages || !renderer) return;

    const std::string debugText = "DEBUG: " + message;
    drawUIText(renderer, debugText.c_str(), 30, 650, 20, color);
}