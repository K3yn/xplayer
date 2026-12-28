#include "Config/SubtitlesConfigView.h"
#include "Config/PreferenceRow.h"
#include "Config/PlaybackConfig.h"
#include "Config/InterfaceConfig.h"
#include "Config/SettingsContentClip.h"
#include "UIFonts.h"
#include "XPlayerStyle.h"
#include <algorithm>
#include <string>
#include <vector>

namespace {
constexpr Uint32 kSaveLockDurationMs = 1500;
constexpr int kSubtitlesRowX = 285;
constexpr int kSubtitlesRowW = 936;
constexpr int kSubtitlesRowH = 74;
constexpr int kRowStartY = 220;
constexpr int kRowCount = 5;

int rowStepYForPreset(int preset) {
    switch (preset) {
        case InterfaceFontSizeSmall: return 136;
        case InterfaceFontSizeLarge:  return 170;
        case InterfaceFontSizeMedium:
        default: return 152;
    }
}
constexpr int kRightMargin = 20;
constexpr int kStepBtnW = 36;
constexpr int kValueHorizontalPad = 18;
constexpr int kStatusGapY = 4;

constexpr int kVisibleTopY = SettingsLayout::kContentClipTop;
constexpr int kVisibleBottomY = SettingsLayout::kContentClipBottom;
constexpr int kTopHeaderGap = 24;
constexpr SDL_Rect kSubtitlesContentClip = SettingsLayout::kContentClip;

enum SubtitleRow {
    RowMode = 0,
    RowLanguage = 1,
    RowSize = 2,
    RowPosition = 3,
    RowDelay = 4
};

bool gRowFocused[kRowCount] = {};
bool gPreferencesInitialized = false;
int gSelected[kRowCount] = {};
bool gPreferencesSaved = false;
bool gSaveAttempted = false;
bool gDirty[kRowCount] = {};
Uint32 gSaveLockUntil[kRowCount] = {};
int gScrollY = 0;

void initializePreferences() {
    if (gPreferencesInitialized)
        return;
    gPreferencesInitialized = true;
    gSelected[RowMode] = playbackSubtitleStartupMode();
    gSelected[RowLanguage] = playbackSubtitlePreferredLanguage();
    gSelected[RowSize] = playbackSubtitleSize();
    gSelected[RowDelay] = playbackSubtitleDelayMs();
    gSelected[RowPosition] = playbackSubtitlePosition();
}

int currentValueForRow(int row) {
    switch (row) {
        case RowMode:     return playbackSubtitleStartupMode();
        case RowLanguage: return playbackSubtitlePreferredLanguage();
        case RowSize:     return playbackSubtitleSize();
        case RowDelay:    return playbackSubtitleDelayMs();
        case RowPosition: return playbackSubtitlePosition();
        default:          return 0;
    }
}

const char* rowSettingName(int row) {
    switch (row) {
        case RowMode:     return "startup mode";
        case RowLanguage: return "preferred language";
        case RowSize:     return "subtitle size";
        case RowDelay:    return "subtitle delay";
        case RowPosition: return "subtitle position";
        default:          return "setting";
    }
}

bool isLanguageRowEnabled() {
    initializePreferences();
    return gSelected[RowMode] == XPlayerSubtitleStartupPreferLanguage;
}

std::string rowValueText(int row) {
    initializePreferences();
    switch (row) {
        case RowMode:
            return playbackSubtitleStartupModeLabel(gSelected[RowMode]);
        case RowLanguage:
            return isLanguageRowEnabled()
                ? playbackSubtitleLanguageLabel(gSelected[RowLanguage])
                : "-";
        case RowSize:
            return std::to_string(gSelected[RowSize]) + "%";
        case RowDelay: {
            const int ms = gSelected[RowDelay];
            return (ms > 0 ? "+" : "") + std::to_string(ms) + " ms";
        }
        case RowPosition:
            return std::to_string(gSelected[RowPosition]) + "%";
        default:
            return "";
    }
}

void updateDirty() {
    initializePreferences();
    for (int row = 0; row < kRowCount; ++row) {
        gDirty[row] = gSelected[row] != currentValueForRow(row);
    }
}

bool isLockActiveFor(Uint32& untilTick, Uint32 now) {
    if (untilTick == 0)
        return false;
    if (static_cast<Sint32>(untilTick - now) > 0)
        return true;
    untilTick = 0;
    return false;
}

bool isAnySaveLockActive(Uint32 now) {
    for (int row = 0; row < kRowCount; ++row) {
        if (isLockActiveFor(gSaveLockUntil[row], now))
            return true;
    }
    return false;
}

bool isAnySaveLockActive() {
    return isAnySaveLockActive(SDL_GetTicks());
}

int focusedRow() {
    for (int row = 0; row < kRowCount; ++row) {
        if (gRowFocused[row])
            return row;
    }
    return -1;
}

void startSaveLocksForDirty(bool startupDirty, bool displayDirty) {
    const Uint32 until = SDL_GetTicks() + kSaveLockDurationMs;
    for (int row = 0; row < kRowCount; ++row) {
        if (gDirty[row] && ((row <= RowLanguage && startupDirty) ||
                            (row > RowLanguage && displayDirty))) {
            gSaveLockUntil[row] = until;
        }
    }
}

void commitPreferencesIfDirty() {
    bool startupDirty = false;
    bool displayDirty = false;
    for (int row = 0; row < kRowCount; ++row) {
        if (gDirty[row]) {
            if (row <= RowLanguage)
                startupDirty = true;
            else
                displayDirty = true;
        }
    }
    if (!startupDirty && !displayDirty)
        return;

    startSaveLocksForDirty(startupDirty, displayDirty);

    if (startupDirty) {
        gPreferencesSaved =
            playbackSetSubtitlePreferences(gSelected[RowMode], gSelected[RowLanguage]);
        gSaveAttempted = true;
        gDirty[RowMode] = false;
        gDirty[RowLanguage] = false;
    }
    if (displayDirty) {
        gPreferencesSaved = playbackSetSubtitleDisplaySettings(
            gSelected[RowSize], gSelected[RowDelay], gSelected[RowPosition]);
        gSaveAttempted = true;
        gDirty[RowSize] = false;
        gDirty[RowDelay] = false;
        gDirty[RowPosition] = false;
    }
}

void stepRow(int row, int step) {
    if (step == 0 || row < 0 || row >= kRowCount)
        return;
    initializePreferences();
    switch (row) {
        case RowMode:
            gSelected[RowMode] =
                (gSelected[RowMode] + step + XPlayerSubtitleStartupModeCount) %
                XPlayerSubtitleStartupModeCount;
            if (!isLanguageRowEnabled())
                gRowFocused[RowLanguage] = false;
            break;
        case RowLanguage:
            if (!isLanguageRowEnabled())
                return;
            gSelected[RowLanguage] =
                (gSelected[RowLanguage] + step + XPlayerSubtitleLanguageCount) %
                XPlayerSubtitleLanguageCount;
            break;
        case RowSize:
            gSelected[RowSize] = std::clamp(
                gSelected[RowSize] + step * 10, 50, 200);
            break;
        case RowDelay:
            gSelected[RowDelay] = std::clamp(
                gSelected[RowDelay] + step * 50, -300, 300);
            break;
        case RowPosition:
            gSelected[RowPosition] = std::clamp(
                gSelected[RowPosition] + step * 5, 0, 100);
            break;
        default:
            return;
    }
    updateDirty();
}

void clearFocusAndCommit() {
    for (int row = 0; row < kRowCount; ++row)
        gRowFocused[row] = false;
    commitPreferencesIfDirty();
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

int scalePlaybackTitleFontSize(int preset) {
    switch (preset) {
        case InterfaceFontSizeSmall: return 30;
        case InterfaceFontSizeLarge: return 38;
        case InterfaceFontSizeMedium:
        default: return 34;
    }
}

int scalePlaybackDescFontSize(int preset) {
    switch (preset) {
        case InterfaceFontSizeSmall: return 20;
        case InterfaceFontSizeLarge: return 28;
        case InterfaceFontSizeMedium:
        default: return 24;
    }
}

int scaleValueFontSize(int preset) {
    switch (preset) {
        case InterfaceFontSizeSmall: return 20;
        case InterfaceFontSizeLarge: return 28;
        case InterfaceFontSizeMedium:
        default: return 24;
    }
}

int scaleStatusFontSize(int preset) {
    switch (preset) {
        case InterfaceFontSizeSmall: return 16;
        case InterfaceFontSizeLarge: return 24;
        case InterfaceFontSizeMedium:
        default: return 20;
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
    const int minBoxW = kStepBtnW * 2 + minInnerW;
    const int maxAllowedW = std::min(maxBoxW, rowRect.w - 220);
    const int boxW = std::clamp(desiredW, minBoxW, std::max(minBoxW, maxAllowedW));
    const int x = rowRect.x + rowRect.w - kRightMargin - boxW;
    const int y = rowRect.y + (rowRect.h - boxH) / 2;
    return {x, y, boxW, boxH};
}

SDL_Rect getValueBoxRect(int row, const SDL_Rect& rowRect, int preset) {
    const int valueSize = scaleValueFontSize(preset);
    const std::string label = rowValueText(row);
    int minInnerW = 72;
    int maxBoxW = 240;
    if (row == RowMode) {
        minInnerW = 110;
        maxBoxW = 380;
    } else if (row == RowLanguage) {
        minInnerW = 96;
        maxBoxW = 260;
    } else if (row == RowDelay) {
        minInnerW = 110;
        maxBoxW = 260;
    }
    return getFittedValueBoxRect(rowRect, label.c_str(), valueSize,
                                 minInnerW, maxBoxW);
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

SDL_Rect getRowRect(int row, int preset, int scrollY = 0) {
    const int titleSize = scalePlaybackTitleFontSize(preset);
    const int descSize = scalePlaybackDescFontSize(preset);
    const int neededH = 14 + titleSize + 6 + descSize + 14;
    const int h = std::max(kSubtitlesRowH, neededH);
    const int y = kRowStartY + row * rowStepYForPreset(preset) - scrollY;
    return {kSubtitlesRowX, y, kSubtitlesRowW, h};
}

int getMaxScrollY(int preset) {
    const SDL_Rect lastRow = getRowRect(kRowCount - 1, preset, 0);
    const int statusSize = scaleStatusFontSize(preset);
    const int bottomContentY = lastRow.y + lastRow.h + kStatusGapY + statusSize + 12;
    return std::max(0, bottomContentY - kVisibleBottomY);
}

void setScrollY(int targetY, int preset) {
    gScrollY = std::clamp(targetY, 0, getMaxScrollY(preset));
}

void ensureRowVisible(int row, int preset) {
    if (row <= RowMode) {
        setScrollY(0, preset);
        return;
    }

    const SDL_Rect rowRect = getRowRect(row, preset, gScrollY);
    const int statusSize = scaleStatusFontSize(preset);
    const int rowBottom = rowRect.y + rowRect.h + kStatusGapY + statusSize + 6;
    const int minAllowedTop = kVisibleTopY + kTopHeaderGap;

    if (rowRect.y < minAllowedTop) {
        setScrollY(gScrollY + (rowRect.y - minAllowedTop), preset);
    } else if (rowBottom > kVisibleBottomY) {
        setScrollY(gScrollY + (rowBottom - kVisibleBottomY), preset);
    }
}

bool pointInRect(float x, float y, const SDL_Rect& rect) {
    return x >= rect.x && x <= rect.x + rect.w &&
           y >= rect.y && y <= rect.y + rect.h;
}

void drawSubtitleRow(SDL_Renderer* renderer,
                     const XPlayerThemePalette& palette,
                     const SDL_Color& textColor,
                     const SDL_Color& mutedColor,
                     bool rowFocused,
                     int row,
                     const SDL_Rect& rowRect,
                     const char* title,
                     const char* description,
                     const char* valueLabel,
                     int preset) {
    const bool rowDisabled = (row == RowLanguage && !isLanguageRowEnabled());
    const int titleSize = scalePlaybackTitleFontSize(preset);
    const int descSize = scalePlaybackDescFontSize(preset);
    const int valueSize = scaleValueFontSize(preset);
    const SDL_Rect boxRect = getValueBoxRect(row, rowRect, preset);
    const SDL_Rect minusBtnRect = getStepBtnRect(boxRect, false);
    const SDL_Rect plusBtnRect = getStepBtnRect(boxRect, true);
    const SDL_Rect valueInnerRect = getValueInnerRect(boxRect, minusBtnRect, plusBtnRect);
    const SDL_Color effectiveText = rowDisabled ? SDL_Color{120, 130, 150, 255} : textColor;
    const SDL_Color effectiveMuted = rowDisabled ? SDL_Color{90, 100, 120, 255} : mutedColor;
    const SDL_Color valueColor = rowDisabled ? SDL_Color{120, 130, 150, 255} : palette.accentBlue;

    SDL_SetRenderDrawColor(renderer, 16, 23, 38, rowDisabled ? 180 : 255);
    SDL_RenderFillRect(renderer, &rowRect);
    if (rowFocused && !rowDisabled)
        drawXPlayerActiveFrame(renderer, rowRect);
    else
        drawXPlayerBrowserFrame(renderer, rowRect);

    const int labelLeftX = rowRect.x + 20;
    drawUITextStyled(renderer, title, nullptr, labelLeftX, rowRect.y + 13, titleSize, effectiveText, true, UITextAlign::Left, -1);
    drawUIText(renderer, description, labelLeftX, rowRect.y + 13 + titleSize + 5, descSize, effectiveMuted, false);

    if (rowFocused && !rowDisabled)
        drawXPlayerGradientRect(renderer, boxRect, palette.darkBlue, palette.darkRed);
    else {
        SDL_SetRenderDrawColor(renderer, 28, 39, 62, rowDisabled ? 140 : 255);
        SDL_RenderFillRect(renderer, &boxRect);
    }

    SDL_SetRenderDrawColor(renderer, 36, 50, 78, rowDisabled ? 120 : 255);
    SDL_RenderFillRect(renderer, &minusBtnRect);
    SDL_RenderFillRect(renderer, &plusBtnRect);

    if (rowDisabled)
        SDL_SetRenderDrawColor(renderer, 70, 80, 100, 255);
    else
        SDL_SetRenderDrawColor(renderer, palette.accentBlue.r,
                               palette.accentBlue.g, palette.accentBlue.b, 255);
    SDL_RenderDrawRect(renderer, &boxRect);
    SDL_RenderDrawRect(renderer, &minusBtnRect);
    SDL_RenderDrawRect(renderer, &plusBtnRect);

    const int btnTextY = boxRect.y + std::max(4, (boxRect.h - valueSize) / 2 - 1);
    drawUITextCenteredAt(renderer, "-", minusBtnRect.x + minusBtnRect.w / 2,
                         btnTextY, valueSize, effectiveText, true);
    drawUITextCenteredAt(renderer, "+", plusBtnRect.x + plusBtnRect.w / 2,
                         btnTextY, valueSize, effectiveText, true);

    const int valueY = valueInnerRect.y + std::max(4, (valueInnerRect.h - valueSize) / 2 - 1);
    const int boxCenterX = valueInnerRect.x + valueInnerRect.w / 2;
    drawUITextCenteredAt(renderer, valueLabel, boxCenterX,
                         valueY, valueSize, valueColor, true);
}

const char* rowTitle(int row) {
    switch (row) {
        case RowMode:     return "Subtitles at startup";
        case RowLanguage: return "Preferred language";
        case RowSize:     return "Subtitle size";
        case RowDelay:    return "Subtitle delay";
        case RowPosition: return "Subtitle position";
        default:          return "";
    }
}

const char* rowDescription(int row) {
    switch (row) {
        case RowMode:     return "Off, first track, or preferred language.";
        case RowLanguage: return "Prefer language mode; else first track.";
        case RowSize:     return "Scale from 50% to 200% in 10% steps.";
        case RowDelay:    return "Shift timing from -300 to +300 ms.";
        case RowPosition: return "Vertical position: 0% bottom, 100% top.";
        default:          return "";
    }
}
} // namespace

bool subtitlesConfigViewHandleBack() {
    if (isAnySaveLockActive())
        return false;

    const int row = focusedRow();
    if (row >= 0) {
        gRowFocused[row] = false;
        commitPreferencesIfDirty();
        return false;
    }

    gScrollY = 0;
    return true;
}

void handleSubtitlesConfigViewInput(bool focused, u64 buttonsDown,
                              bool left, bool right, bool up, bool down,
                              bool& sidebarFocused) {
    if (isAnySaveLockActive())
        return;

    const int preset = getActiveInterfaceFontSizePreset();

    if (!focused) {
        clearFocusAndCommit();
        return;
    }

    const int row = focusedRow();
    if (row < 0) {
        if (left) {
            gScrollY = 0;
            sidebarFocused = true;
            return;
        }
        if (down || up || right || (buttonsDown & HidNpadButton_A)) {
            initializePreferences();
            gRowFocused[RowMode] = true;
            ensureRowVisible(RowMode, preset);
        }
        return;
    }

    if (left || right) {
        stepRow(row, left ? -1 : 1);
        return;
    }

    if (up && row > RowMode) {
        int target = row - 1;
        if (target == RowLanguage && !isLanguageRowEnabled())
            target = RowMode;
        gRowFocused[row] = false;
        commitPreferencesIfDirty();
        gRowFocused[target] = true;
        ensureRowVisible(target, preset);
        return;
    }

    if (down && row < kRowCount - 1) {
        int target = row + 1;
        if (target == RowLanguage && !isLanguageRowEnabled())
            target = RowSize;
        gRowFocused[row] = false;
        commitPreferencesIfDirty();
        if (target < kRowCount) {
            gRowFocused[target] = true;
            ensureRowVisible(target, preset);
        }
        return;
    }

    if (down || (buttonsDown & HidNpadButton_A)) {
        gRowFocused[row] = false;
        commitPreferencesIfDirty();
    }
}

void handleSubtitlesConfigViewTouch(float x, float y, bool& sidebarFocused) {
    if (isAnySaveLockActive())
        return;

    initializePreferences();

    const int preset = getActiveInterfaceFontSizePreset();
    setScrollY(gScrollY, preset);
    const int activeRow = focusedRow();

    if (y < kVisibleTopY || y >= kVisibleBottomY) {
        clearFocusAndCommit();
        return;
    }

    for (int row = 0; row < kRowCount; ++row) {
        const SDL_Rect rowRect = getRowRect(row, preset, gScrollY);
        if (!pointInRect(x, y, rowRect))
            continue;

        if (row == RowLanguage && !isLanguageRowEnabled()) {
            clearFocusAndCommit();
            return;
        }

        sidebarFocused = false;
        if (activeRow >= 0 && activeRow != row) {
            gRowFocused[activeRow] = false;
            commitPreferencesIfDirty();
        }

        const SDL_Rect boxRect = getValueBoxRect(row, rowRect, preset);
        const SDL_Rect minusBtnRect = getStepBtnRect(boxRect, false);
        const SDL_Rect plusBtnRect = getStepBtnRect(boxRect, true);
        const SDL_Rect valueInnerRect = getValueInnerRect(boxRect, minusBtnRect, plusBtnRect);

        if (pointInRect(x, y, minusBtnRect)) {
            stepRow(row, -1);
            gRowFocused[row] = true;
        } else if (pointInRect(x, y, plusBtnRect)) {
            stepRow(row, 1);
            gRowFocused[row] = true;
        } else if (pointInRect(x, y, valueInnerRect)) {
            gRowFocused[row] = false;
            commitPreferencesIfDirty();
        } else {
            gRowFocused[row] = true;
        }
        ensureRowVisible(row, preset);
        return;
    }

    clearFocusAndCommit();
}

void drawSubtitlesConfigViewContent(SDL_Renderer* renderer, bool focused,
                              const SDL_Color& textColor, const SDL_Color& mutedColor) {
    if (!renderer)
        return;

    initializePreferences();

    const int preset = getActiveInterfaceFontSizePreset();
    setScrollY(gScrollY, preset);

    SDL_Rect prevClip = {};
    const SDL_bool hadClip = SDL_RenderIsClipEnabled(renderer);
    SDL_RenderGetClipRect(renderer, &prevClip);

    SDL_Rect combinedClip = kSubtitlesContentClip;
    if (hadClip) {
        SDL_Rect inter = {};
        if (!SDL_IntersectRect(&kSubtitlesContentClip, &prevClip, &inter)) {
            return;
        }
        combinedClip = inter;
    }
    SDL_RenderSetClipRect(renderer, &combinedClip);

    const int statusSize = scaleStatusFontSize(preset);
    const XPlayerThemePalette& palette = xPlayerPalette(xPlayerCurrentTheme());
    const Uint32 now = SDL_GetTicks();

    std::string rowLabelStrings[kRowCount];
    for (int row = 0; row < kRowCount; ++row)
        rowLabelStrings[row] = rowValueText(row);

    for (int row = 0; row < kRowCount; ++row) {
        const SDL_Rect rowRect = getRowRect(row, preset, gScrollY);
        const bool isFocusedRow = focused && gRowFocused[row];
        drawSubtitleRow(renderer, palette, textColor, mutedColor,
                        isFocusedRow, row, rowRect,
                        rowTitle(row), rowDescription(row),
                        rowLabelStrings[row].c_str(), preset);

        const bool lockActive = isLockActiveFor(gSaveLockUntil[row], now);
        if (lockActive || gDirty[row] || isFocusedRow) {
            const char* name = rowSettingName(row);
            std::string statusText;
            if (lockActive) {
                statusText = std::string("Subtitle ") + name + " saved to SD card.";
            } else if (gDirty[row]) {
                statusText = std::string("Unsaved ") + name +
                             ": press A or exit (DOWN / B) to save.";
            } else {
                statusText = std::string("LEFT/RIGHT or -/+ to change ") + name +
                             "; A or tap value to confirm.";
            }
            const SDL_Color statusColor = lockActive
                ? SDL_Color{70, 220, 145, 255}
                : mutedColor;
            drawUIText(renderer, statusText.c_str(), rowRect.x + 20,
                       rowRect.y + rowRect.h + kStatusGapY,
                       statusSize, statusColor, false);
        }
    }

    if (hadClip) {
        SDL_RenderSetClipRect(renderer, &prevClip);
    } else {
        SDL_RenderSetClipRect(renderer, nullptr);
    }
}

int subtitlesConfigViewScrollY() {
    return gScrollY;
}

int subtitlesConfigViewMaxScrollY() {
    return getMaxScrollY(getActiveInterfaceFontSizePreset());
}

void subtitlesConfigViewSetScrollY(int targetY) {
    setScrollY(targetY, getActiveInterfaceFontSizePreset());
}

void cleanupSubtitlesConfigViewFontCache() {
    for (auto& e : g_fontCache) {
        if (e.font) TTF_CloseFont(e.font);
    }
    g_fontCache.clear();
}