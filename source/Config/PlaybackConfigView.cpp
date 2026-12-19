#include "Config/PlaybackConfigView.h"
#include "Config/InterfaceConfig.h"
#include "Config/PlaybackConfig.h"
#include "XPlayerStyle.h"
#include "UIFonts.h"

#include <algorithm>

namespace {

constexpr int kAutoHideRowX = 326;
constexpr int kAutoHideRowY = 200;
constexpr int kAutoHideRowW = 850;
constexpr int kAutoHideBaseRowH = 74;
constexpr Uint32 kSaveLockDurationMs = 1000;

bool gAutoHideFocused = false;
bool gAutoHideInitialized = false;
int gSelectedAutoHideOption = XPlayerAutoHide4Sec;
bool gAutoHideSaved = false;
bool gAutoHideSaveAttempted = false;
bool gAutoHideDirty = false;
Uint32 gSaveLockUntilTick = 0;

int selectedAutoHideOption() {
    if (!gAutoHideInitialized) {
        gAutoHideInitialized = true;
        gSelectedAutoHideOption = playbackAutoHideOption();
    }
    return gSelectedAutoHideOption;
}

bool isSaveLockActive(Uint32 now) {
    if (gSaveLockUntilTick == 0)
        return false;
    if (static_cast<Sint32>(gSaveLockUntilTick - now) > 0)
        return true;
    gSaveLockUntilTick = 0;
    return false;
}

bool isSaveLockActive() {
    return isSaveLockActive(SDL_GetTicks());
}

void startSaveLock() {
    gSaveLockUntilTick = SDL_GetTicks() + kSaveLockDurationMs;
}

void commitAutoHideIfDirty() {
    if (!gAutoHideDirty)
        return;

    gAutoHideSaved = playbackSetAutoHideOption(gSelectedAutoHideOption);
    gAutoHideSaveAttempted = true;
    gAutoHideDirty = false;

    if (gAutoHideSaved)
        startSaveLock();
}

void stepAutoHideOption(int delta) {
    const int current = selectedAutoHideOption();
    const int next = (current + delta + XPlayerAutoHideCount) % XPlayerAutoHideCount;
    gSelectedAutoHideOption = next;
    gAutoHideDirty = true;
}

int scalePlaybackFontSize(int baseSize, int preset, int minSize, int maxSize) {
    int delta = 0;
    switch (preset) {
        case InterfaceFontSizeSmall:
            delta = -2;
            break;
        case InterfaceFontSizeLarge:
            delta = 5;
            break;
        case InterfaceFontSizeMedium:
        default:
            delta = 1;
            break;
    }
    return std::clamp(baseSize + delta, minSize, maxSize);
}

int scalePlaybackStatusFontSize(int preset) {
    switch (preset) {
        case InterfaceFontSizeSmall:
            return 12;
        case InterfaceFontSizeLarge:
            return 17;
        case InterfaceFontSizeMedium:
        default:
            return 14;
    }
}

SDL_Rect getAutoHideRowRect(int preset) {
    const int titleSize = scalePlaybackFontSize(19, preset, 16, 26);
    const int descSize = scalePlaybackFontSize(14, preset, 12, 20);
    const int neededH = 14 + titleSize + 6 + descSize + 14;
    const int h = std::max(kAutoHideBaseRowH, neededH);
    return {kAutoHideRowX, kAutoHideRowY, kAutoHideRowW, h};
}

SDL_Rect getAutoHideValueBoxRect(const SDL_Rect& rowRect, int preset) {
    const int boxW = (preset == InterfaceFontSizeLarge) ? 205 : 171;
    const int boxH = std::min(46, std::max(36, rowRect.h - 28));
    const int x = rowRect.x + rowRect.w - 18 - boxW;
    const int y = rowRect.y + (rowRect.h - boxH) / 2;
    return {x, y, boxW, boxH};
}

SDL_Rect getAutoHideStepBtnRect(const SDL_Rect& boxRect, bool isRight) {
    const int btnW = 36;
    const int x = isRight ? (boxRect.x + boxRect.w - btnW) : boxRect.x;
    return {x, boxRect.y, btnW, boxRect.h};
}

SDL_Rect getAutoHideValueInnerRect(const SDL_Rect& boxRect,
                                   const SDL_Rect& minusBtnRect,
                                   const SDL_Rect& plusBtnRect) {
    return {
        minusBtnRect.x + minusBtnRect.w,
        boxRect.y,
        std::max(0, boxRect.w - minusBtnRect.w - plusBtnRect.w),
        boxRect.h
    };
}

bool pointInRect(float x, float y, const SDL_Rect& r) {
    return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
}

} // namespace

