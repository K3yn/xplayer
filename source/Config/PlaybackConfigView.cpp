#include "Config/PlaybackConfigView.h"
#include "Config/InterfaceConfig.h"
#include "Config/PlaybackConfig.h"
#include "Config/SettingsContentClip.h"
#include "XPlayerStyle.h"
#include "UIFonts.h"

#include <algorithm>
#include <string>
#include <vector>

namespace {

constexpr int kAutoHideRowX = 285;
constexpr int kAutoHideRowY = 220;
constexpr int kAutoHideRowW = 936;
constexpr int kAutoHideBaseRowH = 74;

int playbackRowStepY(int preset) {
    switch (preset) {
        case InterfaceFontSizeSmall: return 136;
        case InterfaceFontSizeLarge:  return 170;
        case InterfaceFontSizeMedium:
        default: return 152;
    }
}

int playbackRowY(int preset, int rowIndex) {
    return kAutoHideRowY + playbackRowStepY(preset) * rowIndex;
}
constexpr int kRightMargin = 20;
constexpr int kStepBtnW = 36;
constexpr int kValueHorizontalPad = 18;
constexpr int kStatusGapY = 4;
constexpr Uint32 kSaveLockDurationMs = 1500;

constexpr int kVisibleTopY = SettingsLayout::kContentClipTop;
constexpr int kVisibleBottomY = SettingsLayout::kContentClipBottom;
constexpr int kTopHeaderGap = 24;
constexpr SDL_Rect kPlaybackContentClip = SettingsLayout::kContentClip;

bool gAutoHideFocused = false;
bool gAutoHideInitialized = false;
int gSelectedAutoHideOption = XPlayerAutoHide4Sec;
bool gAutoHideSaved = false;
bool gAutoHideSaveAttempted = false;
bool gAutoHideDirty = false;
Uint32 gSaveLockUntilTick = 0;

bool gEndActionFocused = false;
bool gEndActionInitialized = false;
int gSelectedEndAction = XPlayerEndActionReturnBrowser;
bool gEndActionSaved = false;
bool gEndActionSaveAttempted = false;
bool gEndActionDirty = false;
Uint32 gEndActionSaveLockUntilTick = 0;

bool gResumePlaybackFocused = false;
bool gResumePlaybackInitialized = false;
bool gSelectedResumePlayback = true;
bool gResumePlaybackSaved = false;
bool gResumePlaybackSaveAttempted = false;
bool gResumePlaybackDirty = false;
Uint32 gResumePlaybackSaveLockUntilTick = 0;

bool gAspectRatioFocused = false;
bool gAspectRatioInitialized = false;
int gSelectedAspectRatio = XPlayerAspectAuto;
bool gAspectRatioSaved = false;
bool gAspectRatioSaveAttempted = false;
bool gAspectRatioDirty = false;
Uint32 gAspectRatioSaveLockUntilTick = 0;

bool gStatusOverlayFocused = false;
bool gStatusOverlayInitialized = false;
int gSelectedStatusOverlay = XPlayerStatusOverlayAutoHide;
bool gStatusOverlaySaved = false;
bool gStatusOverlaySaveAttempted = false;
bool gStatusOverlayDirty = false;
Uint32 gStatusOverlaySaveLockUntilTick = 0;

bool gHudWidthFocused = false;
bool gHudWidthInitialized = false;
int gSelectedHudWidth = XPlayerHudWidthNormal;
bool gHudWidthSaved = false;
bool gHudWidthSaveAttempted = false;
bool gHudWidthDirty = false;
Uint32 gHudWidthSaveLockUntilTick = 0;

bool gVideoRotationFocused = false;
bool gVideoRotationInitialized = false;
int gSelectedVideoRotation = XPlayerVideoRotationOff;
bool gVideoRotationSaved = false;
bool gVideoRotationSaveAttempted = false;
bool gVideoRotationDirty = false;
Uint32 gVideoRotationSaveLockUntilTick = 0;

int gScrollY = 0;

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

void startSaveLock() {
    gSaveLockUntilTick = SDL_GetTicks() + kSaveLockDurationMs;
}

int selectedEndAction() {
    if (!gEndActionInitialized) {
        gEndActionInitialized = true;
        gSelectedEndAction = playbackEndAction();
    }
    return gSelectedEndAction;
}

bool isEndActionSaveLockActive(Uint32 now) {
    if (gEndActionSaveLockUntilTick == 0)
        return false;
    if (static_cast<Sint32>(gEndActionSaveLockUntilTick - now) > 0)
        return true;
    gEndActionSaveLockUntilTick = 0;
    return false;
}

void startEndActionSaveLock() {
    gEndActionSaveLockUntilTick = SDL_GetTicks() + kSaveLockDurationMs;
}

bool selectedResumePlayback() {
    if (!gResumePlaybackInitialized) {
        gResumePlaybackInitialized = true;
        gSelectedResumePlayback = playbackResumeEnabled();
    }
    return gSelectedResumePlayback;
}

bool isResumePlaybackSaveLockActive(Uint32 now) {
    if (gResumePlaybackSaveLockUntilTick == 0)
        return false;
    if (static_cast<Sint32>(gResumePlaybackSaveLockUntilTick - now) > 0)
        return true;
    gResumePlaybackSaveLockUntilTick = 0;
    return false;
}

void startResumePlaybackSaveLock() {
    gResumePlaybackSaveLockUntilTick = SDL_GetTicks() + kSaveLockDurationMs;
}

int selectedAspectRatio() {
    if (!gAspectRatioInitialized) {
        gAspectRatioInitialized = true;
        gSelectedAspectRatio = playbackAspectRatio();
    }
    return gSelectedAspectRatio;
}

bool isAspectRatioSaveLockActive(Uint32 now) {
    if (gAspectRatioSaveLockUntilTick == 0)
        return false;
    if (static_cast<Sint32>(gAspectRatioSaveLockUntilTick - now) > 0)
        return true;
    gAspectRatioSaveLockUntilTick = 0;
    return false;
}

void startAspectRatioSaveLock() {
    gAspectRatioSaveLockUntilTick = SDL_GetTicks() + kSaveLockDurationMs;
}

int selectedStatusOverlay() {
    if (!gStatusOverlayInitialized) {
        gStatusOverlayInitialized = true;
        gSelectedStatusOverlay = playbackStatusOverlayMode();
    }
    return gSelectedStatusOverlay;
}

bool isStatusOverlaySaveLockActive(Uint32 now) {
    if (gStatusOverlaySaveLockUntilTick == 0)
        return false;
    if (static_cast<Sint32>(gStatusOverlaySaveLockUntilTick - now) > 0)
        return true;
    gStatusOverlaySaveLockUntilTick = 0;
    return false;
}

void startStatusOverlaySaveLock() {
    gStatusOverlaySaveLockUntilTick = SDL_GetTicks() + kSaveLockDurationMs;
}

int selectedHudWidth() {
    if (!gHudWidthInitialized) {
        gHudWidthInitialized = true;
        gSelectedHudWidth = playbackHudWidth();
    }
    return gSelectedHudWidth;
}

bool isHudWidthSaveLockActive(Uint32 now) {
    if (gHudWidthSaveLockUntilTick == 0)
        return false;
    if (static_cast<Sint32>(gHudWidthSaveLockUntilTick - now) > 0)
        return true;
    gHudWidthSaveLockUntilTick = 0;
    return false;
}

void startHudWidthSaveLock() {
    gHudWidthSaveLockUntilTick = SDL_GetTicks() + kSaveLockDurationMs;
}

int selectedVideoRotation() {
    if (!gVideoRotationInitialized) {
        gVideoRotationInitialized = true;
        gSelectedVideoRotation = playbackVideoRotation();
    }
    return gSelectedVideoRotation;
}

bool isVideoRotationSaveLockActive(Uint32 now) {
    if (gVideoRotationSaveLockUntilTick == 0)
        return false;
    if (static_cast<Sint32>(gVideoRotationSaveLockUntilTick - now) > 0)
        return true;
    gVideoRotationSaveLockUntilTick = 0;
    return false;
}

void startVideoRotationSaveLock() {
    gVideoRotationSaveLockUntilTick = SDL_GetTicks() + kSaveLockDurationMs;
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

void commitEndActionIfDirty() {
    if (!gEndActionDirty)
        return;

    gEndActionSaved = playbackSetEndAction(gSelectedEndAction);
    gEndActionSaveAttempted = true;
    gEndActionDirty = false;

    if (gEndActionSaved)
        startEndActionSaveLock();
}

void commitResumePlaybackIfDirty() {
    if (!gResumePlaybackDirty)
        return;

    gResumePlaybackSaved =
        playbackSetResumeEnabled(gSelectedResumePlayback);
    gResumePlaybackSaveAttempted = true;
    gResumePlaybackDirty = false;

    if (gResumePlaybackSaved)
        startResumePlaybackSaveLock();
}

void commitAspectRatioIfDirty() {
    if (!gAspectRatioDirty)
        return;

    gAspectRatioSaved = playbackSetAspectRatio(gSelectedAspectRatio);
    gAspectRatioSaveAttempted = true;
    gAspectRatioDirty = false;

    if (gAspectRatioSaved)
        startAspectRatioSaveLock();
}

void commitStatusOverlayIfDirty() {
    if (!gStatusOverlayDirty)
        return;

    gStatusOverlaySaved = playbackSetStatusOverlayMode(gSelectedStatusOverlay);
    gStatusOverlaySaveAttempted = true;
    gStatusOverlayDirty = false;

    if (gStatusOverlaySaved)
        startStatusOverlaySaveLock();
}

void commitHudWidthIfDirty() {
    if (!gHudWidthDirty)
        return;

    gHudWidthSaved = playbackSetHudWidth(gSelectedHudWidth);
    gHudWidthSaveAttempted = true;
    gHudWidthDirty = false;

    if (gHudWidthSaved)
        startHudWidthSaveLock();
}

void commitVideoRotationIfDirty() {
    if (!gVideoRotationDirty)
        return;

    gVideoRotationSaved = playbackSetVideoRotation(gSelectedVideoRotation);
    gVideoRotationSaveAttempted = true;
    gVideoRotationDirty = false;

    if (gVideoRotationSaved)
        startVideoRotationSaveLock();
}

void stepAutoHideOption(int delta) {
    const int current = selectedAutoHideOption();
    const int next = (current + delta + XPlayerAutoHideCount) % XPlayerAutoHideCount;
    gSelectedAutoHideOption = next;
    gAutoHideDirty = gSelectedAutoHideOption != playbackAutoHideOption();
}

void stepEndAction(int delta) {
    const int current = selectedEndAction();
    gSelectedEndAction =
        (current + delta + XPlayerEndActionCount) % XPlayerEndActionCount;
    gEndActionDirty = gSelectedEndAction != playbackEndAction();
}

void stepResumePlayback(int delta) {
    if (delta == 0)
        return;
    gSelectedResumePlayback = !selectedResumePlayback();
    gResumePlaybackDirty =
        gSelectedResumePlayback != playbackResumeEnabled();
}

void stepAspectRatio(int delta) {
    const int current = selectedAspectRatio();
    gSelectedAspectRatio = (current + delta + XPlayerAspectRatioCount) % XPlayerAspectRatioCount;
    gAspectRatioDirty = gSelectedAspectRatio != playbackAspectRatio();
}

void stepStatusOverlayOption(int delta) {
    const int current = selectedStatusOverlay();
    gSelectedStatusOverlay =
        (current + delta + XPlayerStatusOverlayCount) % XPlayerStatusOverlayCount;
    gStatusOverlayDirty = gSelectedStatusOverlay != playbackStatusOverlayMode();
}

void stepHudWidthOption(int delta) {
    const int current = selectedHudWidth();
    gSelectedHudWidth = (current + delta + XPlayerHudWidthCount) % XPlayerHudWidthCount;
    gHudWidthDirty = gSelectedHudWidth != playbackHudWidth();
}

void stepVideoRotationOption(int delta) {
    const int current = selectedVideoRotation();
    gSelectedVideoRotation =
        (current + delta + XPlayerVideoRotationCount) % XPlayerVideoRotationCount;
    gVideoRotationDirty = gSelectedVideoRotation != playbackVideoRotation();
}

int scalePlaybackTitleFontSize(int preset) {
    switch (preset) {
        case InterfaceFontSizeSmall:
            return 30;
        case InterfaceFontSizeLarge:
            return 38;
        case InterfaceFontSizeMedium:
        default:
            return 34;
    }
}

int scalePlaybackDescFontSize(int preset) {
    switch (preset) {
        case InterfaceFontSizeSmall:
            return 20;
        case InterfaceFontSizeLarge:
            return 28;
        case InterfaceFontSizeMedium:
        default:
            return 24;
    }
}

int scaleValueFontSize(int preset) {
    switch (preset) {
        case InterfaceFontSizeSmall:
            return 20;
        case InterfaceFontSizeLarge:
            return 28;
        case InterfaceFontSizeMedium:
        default:
            return 24;
    }
}

int scalePlaybackStatusFontSize(int preset) {
    switch (preset) {
        case InterfaceFontSizeSmall:
            return 16;
        case InterfaceFontSizeLarge:
            return 24;
        case InterfaceFontSizeMedium:
        default:
            return 20;
    }
}

struct FontCacheEntry {
    std::string path;
    int size = 0;
    TTF_Font* font = nullptr;
};
static std::vector<FontCacheEntry> g_fontCache;

static TTF_Font* getCachedFont(const std::string& path, int fontSize) {
    if (path.empty() || fontSize <= 0) return nullptr;
    for (auto& e : g_fontCache) {
        if (e.size == fontSize && e.path == path) return e.font;
    }
    TTF_Font* font = TTF_OpenFont(path.c_str(), fontSize);
    g_fontCache.push_back({path, fontSize, font});
    return font;
}

int estimateLabelWidth(const char* label, int fontSize) {
    if (!label || !label[0] || fontSize <= 0) return 0;
    const std::string fontPath = getActiveUIFont();
    if (!fontPath.empty()) {
        TTF_Font* font = getCachedFont(fontPath, fontSize);
        if (font) {
            int w = 0, h = 0;
            if (TTF_SizeUTF8(font, label, &w, &h) == 0 && w >= 0)
                return w;
        }
    }
    const int approxCharW = std::max(8, (fontSize * 10) / 16);
    int len = 0;
    while (label[len] != '\0') ++len;
    return len * approxCharW + 10;
}

SDL_Rect getRowRect(int y, int preset, int scrollY = 0) {
    const int titleSize = scalePlaybackTitleFontSize(preset);
    const int descSize = scalePlaybackDescFontSize(preset);
    const int neededH = 14 + titleSize + 6 + descSize + 14;
    const int h = std::max(kAutoHideBaseRowH, neededH);
    return {kAutoHideRowX, y - scrollY, kAutoHideRowW, h};
}

int getMaxScrollY(int preset) {
    const SDL_Rect lastRow = getRowRect(playbackRowY(preset, 6), preset, 0);
    const int statusSize = scalePlaybackStatusFontSize(preset);
    const int bottomContentY = lastRow.y + lastRow.h + kStatusGapY + statusSize + 12;
    return std::max(0, bottomContentY - kVisibleBottomY);
}

void setScrollY(int targetY, int preset) {
    gScrollY = std::clamp(targetY, 0, getMaxScrollY(preset));
}

void ensureRowVisible(int baseY, int preset) {
    if (baseY == kAutoHideRowY) {
        setScrollY(0, preset);
        return;
    }

    const SDL_Rect row = getRowRect(baseY, preset, gScrollY);
    const int statusSize = scalePlaybackStatusFontSize(preset);
    const int rowBottom = row.y + row.h + kStatusGapY + statusSize + 6;
    const int minAllowedTop = kVisibleTopY + kTopHeaderGap;

    if (row.y < minAllowedTop) {
        setScrollY(gScrollY + (row.y - minAllowedTop), preset);
    } else if (rowBottom > kVisibleBottomY) {
        setScrollY(gScrollY + (rowBottom - kVisibleBottomY), preset);
    }
}

SDL_Rect getFittedValueBoxRect(const SDL_Rect& rowRect,
                               const char* label,
                               int valueSize,
                               int minInnerW,
                               int maxBoxW) {
    const int boxH = std::min(46, std::max(36, rowRect.h - 28));
    const int innerW = std::max(
        minInnerW,
        estimateLabelWidth(label, valueSize) + kValueHorizontalPad * 2
    );
    const int desiredW = kStepBtnW * 2 + innerW;
    const int maxAllowedW = std::min(maxBoxW, rowRect.w - 220);
    const int minBoxW = kStepBtnW * 2 + minInnerW;
    const int boxW = std::clamp(desiredW, minBoxW, std::max(minBoxW, maxAllowedW));
    const int x = rowRect.x + rowRect.w - kRightMargin - boxW;
    const int y = rowRect.y + (rowRect.h - boxH) / 2;
    return {x, y, boxW, boxH};
}

SDL_Rect getStepBtnRect(const SDL_Rect& boxRect, bool isRight) {
    const int x = isRight ? (boxRect.x + boxRect.w - kStepBtnW) : boxRect.x;
    return {x, boxRect.y, kStepBtnW, boxRect.h};
}

SDL_Rect getValueInnerRect(const SDL_Rect& boxRect,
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

void drawStepperControl(SDL_Renderer* renderer,
                        const XPlayerThemePalette& palette,
                        const SDL_Color& textColor,
                        bool rowFocused,
                        const char* label,
                        int valueSize,
                        const SDL_Rect& boxRect,
                        const SDL_Rect& minusBtnRect,
                        const SDL_Rect& plusBtnRect,
                        const SDL_Rect& valueInnerRect) {
    if (rowFocused) {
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

    const int valueY = valueInnerRect.y + std::max(4, (valueInnerRect.h - valueSize) / 2 - 1);
    const int boxCenterX = valueInnerRect.x + valueInnerRect.w / 2;

    drawUITextCenteredAt(renderer, label, boxCenterX,
                         valueY, valueSize, palette.accentBlue, true);
}

void drawPlaybackRowBlock(SDL_Renderer* renderer,
                          const XPlayerThemePalette& palette,
                          const SDL_Color& textColor,
                          const SDL_Color& mutedColor,
                          bool rowFocused,
                          const SDL_Rect& rowRect,
                          const char* title,
                          const char* description,
                          const char* valueLabel,
                          int minInnerW,
                          int maxBoxW,
                          int titleSize,
                          int descSize,
                          int valueSize,
                          int statusSize,
                          bool showStatus,
                          const char* statusText,
                          const SDL_Color& statusColor) {
    const SDL_Rect boxRect = getFittedValueBoxRect(rowRect, valueLabel, valueSize, minInnerW, maxBoxW);
    const SDL_Rect minusBtnRect = getStepBtnRect(boxRect, false);
    const SDL_Rect plusBtnRect = getStepBtnRect(boxRect, true);
    const SDL_Rect valueInnerRect = getValueInnerRect(boxRect, minusBtnRect, plusBtnRect);

    SDL_SetRenderDrawColor(renderer, 16, 23, 38, 255);
    SDL_RenderFillRect(renderer, &rowRect);
    if (rowFocused)
        drawXPlayerActiveFrame(renderer, rowRect);
    else
        drawXPlayerBrowserFrame(renderer, rowRect);

    const int labelLeftX = rowRect.x + 20;
    drawUIText(renderer, title, labelLeftX, rowRect.y + 13, titleSize, textColor, true);
    drawUIText(renderer, description, labelLeftX, rowRect.y + 13 + titleSize + 5, descSize, mutedColor, false);

    drawStepperControl(renderer, palette, textColor, rowFocused,
                       valueLabel, valueSize, boxRect, minusBtnRect, plusBtnRect, valueInnerRect);

    if (showStatus && statusText && statusText[0] != '\0') {
        drawUIText(renderer, statusText, rowRect.x + 20, rowRect.y + rowRect.h + kStatusGapY,
                   statusSize, statusColor, false);
    }
}

} // namespace

bool playbackConfigViewHandleBack() {
    const Uint32 now = SDL_GetTicks();
    if (isSaveLockActive(now) || isEndActionSaveLockActive(now) ||
        isResumePlaybackSaveLockActive(now) || isAspectRatioSaveLockActive(now) ||
        isStatusOverlaySaveLockActive(now) || isHudWidthSaveLockActive(now) ||
        isVideoRotationSaveLockActive(now))
        return false;

    if (gAutoHideFocused) {
        gAutoHideFocused = false;
        commitAutoHideIfDirty();
        return false;
    }

    if (gEndActionFocused) {
        gEndActionFocused = false;
        commitEndActionIfDirty();
        return false;
    }

    if (gResumePlaybackFocused) {
        gResumePlaybackFocused = false;
        commitResumePlaybackIfDirty();
        return false;
    }

    if (gAspectRatioFocused) {
        gAspectRatioFocused = false;
        commitAspectRatioIfDirty();
        return false;
    }

    if (gStatusOverlayFocused) {
        gStatusOverlayFocused = false;
        commitStatusOverlayIfDirty();
        return false;
    }

    if (gHudWidthFocused) {
        gHudWidthFocused = false;
        commitHudWidthIfDirty();
        return false;
    }

    if (gVideoRotationFocused) {
        gVideoRotationFocused = false;
        commitVideoRotationIfDirty();
        return false;
    }

    if (gStatusOverlayFocused) {
        gStatusOverlayFocused = false;
        commitStatusOverlayIfDirty();
        return false;
    }

    if (gHudWidthFocused) {
        gHudWidthFocused = false;
        commitHudWidthIfDirty();
        return false;
    }

    gScrollY = 0;
    return true;
}

void handlePlaybackConfigViewInput(bool focused,
                                   u64 buttonsDown,
                                   bool left,
                                   bool right,
                                   bool up,
                                   bool down,
                                   bool& sidebarFocused) {
    const Uint32 now = SDL_GetTicks();
    if (isSaveLockActive(now) || isEndActionSaveLockActive(now) ||
        isResumePlaybackSaveLockActive(now) || isAspectRatioSaveLockActive(now) ||
        isStatusOverlaySaveLockActive(now) || isHudWidthSaveLockActive(now) ||
        isVideoRotationSaveLockActive(now))
        return;

    const int preset = getActiveInterfaceFontSizePreset();

    if (!focused) {
        if (gAutoHideFocused) { gAutoHideFocused = false; commitAutoHideIfDirty(); }
        if (gEndActionFocused) { gEndActionFocused = false; commitEndActionIfDirty(); }
        if (gResumePlaybackFocused) { gResumePlaybackFocused = false; commitResumePlaybackIfDirty(); }
        if (gAspectRatioFocused) { gAspectRatioFocused = false; commitAspectRatioIfDirty(); }
        if (gStatusOverlayFocused) { gStatusOverlayFocused = false; commitStatusOverlayIfDirty(); }
        if (gHudWidthFocused) { gHudWidthFocused = false; commitHudWidthIfDirty(); }
        if (gVideoRotationFocused) { gVideoRotationFocused = false; commitVideoRotationIfDirty(); }
        return;
    }

    if (!gAutoHideFocused && !gEndActionFocused &&
        !gResumePlaybackFocused && !gAspectRatioFocused &&
        !gStatusOverlayFocused && !gHudWidthFocused &&
        !gVideoRotationFocused) {
        if (left) {
            gScrollY = 0;
            sidebarFocused = true;
            return;
        }
        if (down || up || right || (buttonsDown & HidNpadButton_A)) {
            selectedAutoHideOption();
            gAutoHideFocused = true;
            ensureRowVisible(kAutoHideRowY, preset);
        }
        return;
    }

    if (left || right) {
        const int delta = left ? -1 : 1;
        if (gAutoHideFocused)
            stepAutoHideOption(delta);
        else if (gEndActionFocused)
            stepEndAction(delta);
        else if (gResumePlaybackFocused)
            stepResumePlayback(delta);
        else if (gAspectRatioFocused)
            stepAspectRatio(delta);
        else if (gStatusOverlayFocused)
            stepStatusOverlayOption(delta);
        else if (gHudWidthFocused)
            stepHudWidthOption(delta);
        else
            stepVideoRotationOption(delta);
        return;
    }

    if (up) {
        if (gVideoRotationFocused) {
            gVideoRotationFocused = false;
            commitVideoRotationIfDirty();
            gHudWidthFocused = true;
            ensureRowVisible(playbackRowY(preset, 5), preset);
        } else if (gHudWidthFocused) {
            gHudWidthFocused = false;
            commitHudWidthIfDirty();
            gStatusOverlayFocused = true;
            ensureRowVisible(playbackRowY(preset, 4), preset);
        } else if (gStatusOverlayFocused) {
            gStatusOverlayFocused = false;
            commitStatusOverlayIfDirty();
            gAspectRatioFocused = true;
            ensureRowVisible(playbackRowY(preset, 3), preset);
        } else if (gAspectRatioFocused) {
            gAspectRatioFocused = false;
            commitAspectRatioIfDirty();
            gResumePlaybackFocused = true;
            ensureRowVisible(playbackRowY(preset, 2), preset);
        } else if (gResumePlaybackFocused) {
            gResumePlaybackFocused = false;
            commitResumePlaybackIfDirty();
            gEndActionFocused = true;
            ensureRowVisible(playbackRowY(preset, 1), preset);
        } else if (gEndActionFocused) {
            gEndActionFocused = false;
            commitEndActionIfDirty();
            gAutoHideFocused = true;
            ensureRowVisible(kAutoHideRowY, preset);
        }
        return;
    }

    if (down) {
        if (gAutoHideFocused) {
            gAutoHideFocused = false;
            commitAutoHideIfDirty();
            gEndActionFocused = true;
            ensureRowVisible(playbackRowY(preset, 1), preset);
            return;
        }
        if (gEndActionFocused) {
            gEndActionFocused = false;
            commitEndActionIfDirty();
            gResumePlaybackFocused = true;
            ensureRowVisible(playbackRowY(preset, 2), preset);
            return;
        }
        if (gResumePlaybackFocused) {
            gResumePlaybackFocused = false;
            commitResumePlaybackIfDirty();
            gAspectRatioFocused = true;
            ensureRowVisible(playbackRowY(preset, 3), preset);
            return;
        }
        if (gAspectRatioFocused) {
            gAspectRatioFocused = false;
            commitAspectRatioIfDirty();
            gStatusOverlayFocused = true;
            ensureRowVisible(playbackRowY(preset, 4), preset);
            return;
        }
        if (gStatusOverlayFocused) {
            gStatusOverlayFocused = false;
            commitStatusOverlayIfDirty();
            gHudWidthFocused = true;
            ensureRowVisible(playbackRowY(preset, 5), preset);
            return;
        }
        if (gHudWidthFocused) {
            gHudWidthFocused = false;
            commitHudWidthIfDirty();
            gVideoRotationFocused = true;
            ensureRowVisible(playbackRowY(preset, 6), preset);
            return;
        }
    }

    if (down || (buttonsDown & HidNpadButton_A)) {
        gAutoHideFocused = false;
        gEndActionFocused = false;
        gResumePlaybackFocused = false;
        gAspectRatioFocused = false;
        gStatusOverlayFocused = false;
        gHudWidthFocused = false;
        gVideoRotationFocused = false;
        commitAutoHideIfDirty();
        commitEndActionIfDirty();
        commitResumePlaybackIfDirty();
        commitAspectRatioIfDirty();
        commitStatusOverlayIfDirty();
        commitHudWidthIfDirty();
        commitVideoRotationIfDirty();
    }
}

void handlePlaybackConfigViewTouch(float touchX,
                                   float touchY,
                                   bool& sidebarFocused) {
    const Uint32 now = SDL_GetTicks();
    if (isSaveLockActive(now) || isEndActionSaveLockActive(now) ||
        isResumePlaybackSaveLockActive(now) || isAspectRatioSaveLockActive(now) ||
        isStatusOverlaySaveLockActive(now) || isHudWidthSaveLockActive(now) ||
        isVideoRotationSaveLockActive(now))
        return;

    const int preset = getActiveInterfaceFontSizePreset();
    setScrollY(gScrollY, preset);
    const int valueSize = scaleValueFontSize(preset);

    const SDL_Rect rowRect = getRowRect(kAutoHideRowY, preset, gScrollY);
    const SDL_Rect boxRect = getFittedValueBoxRect(
        rowRect, playbackAutoHideLabel(selectedAutoHideOption()),
        valueSize, 72, 310);
    const SDL_Rect minusBtnRect = getStepBtnRect(boxRect, false);
    const SDL_Rect plusBtnRect = getStepBtnRect(boxRect, true);
    const SDL_Rect valueInnerRect = getValueInnerRect(boxRect, minusBtnRect, plusBtnRect);

    const SDL_Rect endRowRect = getRowRect(playbackRowY(preset, 1), preset, gScrollY);
    const SDL_Rect endBoxRect = getFittedValueBoxRect(
        endRowRect, playbackEndActionLabel(selectedEndAction()),
        valueSize, 130, 360);
    const SDL_Rect endMinusBtnRect = getStepBtnRect(endBoxRect, false);
    const SDL_Rect endPlusBtnRect = getStepBtnRect(endBoxRect, true);
    const SDL_Rect endValueInnerRect = getValueInnerRect(endBoxRect, endMinusBtnRect, endPlusBtnRect);

    const SDL_Rect resumeRowRect = getRowRect(playbackRowY(preset, 2), preset, gScrollY);
    const char* resumeLabel = selectedResumePlayback() ? "On" : "Off";
    const SDL_Rect resumeBoxRect = getFittedValueBoxRect(
        resumeRowRect, resumeLabel, valueSize, 64, 220);
    const SDL_Rect resumeMinusBtnRect = getStepBtnRect(resumeBoxRect, false);
    const SDL_Rect resumePlusBtnRect = getStepBtnRect(resumeBoxRect, true);
    const SDL_Rect resumeValueInnerRect = getValueInnerRect(resumeBoxRect, resumeMinusBtnRect, resumePlusBtnRect);

    const SDL_Rect aspectRowRect = getRowRect(playbackRowY(preset, 3), preset, gScrollY);
    const char* aspectLabel = playbackAspectRatioLabel(selectedAspectRatio());
    const SDL_Rect aspectBoxRect = getFittedValueBoxRect(
        aspectRowRect, aspectLabel, valueSize, 72, 240);
    const SDL_Rect aspectMinusBtnRect = getStepBtnRect(aspectBoxRect, false);
    const SDL_Rect aspectPlusBtnRect = getStepBtnRect(aspectBoxRect, true);
    const SDL_Rect aspectValueInnerRect = getValueInnerRect(aspectBoxRect, aspectMinusBtnRect, aspectPlusBtnRect);

    const SDL_Rect statusRowRect = getRowRect(playbackRowY(preset, 4), preset, gScrollY);
    const char* statusOverlayLabel = playbackStatusOverlayModeLabel(selectedStatusOverlay());
    const SDL_Rect statusBoxRect = getFittedValueBoxRect(
        statusRowRect, statusOverlayLabel, valueSize, 72, 240);
    const SDL_Rect statusMinusBtnRect = getStepBtnRect(statusBoxRect, false);
    const SDL_Rect statusPlusBtnRect = getStepBtnRect(statusBoxRect, true);
    const SDL_Rect statusValueInnerRect = getValueInnerRect(statusBoxRect, statusMinusBtnRect, statusPlusBtnRect);

    const SDL_Rect hudRowRect = getRowRect(playbackRowY(preset, 5), preset, gScrollY);
    const char* hudWidthLabel = playbackHudWidthLabel(selectedHudWidth());
    const SDL_Rect hudBoxRect = getFittedValueBoxRect(
        hudRowRect, hudWidthLabel, valueSize, 72, 240);
    const SDL_Rect hudMinusBtnRect = getStepBtnRect(hudBoxRect, false);
    const SDL_Rect hudPlusBtnRect = getStepBtnRect(hudBoxRect, true);
    const SDL_Rect hudValueInnerRect = getValueInnerRect(hudBoxRect, hudMinusBtnRect, hudPlusBtnRect);

    const SDL_Rect rotationRowRect = getRowRect(playbackRowY(preset, 6), preset, gScrollY);
    const char* rotationLabel = playbackVideoRotationLabel(selectedVideoRotation());
    const SDL_Rect rotationBoxRect = getFittedValueBoxRect(
        rotationRowRect, rotationLabel, valueSize, 64, 220);
    const SDL_Rect rotationMinusBtnRect = getStepBtnRect(rotationBoxRect, false);
    const SDL_Rect rotationPlusBtnRect = getStepBtnRect(rotationBoxRect, true);
    const SDL_Rect rotationValueInnerRect = getValueInnerRect(rotationBoxRect, rotationMinusBtnRect, rotationPlusBtnRect);

    auto clearOtherFocus = [&](int keepRow) {
        if (keepRow != 0 && gAutoHideFocused) { gAutoHideFocused = false; commitAutoHideIfDirty(); }
        if (keepRow != 1 && gEndActionFocused) { gEndActionFocused = false; commitEndActionIfDirty(); }
        if (keepRow != 2 && gResumePlaybackFocused) { gResumePlaybackFocused = false; commitResumePlaybackIfDirty(); }
        if (keepRow != 3 && gAspectRatioFocused) { gAspectRatioFocused = false; commitAspectRatioIfDirty(); }
        if (keepRow != 4 && gStatusOverlayFocused) { gStatusOverlayFocused = false; commitStatusOverlayIfDirty(); }
        if (keepRow != 5 && gHudWidthFocused) { gHudWidthFocused = false; commitHudWidthIfDirty(); }
        if (keepRow != 6 && gVideoRotationFocused) { gVideoRotationFocused = false; commitVideoRotationIfDirty(); }
    };

    if (touchY < kVisibleTopY || touchY >= kVisibleBottomY) {
        clearOtherFocus(-1);
        return;
    }

    if (pointInRect(touchX, touchY, rowRect)) {
        sidebarFocused = false;
        clearOtherFocus(0);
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
        ensureRowVisible(kAutoHideRowY, preset);
    } else if (pointInRect(touchX, touchY, endRowRect)) {
        sidebarFocused = false;
        clearOtherFocus(1);
        selectedEndAction();

        if (pointInRect(touchX, touchY, endMinusBtnRect)) {
            stepEndAction(-1);
            gEndActionFocused = true;
        } else if (pointInRect(touchX, touchY, endPlusBtnRect)) {
            stepEndAction(1);
            gEndActionFocused = true;
        } else if (pointInRect(touchX, touchY, endValueInnerRect)) {
            gEndActionFocused = false;
            commitEndActionIfDirty();
        } else {
            gEndActionFocused = true;
        }
        ensureRowVisible(playbackRowY(preset, 1), preset);
    } else if (pointInRect(touchX, touchY, resumeRowRect)) {
        sidebarFocused = false;
        clearOtherFocus(2);
        selectedResumePlayback();

        if (pointInRect(touchX, touchY, resumeMinusBtnRect)) {
            stepResumePlayback(-1);
            gResumePlaybackFocused = true;
        } else if (pointInRect(touchX, touchY, resumePlusBtnRect)) {
            stepResumePlayback(1);
            gResumePlaybackFocused = true;
        } else if (pointInRect(touchX, touchY, resumeValueInnerRect)) {
            gResumePlaybackFocused = false;
            commitResumePlaybackIfDirty();
        } else {
            gResumePlaybackFocused = true;
        }
        ensureRowVisible(playbackRowY(preset, 2), preset);
    } else if (pointInRect(touchX, touchY, aspectRowRect)) {
        sidebarFocused = false;
        clearOtherFocus(3);
        selectedAspectRatio();

        if (pointInRect(touchX, touchY, aspectMinusBtnRect)) {
            stepAspectRatio(-1);
            gAspectRatioFocused = true;
        } else if (pointInRect(touchX, touchY, aspectPlusBtnRect)) {
            stepAspectRatio(1);
            gAspectRatioFocused = true;
        } else if (pointInRect(touchX, touchY, aspectValueInnerRect)) {
            gAspectRatioFocused = false;
            commitAspectRatioIfDirty();
        } else {
            gAspectRatioFocused = true;
        }
        ensureRowVisible(playbackRowY(preset, 3), preset);
    } else if (pointInRect(touchX, touchY, statusRowRect)) {
        sidebarFocused = false;
        clearOtherFocus(4);
        selectedStatusOverlay();

        if (pointInRect(touchX, touchY, statusMinusBtnRect)) {
            stepStatusOverlayOption(-1);
            gStatusOverlayFocused = true;
        } else if (pointInRect(touchX, touchY, statusPlusBtnRect)) {
            stepStatusOverlayOption(1);
            gStatusOverlayFocused = true;
        } else if (pointInRect(touchX, touchY, statusValueInnerRect)) {
            gStatusOverlayFocused = false;
            commitStatusOverlayIfDirty();
        } else {
            gStatusOverlayFocused = true;
        }
        ensureRowVisible(playbackRowY(preset, 4), preset);
    } else if (pointInRect(touchX, touchY, hudRowRect)) {
        sidebarFocused = false;
        clearOtherFocus(5);
        selectedHudWidth();

        if (pointInRect(touchX, touchY, hudMinusBtnRect)) {
            stepHudWidthOption(-1);
            gHudWidthFocused = true;
        } else if (pointInRect(touchX, touchY, hudPlusBtnRect)) {
            stepHudWidthOption(1);
            gHudWidthFocused = true;
        } else if (pointInRect(touchX, touchY, hudValueInnerRect)) {
            gHudWidthFocused = false;
            commitHudWidthIfDirty();
        } else {
            gHudWidthFocused = true;
        }
        ensureRowVisible(playbackRowY(preset, 5), preset);
    } else if (pointInRect(touchX, touchY, rotationRowRect)) {
        sidebarFocused = false;
        clearOtherFocus(6);
        selectedVideoRotation();

        if (pointInRect(touchX, touchY, rotationMinusBtnRect)) {
            stepVideoRotationOption(-1);
            gVideoRotationFocused = true;
        } else if (pointInRect(touchX, touchY, rotationPlusBtnRect)) {
            stepVideoRotationOption(1);
            gVideoRotationFocused = true;
        } else if (pointInRect(touchX, touchY, rotationValueInnerRect)) {
            gVideoRotationFocused = false;
            commitVideoRotationIfDirty();
        } else {
            gVideoRotationFocused = true;
        }
        ensureRowVisible(playbackRowY(preset, 6), preset);
    } else {
        clearOtherFocus(-1);
    }
}

void drawPlaybackConfigViewContent(SDL_Renderer* renderer,
                                   bool focused,
                                   const SDL_Color& textColor,
                                   const SDL_Color& mutedColor) {
    if (!renderer)
        return;

    const XPlayerThemePalette& palette = xPlayerPalette(xPlayerCurrentTheme());
    const int preset = getActiveInterfaceFontSizePreset();
    setScrollY(gScrollY, preset);

    SDL_Rect prevClip = {};
    const SDL_bool hadClip = SDL_RenderIsClipEnabled(renderer);
    SDL_RenderGetClipRect(renderer, &prevClip);

    SDL_Rect combinedClip = kPlaybackContentClip;
    if (hadClip) {
        SDL_Rect inter = {};
        if (!SDL_IntersectRect(&kPlaybackContentClip, &prevClip, &inter)) {
            return;
        }
        combinedClip = inter;
    }
    SDL_RenderSetClipRect(renderer, &combinedClip);

    const int titleSize = scalePlaybackTitleFontSize(preset);
    const int descSize = scalePlaybackDescFontSize(preset);
    const int valueSize = scaleValueFontSize(preset);
    const int statusSize = scalePlaybackStatusFontSize(preset);
    const Uint32 now = SDL_GetTicks();

    // 1. Controls Auto-Hide
    const char* autoHideLabel = playbackAutoHideLabel(selectedAutoHideOption());
    const SDL_Rect rowRect = getRowRect(kAutoHideRowY, preset, gScrollY);
    const bool lockActive = isSaveLockActive(now);
    const bool showAutoHideStatus = lockActive || gAutoHideDirty || (focused && gAutoHideFocused);
    const char* autoHideStatusText = lockActive
        ? "Auto-hide delay saved to SD card."
        : gAutoHideDirty
            ? "Unsaved change: tap value, press A, or exit (DOWN / B) to save."
            : "LEFT/RIGHT or -/+ to change, A or tap value to confirm.";
    const SDL_Color autoHideStatusColor = lockActive
        ? SDL_Color{70, 220, 145, 255}
        : mutedColor;
    drawPlaybackRowBlock(renderer, palette, textColor, mutedColor,
                         focused && gAutoHideFocused, rowRect,
                         "Controls Auto-Hide", "HUD, sliders, speed & status timers",
                         autoHideLabel, 72, 310, titleSize, descSize, valueSize, statusSize,
                         showAutoHideStatus, autoHideStatusText, autoHideStatusColor);

    // 2. After Video Ends
    const char* endLabel = playbackEndActionLabel(selectedEndAction());
    const SDL_Rect endRowRect = getRowRect(playbackRowY(preset, 1), preset, gScrollY);
    const bool endLockActive = isEndActionSaveLockActive(now);
    const bool showEndStatus = endLockActive || gEndActionDirty || (focused && gEndActionFocused);
    const char* endStatusText = endLockActive
        ? "End action saved to SD card."
        : gEndActionDirty
            ? "Unsaved change: press A or exit (DOWN / B) to save."
            : "LEFT/RIGHT or -/+ to change, A or tap to confirm.";
    const SDL_Color endStatusColor = endLockActive
        ? SDL_Color{70, 220, 145, 255}
        : mutedColor;
    drawPlaybackRowBlock(renderer, palette, textColor, mutedColor,
                         focused && gEndActionFocused, endRowRect,
                         "After Video Ends", "Action when playback finishes.",
                         endLabel, 130, 360, titleSize, descSize, valueSize, statusSize,
                         showEndStatus, endStatusText, endStatusColor);

    // 3. Resume Playback
    const char* resumeLabel = selectedResumePlayback() ? "On" : "Off";
    const SDL_Rect resumeRowRect = getRowRect(playbackRowY(preset, 2), preset, gScrollY);
    const bool resumeLockActive = isResumePlaybackSaveLockActive(now);
    const bool showResumeStatus = resumeLockActive || gResumePlaybackDirty || (focused && gResumePlaybackFocused);
    const char* resumeStatusText = resumeLockActive
        ? "Resume Playback setting saved to SD card."
        : gResumePlaybackDirty
            ? "Unsaved change: press A or exit (DOWN / B) to save."
            : "LEFT/RIGHT or -/+ to toggle, A or tap to confirm.";
    const SDL_Color resumeStatusColor = resumeLockActive
        ? SDL_Color{70, 220, 145, 255}
        : mutedColor;
    drawPlaybackRowBlock(renderer, palette, textColor, mutedColor,
                         focused && gResumePlaybackFocused, resumeRowRect,
                         "Resume Playback", "Save position and ask on reopen.",
                         resumeLabel, 64, 220, titleSize, descSize, valueSize, statusSize,
                         showResumeStatus, resumeStatusText, resumeStatusColor);

    // 4. Aspect Ratio
    const char* aspectLabel = playbackAspectRatioLabel(selectedAspectRatio());
    const SDL_Rect aspectRowRect = getRowRect(playbackRowY(preset, 3), preset, gScrollY);
    const bool aspectLockActive = isAspectRatioSaveLockActive(now);
    const bool showAspectStatus = aspectLockActive || gAspectRatioDirty || (focused && gAspectRatioFocused);
    const char* aspectStatusText = aspectLockActive
        ? "Aspect ratio saved to SD card."
        : gAspectRatioDirty
            ? "Unsaved change: press A or exit (DOWN / B) to save."
            : "LEFT/RIGHT or -/+ to change, A or tap to confirm.";
    const SDL_Color aspectStatusColor = aspectLockActive
        ? SDL_Color{70, 220, 145, 255}
        : mutedColor;
    drawPlaybackRowBlock(renderer, palette, textColor, mutedColor,
                         focused && gAspectRatioFocused, aspectRowRect,
                         "Aspect Ratio", "Auto / Fit, Stretch, 16:9 or 4:3.",
                         aspectLabel, 72, 240, titleSize, descSize, valueSize, statusSize,
                         showAspectStatus, aspectStatusText, aspectStatusColor);

    // 5. Status Overlay
    {
        const char* statusOverlayLabel = playbackStatusOverlayModeLabel(selectedStatusOverlay());
        const SDL_Rect statusRowRect = getRowRect(playbackRowY(preset, 4), preset, gScrollY);
        const bool statusOverlayLockActive = isStatusOverlaySaveLockActive(now);
        const bool showStatusOverlayStatus = statusOverlayLockActive || gStatusOverlayDirty || (focused && gStatusOverlayFocused);
        const char* statusOverlayStatusText = statusOverlayLockActive
            ? "Status overlay saved to SD card."
            : gStatusOverlayDirty
                ? "Unsaved change: press A or exit (DOWN / B) to save."
                : "LEFT/RIGHT or -/+ to change, A or tap to confirm.";
        const SDL_Color statusOverlayStatusColor = statusOverlayLockActive
            ? SDL_Color{70, 220, 145, 255}
            : mutedColor;
        drawPlaybackRowBlock(renderer, palette, textColor, mutedColor,
                             focused && gStatusOverlayFocused, statusRowRect,
                             "Status Overlay", "Battery / clock bar visibility",
                             statusOverlayLabel, 72, 240, titleSize, descSize, valueSize, statusSize,
                             showStatusOverlayStatus, statusOverlayStatusText, statusOverlayStatusColor);
    }

    // 6. Control Bar Width
    {
        const char* hudWidthLabel = playbackHudWidthLabel(selectedHudWidth());
        const SDL_Rect hudRowRect = getRowRect(playbackRowY(preset, 5), preset, gScrollY);
        const bool hudWidthLockActive = isHudWidthSaveLockActive(now);
        const bool showHudWidthStatus = hudWidthLockActive || gHudWidthDirty || (focused && gHudWidthFocused);
        const char* hudWidthStatusText = hudWidthLockActive
            ? "Control bar width saved to SD card."
            : gHudWidthDirty
                ? "Unsaved change: press A or exit (DOWN / B) to save."
                : "LEFT/RIGHT or -/+ to change, A or tap to confirm.";
        const SDL_Color hudWidthStatusColor = hudWidthLockActive
            ? SDL_Color{70, 220, 145, 255}
            : mutedColor;
        drawPlaybackRowBlock(renderer, palette, textColor, mutedColor,
                             focused && gHudWidthFocused, hudRowRect,
                             "Control Bar Width", "Compact / Normal / Wide",
                             hudWidthLabel, 72, 240, titleSize, descSize, valueSize, statusSize,
                             showHudWidthStatus, hudWidthStatusText, hudWidthStatusColor);
    }

    // 7. Video Rotation
    {
        const char* rotationLabel = playbackVideoRotationLabel(selectedVideoRotation());
        const SDL_Rect rotationRowRect = getRowRect(playbackRowY(preset, 6), preset, gScrollY);
        const bool rotationLockActive = isVideoRotationSaveLockActive(now);
        const bool showRotationStatus = rotationLockActive || gVideoRotationDirty || (focused && gVideoRotationFocused);
        const char* rotationStatusText = rotationLockActive
            ? "Video rotation saved to SD card."
            : gVideoRotationDirty
                ? "Unsaved change: press A or exit (DOWN / B) to save."
                : "LEFT/RIGHT or -/+ to change, A or tap to confirm.";
        const SDL_Color rotationStatusColor = rotationLockActive
            ? SDL_Color{70, 220, 145, 255}
            : mutedColor;
        drawPlaybackRowBlock(renderer, palette, textColor, mutedColor,
                             focused && gVideoRotationFocused, rotationRowRect,
                             "Video Rotation", "Rotate the image to watch vertical videos.",
                             rotationLabel, 64, 220, titleSize, descSize, valueSize, statusSize,
                             showRotationStatus, rotationStatusText, rotationStatusColor);
    }

    if (hadClip) {
        SDL_RenderSetClipRect(renderer, &prevClip);
    } else {
        SDL_RenderSetClipRect(renderer, nullptr);
    }
}

int playbackConfigViewScrollY() {
    return gScrollY;
}

int playbackConfigViewMaxScrollY() {
    return getMaxScrollY(getActiveInterfaceFontSizePreset());
}

void playbackConfigViewSetScrollY(int targetY) {
    setScrollY(targetY, getActiveInterfaceFontSizePreset());
}

void cleanupPlaybackConfigViewFontCache() {
    for (auto& e : g_fontCache) {
        if (e.font) TTF_CloseFont(e.font);
    }
    g_fontCache.clear();
}