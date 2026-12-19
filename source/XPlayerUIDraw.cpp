#include "XPlayerUIDraw.h"
#include "UIFonts.h"

void drawXPlayerGuideKey(SDL_Renderer* renderer,
                         const SDL_Rect& rect,
                         const char* label,
                         int textX,
                         int textY,
                         int fontSize) {
    if (!renderer)
        return;

    const SDL_Color keyFill = {42, 55, 75, 255};
    const SDL_Color keyBorder = {125, 145, 172, 255};
    const SDL_Color keyText = {240, 245, 252, 255};

    SDL_SetRenderDrawColor(renderer, keyFill.r, keyFill.g, keyFill.b, keyFill.a);
    SDL_RenderFillRect(renderer, &rect);

    SDL_SetRenderDrawColor(renderer, keyBorder.r, keyBorder.g, keyBorder.b, keyBorder.a);
    SDL_RenderDrawRect(renderer, &rect);

    if (label && label[0] != '\0') {
        drawUIText(renderer, label, textX, textY, fontSize, keyText, true);
    }
}

void drawXPlayerControlGuide(SDL_Renderer* renderer,
                             const XPlayerControlGuideConfig& config) {
    if (!renderer)
        return;

    const SDL_Color hintText = {175, 190, 210, 255};

    // originX / originY corresponden al botón superior ("^") de la cruceta.
    const int upX = config.originX;
    const int upY = config.originY + config.verticalOffset;

    const int leftX = upX - 17;
    const int centerX = upX;
    const int rightX = upX + 17;
    const int midY = upY + 17;
    const int downY = upY + 34;

    const int hintX = upX + 44;
    const int topHintY = upY + 2;
    const int midHintY = upY + 24;

    const int primaryBtnX = leftX;
    const int primaryBtnY = upY + 57;
    const int primaryHintX = primaryBtnX + 30;
    const int primaryHintY = primaryBtnY + 3;

    const int secondaryBtnX = leftX + 103;
    const int secondaryBtnY = primaryBtnY;
    const int secondaryHintX = secondaryBtnX + 30;
    const int secondaryHintY = primaryHintY;

    drawXPlayerGuideKey(renderer, {upX, upY, 17, 17}, "^", upX + 5, upY - 1, 14);
    drawXPlayerGuideKey(renderer, {leftX, midY, 17, 17}, "<", leftX + 5, midY - 1, 14);
    drawXPlayerGuideKey(renderer, {centerX, midY, 17, 17}, "+", centerX + 5, midY - 1, 14);
    drawXPlayerGuideKey(renderer, {rightX, midY, 17, 17}, ">", rightX + 5, midY - 1, 14);
    drawXPlayerGuideKey(renderer, {centerX, downY, 17, 17}, "v", centerX + 5, downY - 1, 14);

    if (config.verticalHint && config.verticalHint[0] != '\0') {
        drawUIText(renderer, config.verticalHint, hintX, topHintY, 14, hintText, false);
    }
    if (config.horizontalHint && config.horizontalHint[0] != '\0') {
        drawUIText(renderer, config.horizontalHint, hintX, midHintY, 14, hintText, false);
    }

    drawXPlayerGuideKey(renderer, {primaryBtnX, primaryBtnY, 24, 24},
                        config.primaryButton, primaryBtnX + 7, primaryBtnY + 3, 14);
    if (config.primaryHint && config.primaryHint[0] != '\0') {
        drawUIText(renderer, config.primaryHint, primaryHintX, primaryHintY, 14, hintText, false);
    }

    drawXPlayerGuideKey(renderer, {secondaryBtnX, secondaryBtnY, 24, 24},
                        config.secondaryButton, secondaryBtnX + 7, secondaryBtnY + 3, 14);
    if (config.secondaryHint && config.secondaryHint[0] != '\0') {
        drawUIText(renderer, config.secondaryHint, secondaryHintX, secondaryHintY, 14, hintText, false);
    }
}