bool playbackConfigViewHandleBack() {
    if (isSaveLockActive())
        return false;

    if (gAutoHideFocused) {
        gAutoHideFocused = false;
        commitAutoHideIfDirty();
        return false;
    }

    return true;
}

void handlePlaybackConfigViewInput(bool focused,
                                   u64 buttonsDown,
                                   bool left,
                                   bool right,
                                   bool up,
                                   bool down,
                                   bool& sidebarFocused) {
    if (isSaveLockActive())
        return;

    if (!focused) {
        if (gAutoHideFocused) {
            gAutoHideFocused = false;
            commitAutoHideIfDirty();
        }
        return;
    }

    if (!gAutoHideFocused) {
        if (left) {
            sidebarFocused = true;
            return;
        }
        if (down || up || right || (buttonsDown & HidNpadButton_A)) {
            selectedAutoHideOption();
            gAutoHideFocused = true;
            return;
        }
        return;
    }

    if (left) {
        stepAutoHideOption(-1);
        return;
    }

    if (right) {
        stepAutoHideOption(1);
        return;
    }

    if (up) {
        return;
    }

    if (down || (buttonsDown & HidNpadButton_A)) {
        gAutoHideFocused = false;
        commitAutoHideIfDirty();
    }
}

void handlePlaybackConfigViewTouch(float touchX,
                                   float touchY,
                                   bool& sidebarFocused) {
    if (isSaveLockActive())
        return;

    const int preset = getSavedInterfaceFontSizePreset();
    const SDL_Rect rowRect = getAutoHideRowRect(preset);
    const SDL_Rect boxRect = getAutoHideValueBoxRect(rowRect, preset);
    const SDL_Rect minusBtnRect = getAutoHideStepBtnRect(boxRect, false);
    const SDL_Rect plusBtnRect = getAutoHideStepBtnRect(boxRect, true);
    const SDL_Rect valueInnerRect = getAutoHideValueInnerRect(boxRect, minusBtnRect, plusBtnRect);

    if (pointInRect(touchX, touchY, rowRect)) {
        sidebarFocused = false;
        selectedAutoHideOption();

        if (pointInRect(touchX, touchY, minusBtnRect)) {
            stepAutoHideOption(-1);
            gAutoHideFocused = true;
        } else if (pointInRect(touchX, touchY, plusBtnRect)) {
            stepAutoHideOption(1);
            gAutoHideFocused = true;
        } else if (pointInRect(touchX, touchY, valueInnerRect)) {
            gAutoHideFocused = false;
            commitAutoHideIfDirty();
        } else {
            gAutoHideFocused = true;
        }
    } else if (gAutoHideFocused) {
        gAutoHideFocused = false;
        commitAutoHideIfDirty();
    }
}

void drawPlaybackConfigViewContent(SDL_Renderer* renderer,
                                   bool focused,
                                   const SDL_Color& textColor,
                                   const SDL_Color& mutedColor) {
    if (!renderer)
        return;

    const XPlayerThemePalette& palette = xPlayerPalette(xPlayerCurrentTheme());
    const int preset = getSavedInterfaceFontSizePreset();

    const SDL_Rect rowRect = getAutoHideRowRect(preset);
    const SDL_Rect boxRect = getAutoHideValueBoxRect(rowRect, preset);
    const SDL_Rect minusBtnRect = getAutoHideStepBtnRect(boxRect, false);
    const SDL_Rect plusBtnRect = getAutoHideStepBtnRect(boxRect, true);
    const SDL_Rect valueInnerRect = getAutoHideValueInnerRect(boxRect, minusBtnRect, plusBtnRect);

    const int titleSize = scalePlaybackFontSize(19, preset, 16, 26);
    const int descSize = scalePlaybackFontSize(14, preset, 12, 20);
    const int valueSize = scalePlaybackFontSize(17, preset, 14, 21);
    const int statusSize = scalePlaybackStatusFontSize(preset);

    const int titleY = rowRect.y + 13;
    const int descY = titleY + titleSize + 5;
    const int statusY = rowRect.y + rowRect.h + 16;

    SDL_SetRenderDrawColor(renderer, 16, 23, 38, 255);
    SDL_RenderFillRect(renderer, &rowRect);

    if (focused && gAutoHideFocused)
        drawXPlayerActiveFrame(renderer, rowRect);
    else
        drawXPlayerBrowserFrame(renderer, rowRect);

    const int labelLeftX = rowRect.x + 18;
    const int labelMaxRightX = std::max(labelLeftX + 60, boxRect.x - 14);
    const SDL_Rect labelClip = {
        labelLeftX,
        rowRect.y + 4,
        labelMaxRightX - labelLeftX,
        rowRect.h - 8
    };

    SDL_RenderSetClipRect(renderer, &labelClip);
    drawUIText(renderer, "Controls Auto-Hide",
               labelLeftX, titleY,
               titleSize, textColor, true);
    drawUIText(renderer, "HUD, sliders, speed & status timers",
               labelLeftX, descY,
               descSize, mutedColor, false);
    SDL_RenderSetClipRect(renderer, nullptr);

    if (focused && gAutoHideFocused) {
        drawXPlayerGradientRect(renderer, boxRect, palette.darkBlue, palette.darkRed);
    } else {
        SDL_SetRenderDrawColor(renderer, 28, 39, 62, 255);
        SDL_RenderFillRect(renderer, &boxRect);
    }

    SDL_SetRenderDrawColor(renderer, 36, 50, 78, 255);
    SDL_RenderFillRect(renderer, &minusBtnRect);
    SDL_RenderFillRect(renderer, &plusBtnRect);

    SDL_SetRenderDrawColor(renderer, palette.accentBlue.r,
                           palette.accentBlue.g, palette.accentBlue.b, 255);
    SDL_RenderDrawRect(renderer, &boxRect);
    SDL_RenderDrawRect(renderer, &minusBtnRect);
    SDL_RenderDrawRect(renderer, &plusBtnRect);

    const int btnTextY = boxRect.y + std::max(4, (boxRect.h - valueSize) / 2 - 1);
    drawUITextCenteredAt(renderer, "-", minusBtnRect.x + minusBtnRect.w / 2,
                         btnTextY, valueSize, textColor, true);
    drawUITextCenteredAt(renderer, "+", plusBtnRect.x + plusBtnRect.w / 2,
                         btnTextY, valueSize, textColor, true);

    const char* currentLabel = playbackAutoHideLabel(selectedAutoHideOption());
    const int valueY = valueInnerRect.y + std::max(4, (valueInnerRect.h - valueSize) / 2 - 1);
    const int boxCenterX = valueInnerRect.x + valueInnerRect.w / 2;

    SDL_RenderSetClipRect(renderer, &valueInnerRect);
    drawUITextCenteredAt(renderer, currentLabel, boxCenterX,
                         valueY, valueSize, palette.accentBlue, true);
    SDL_RenderSetClipRect(renderer, nullptr);

    const Uint32 now = SDL_GetTicks();
    const bool lockActive = isSaveLockActive(now);

    const char* statusText = lockActive
        ? "Auto-hide delay saved to SD card."
        : gAutoHideDirty
            ? "Unsaved change: tap value, press A, or exit (DOWN / B) to save."
            : !gAutoHideSaveAttempted
                ? "LEFT/RIGHT or -/+ to change, A or tap value to confirm."
                : gAutoHideSaved
                    ? "Auto-hide delay saved to SD card."
                    : "Applied for this session; SD save failed.";

    const SDL_Color statusColor = lockActive
        ? SDL_Color{70, 220, 145, 255}
        : mutedColor;

    drawUIText(renderer, statusText, rowRect.x, statusY,
               statusSize, statusColor, false);
}