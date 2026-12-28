#include "Config/AudioConfigView.h"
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
constexpr int kRowX = 285;
constexpr int kRowW = 936;
constexpr int kRowH = 74;
constexpr int kRowStartY = 220;
constexpr int kRowCount = 7;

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
constexpr SDL_Rect kContentClip = SettingsLayout::kContentClip;

enum Row {
    RowStartup = 0,
    RowLanguage = 1,
    RowVolume = 2,
    RowMaxVolume = 3,
    RowChannels = 4,
    RowNormalization = 5,
    RowDelay = 6
};

bool gRowFocused[kRowCount] = {};
bool gInitialized = false;
int gSelected[kRowCount] = {};
bool gSaved = false;
bool gSaveAttempted = false;
bool gDirty[kRowCount] = {};
Uint32 gSaveLockUntil[kRowCount] = {};
int gScrollY = 0;

void initialize() {
    if (gInitialized) return;
    gInitialized = true;
    gSelected[RowStartup] = playbackAudioStartupMode();
    gSelected[RowLanguage] = playbackAudioLanguage();
    gSelected[RowVolume] = playbackInitialVolume();
    gSelected[RowDelay] = playbackAudioDelayMs();
    gSelected[RowMaxVolume] = playbackAudioMaxVolume();
    gSelected[RowNormalization] = playbackAudioNormalizationEnabled() ? 1 : 0;
    gSelected[RowChannels] = playbackAudioChannels();
}

int currentValue(int row) {
    switch (row) {
        case RowStartup: return playbackAudioStartupMode();
        case RowLanguage: return playbackAudioLanguage();
        case RowVolume: return playbackInitialVolume();
        case RowDelay: return playbackAudioDelayMs();
        case RowMaxVolume: return playbackAudioMaxVolume();
        case RowNormalization: return playbackAudioNormalizationEnabled() ? 1 : 0;
        case RowChannels: return playbackAudioChannels();
        default: return 0;
    }
}

const char* rowSettingName(int row) {
    switch (row) {
        case RowStartup: return "audio startup";
        case RowLanguage: return "audio language";
        case RowVolume: return "initial volume";
        case RowDelay: return "audio delay";
        case RowMaxVolume: return "max volume";
        case RowNormalization: return "audio normalization";
        case RowChannels: return "audio channels";
        default: return "setting";
    }
}

bool isLanguageEnabled() {
    initialize();
    return gSelected[RowStartup] == XPlayerAudioStartupPreferredLanguage;
}

std::string rowValueText(int row) {
    initialize();
    switch (row) {
        case RowStartup: return playbackAudioStartupModeLabel(gSelected[RowStartup]);
        case RowLanguage: return isLanguageEnabled() ? playbackAudioLanguageLabel(gSelected[RowLanguage]) : "-";
        case RowVolume: return std::to_string(gSelected[RowVolume]) + "%";
        case RowDelay: {
            const int ms = gSelected[RowDelay];
            return (ms > 0 ? "+" : "") + std::to_string(ms) + " ms";
        }
        case RowMaxVolume: return std::to_string(gSelected[RowMaxVolume]) + "%";
        case RowNormalization: return gSelected[RowNormalization] ? "On" : "Off";
        case RowChannels: return playbackAudioChannelsLabel(gSelected[RowChannels]);
        default: return "";
    }
}

void updateDirty() {
    initialize();
    for (int row = 0; row < kRowCount; ++row)
        gDirty[row] = gSelected[row] != currentValue(row);
}

bool isLockActiveFor(Uint32& untilTick, Uint32 now) {
    if (untilTick == 0) return false;
    if (static_cast<Sint32>(untilTick - now) > 0) return true;
    untilTick = 0;
    return false;
}

bool isAnySaveLockActive(Uint32 now) {
    for (int row = 0; row < kRowCount; ++row)
        if (isLockActiveFor(gSaveLockUntil[row], now)) return true;
    return false;
}
bool isAnySaveLockActive() { return isAnySaveLockActive(SDL_GetTicks()); }

int focusedRow() {
    for (int row = 0; row < kRowCount; ++row)
        if (gRowFocused[row]) return row;
    return -1;
}

void clearFocus() {
    for (int row = 0; row < kRowCount; ++row) gRowFocused[row] = false;
}

void commitDirty() {
    updateDirty();
    bool any = false;
    for (int row = 0; row < kRowCount; ++row) if (gDirty[row]) { any = true; break; }
    if (!any) return;
    const Uint32 until = SDL_GetTicks() + kSaveLockDurationMs;

    if (gDirty[RowStartup]) { gSaved = playbackSetAudioStartupMode(gSelected[RowStartup]); gSaveAttempted = true; gSaveLockUntil[RowStartup] = until; gDirty[RowStartup] = false; }
    if (gDirty[RowLanguage]) { gSaved = playbackSetAudioLanguage(gSelected[RowLanguage]); gSaveAttempted = true; gSaveLockUntil[RowLanguage] = until; gDirty[RowLanguage] = false; }
    if (gDirty[RowVolume]) { gSaved = playbackSetInitialVolume(gSelected[RowVolume]); gSaveAttempted = true; gSaveLockUntil[RowVolume] = until; gDirty[RowVolume] = false; }
    if (gDirty[RowDelay]) { gSaved = playbackSetAudioDelayMs(gSelected[RowDelay]); gSaveAttempted = true; gSaveLockUntil[RowDelay] = until; gDirty[RowDelay] = false; }
    if (gDirty[RowMaxVolume]) { gSaved = playbackSetAudioMaxVolume(gSelected[RowMaxVolume]); gSaveAttempted = true; gSaveLockUntil[RowMaxVolume] = until; gDirty[RowMaxVolume] = false; if (gSelected[RowVolume] > gSelected[RowMaxVolume]) { gSelected[RowVolume] = gSelected[RowMaxVolume]; playbackSetInitialVolume(gSelected[RowVolume]); gDirty[RowVolume]=false; } }
    if (gDirty[RowNormalization]) { gSaved = playbackSetAudioNormalizationEnabled(gSelected[RowNormalization] != 0); gSaveAttempted = true; gSaveLockUntil[RowNormalization] = until; gDirty[RowNormalization] = false; }
    if (gDirty[RowChannels]) { gSaved = playbackSetAudioChannels(gSelected[RowChannels]); gSaveAttempted = true; gSaveLockUntil[RowChannels] = until; gDirty[RowChannels] = false; }
}

void stepRow(int row, int step) {
    if (step == 0 || row < 0 || row >= kRowCount) return;
    initialize();
    switch (row) {
        case RowStartup:
            gSelected[RowStartup] = (gSelected[RowStartup] + step + XPlayerAudioStartupModeCount) % XPlayerAudioStartupModeCount;
            if (!isLanguageEnabled()) gRowFocused[RowLanguage] = false;
            break;
        case RowLanguage:
            if (!isLanguageEnabled()) return;
            gSelected[RowLanguage] = (gSelected[RowLanguage] + step + XPlayerAudioLanguageCount) % XPlayerAudioLanguageCount;
            break;
        case RowVolume:
            gSelected[RowVolume] = std::clamp(gSelected[RowVolume] + step * 5, 0, gSelected[RowMaxVolume]);
            break;
        case RowDelay:
            gSelected[RowDelay] = std::clamp(gSelected[RowDelay] + step * 50, -300, 300);
            break;
        case RowMaxVolume:
            gSelected[RowMaxVolume] = std::clamp(gSelected[RowMaxVolume] + step * 10, 100, 200);
            if (gSelected[RowVolume] > gSelected[RowMaxVolume]) gSelected[RowVolume] = gSelected[RowMaxVolume];
            break;
        case RowNormalization:
            gSelected[RowNormalization] = gSelected[RowNormalization] ? 0 : 1;
            break;
        case RowChannels:
            gSelected[RowChannels] = (gSelected[RowChannels] + step + XPlayerAudioChannelsCount) % XPlayerAudioChannelsCount;
            break;
        default: return;
    }
    updateDirty();
}

void clearFocusAndCommit() { clearFocus(); commitDirty(); }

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
    int len = 0; while (label[len] != '\0') ++len;
    return len * approxCharW + 10;
}
int scaleTitle(int preset) { switch (preset) { case InterfaceFontSizeSmall: return 30; case InterfaceFontSizeLarge: return 38; default: return 34; } }
int scaleDesc(int preset) { switch (preset) { case InterfaceFontSizeSmall: return 20; case InterfaceFontSizeLarge: return 28; default: return 24; } }
int scaleValue(int preset) { switch (preset) { case InterfaceFontSizeSmall: return 20; case InterfaceFontSizeLarge: return 28; default: return 24; } }
int scaleStatus(int preset) { switch (preset) { case InterfaceFontSizeSmall: return 16; case InterfaceFontSizeLarge: return 24; default: return 20; } }

SDL_Rect getFittedValueBoxRect(const SDL_Rect& rowRect, const char* label, int valueSize, int minInnerW, int maxBoxW) {
    const int boxH = std::min(46, std::max(36, rowRect.h - 28));
    const int innerW = std::max(minInnerW, estimateLabelWidth(label, valueSize) + kValueHorizontalPad * 2);
    const int desiredW = kStepBtnW * 2 + innerW;
    const int minBoxW = kStepBtnW * 2 + minInnerW;
    const int maxAllowedW = std::min(maxBoxW, rowRect.w - 220);
    const int boxW = std::clamp(desiredW, minBoxW, std::max(minBoxW, maxAllowedW));
    return {rowRect.x + rowRect.w - kRightMargin - boxW, rowRect.y + (rowRect.h - boxH) / 2, boxW, boxH};
}

SDL_Rect getValueBoxRect(int row, const SDL_Rect& rowRect, int preset) {
    const std::string label = rowValueText(row);
    int minInnerW = 72, maxBoxW = 240;
    if (row == RowStartup) { minInnerW = 80; maxBoxW = 300; }
    if (row == RowLanguage) { minInnerW = 110; maxBoxW = 280; }
    if (row == RowDelay) { minInnerW = 110; maxBoxW = 260; }
    return getFittedValueBoxRect(rowRect, label.c_str(), scaleValue(preset), minInnerW, maxBoxW);
}
SDL_Rect getStepBtnRect(const SDL_Rect& boxRect, bool isRight) { return {isRight ? (boxRect.x + boxRect.w - kStepBtnW) : boxRect.x, boxRect.y, kStepBtnW, boxRect.h}; }
SDL_Rect getValueInnerRect(const SDL_Rect& boxRect, const SDL_Rect& minusBtnRect, const SDL_Rect& plusBtnRect) {
    return {minusBtnRect.x + minusBtnRect.w, boxRect.y, std::max(0, boxRect.w - minusBtnRect.w - plusBtnRect.w), boxRect.h};
}
SDL_Rect getRowRect(int row, int preset, int scrollY = 0) {
    const int titleSize = scaleTitle(preset); const int descSize = scaleDesc(preset);
    const int h = std::max(kRowH, 14 + titleSize + 6 + descSize + 14);
    return {kRowX, kRowStartY + row * rowStepYForPreset(preset) - scrollY, kRowW, h};
}
int getMaxScrollY(int preset) {
    const SDL_Rect lastRow = getRowRect(kRowCount - 1, preset, 0);
    const int bottomContentY = lastRow.y + lastRow.h + kStatusGapY + scaleStatus(preset) + 12;
    return std::max(0, bottomContentY - kVisibleBottomY);
}
void setScrollY(int targetY, int preset) { gScrollY = std::clamp(targetY, 0, getMaxScrollY(preset)); }
void ensureRowVisible(int row, int preset) {
    if (row <= RowVolume) { setScrollY(0, preset); return; }
    const SDL_Rect rowRect = getRowRect(row, preset, gScrollY);
    const int rowBottom = rowRect.y + rowRect.h + kStatusGapY + scaleStatus(preset) + 6;
    const int minAllowedTop = kVisibleTopY + kTopHeaderGap;
    if (rowRect.y < minAllowedTop) setScrollY(gScrollY + (rowRect.y - minAllowedTop), preset);
    else if (rowBottom > kVisibleBottomY) setScrollY(gScrollY + (rowBottom - kVisibleBottomY), preset);
}
bool pointInRect(float x, float y, const SDL_Rect& rect) { return x >= rect.x && x <= rect.x + rect.w && y >= rect.y && y <= rect.y + rect.h; }

const char* rowTitle(int row) {
    switch (row) {
		case RowStartup: return "Audio track at startup";
        case RowLanguage: return "Preferred audio language";
        case RowVolume: return "Initial volume";
        case RowMaxVolume: return "Max volume";
        case RowChannels: return "Audio channels";
        case RowNormalization: return "Volume normalization";
        case RowDelay: return "Audio delay";

        default: return "";
    }
}
const char* rowDescription(int row) {
    switch (row) {
		case RowStartup: return "Auto, pref. language, or first track.";
        case RowLanguage: return "Used when startup mode is Pref. language.";
        case RowVolume: return "Volume applied when a video opens.";
        case RowMaxVolume: return "Allow volume boost above 100% (100-200%).";
        case RowChannels: return "Stereo or mono downmix.";
        case RowNormalization: return "Normalize loud/quiet audio (loudnorm).";
        case RowDelay: return "Shift audio timing from -300 to +300 ms.";
        default: return "";
    }
}

void drawRow(SDL_Renderer* renderer, const XPlayerThemePalette& palette,
             const SDL_Color& textColor, const SDL_Color& mutedColor,
             bool rowFocused, int row, const SDL_Rect& rowRect,
             const char* title, const char* description, const char* valueLabel, int preset) {
    const bool rowDisabled = (row == RowLanguage && !isLanguageEnabled());
    const int titleSize = scaleTitle(preset);
    const int descSize = scaleDesc(preset);
    const int valueSize = scaleValue(preset);
    const SDL_Rect boxRect = getValueBoxRect(row, rowRect, preset);
    const SDL_Rect minusBtnRect = getStepBtnRect(boxRect, false);
    const SDL_Rect plusBtnRect = getStepBtnRect(boxRect, true);
    const SDL_Rect valueInnerRect = getValueInnerRect(boxRect, minusBtnRect, plusBtnRect);
    const SDL_Color effectiveText = rowDisabled ? SDL_Color{120,130,150,255} : textColor;
    const SDL_Color effectiveMuted = rowDisabled ? SDL_Color{90,100,120,255} : mutedColor;
    const SDL_Color valueColor = rowDisabled ? SDL_Color{120,130,150,255} : palette.accentBlue;

    SDL_SetRenderDrawColor(renderer, 16, 23, 38, rowDisabled ? 180 : 255);
    SDL_RenderFillRect(renderer, &rowRect);
    if (rowFocused && !rowDisabled) drawXPlayerActiveFrame(renderer, rowRect); else drawXPlayerBrowserFrame(renderer, rowRect);

    const int labelLeftX = rowRect.x + 20;
    drawUIText(renderer, title, labelLeftX, rowRect.y + 13, titleSize, effectiveText, true);
    drawUIText(renderer, description, labelLeftX, rowRect.y + 13 + titleSize + 5, descSize, effectiveMuted, false);

    if (rowFocused && !rowDisabled) drawXPlayerGradientRect(renderer, boxRect, palette.darkBlue, palette.darkRed);
    else { SDL_SetRenderDrawColor(renderer, 28, 39, 62, rowDisabled ? 140 : 255); SDL_RenderFillRect(renderer, &boxRect); }
    SDL_SetRenderDrawColor(renderer, 36, 50, 78, rowDisabled ? 120 : 255);
    SDL_RenderFillRect(renderer, &minusBtnRect); SDL_RenderFillRect(renderer, &plusBtnRect);
    if (rowDisabled) SDL_SetRenderDrawColor(renderer, 70, 80, 100, 255);
    else SDL_SetRenderDrawColor(renderer, palette.accentBlue.r, palette.accentBlue.g, palette.accentBlue.b, 255);
    SDL_RenderDrawRect(renderer, &boxRect); SDL_RenderDrawRect(renderer, &minusBtnRect); SDL_RenderDrawRect(renderer, &plusBtnRect);

    const int btnTextY = boxRect.y + std::max(4, (boxRect.h - valueSize) / 2 - 1);
    drawUITextCenteredAt(renderer, "-", minusBtnRect.x + minusBtnRect.w / 2, btnTextY, valueSize, effectiveText, true);
    drawUITextCenteredAt(renderer, "+", plusBtnRect.x + plusBtnRect.w / 2, btnTextY, valueSize, effectiveText, true);
    const int valueY = valueInnerRect.y + std::max(4, (valueInnerRect.h - valueSize) / 2 - 1);
    drawUITextCenteredAt(renderer, valueLabel, valueInnerRect.x + valueInnerRect.w / 2, valueY, valueSize, valueColor, true);
}
} // namespace

bool audioConfigViewHandleBack() {
    if (isAnySaveLockActive()) return false;
    const int row = focusedRow();
    if (row >= 0) { gRowFocused[row] = false; commitDirty(); return false; }
    gScrollY = 0;
    return true;
}

void handleAudioConfigViewInput(bool focused, u64 buttonsDown,
                              bool left, bool right, bool up, bool down,
                              bool& sidebarFocused) {
    if (isAnySaveLockActive()) return;
    const int preset = getActiveInterfaceFontSizePreset();
    if (!focused) { clearFocusAndCommit(); return; }
    const int row = focusedRow();
    if (row < 0) {
        if (left) { gScrollY = 0; sidebarFocused = true; return; }
        if (down || up || right || (buttonsDown & HidNpadButton_A)) {
            initialize();
            int target = RowStartup;
            if (target == RowLanguage && !isLanguageEnabled()) target = RowVolume;
            gRowFocused[target] = true;
            ensureRowVisible(target, preset);
        }
        return;
    }
    if (left || right) { stepRow(row, left ? -1 : 1); return; }
    if (up && row > 0) {
        int target = row - 1;
        if (target == RowLanguage && !isLanguageEnabled()) --target;
        if (target >= 0) {
            gRowFocused[row] = false; commitDirty(); gRowFocused[target] = true; ensureRowVisible(target, preset); return;
        }
    }
    if (down && row < kRowCount - 1) {
        int target = row + 1;
        if (target == RowLanguage && !isLanguageEnabled()) ++target;
        if (target < kRowCount) {
            gRowFocused[row] = false; commitDirty();
            gRowFocused[target] = true; ensureRowVisible(target, preset);
            return;
        }
    }
    if (down || (buttonsDown & HidNpadButton_A)) { gRowFocused[row] = false; commitDirty(); }
}

void handleAudioConfigViewTouch(float x, float y, bool& sidebarFocused) {
    if (isAnySaveLockActive()) return;
    initialize();
    const int preset = getActiveInterfaceFontSizePreset();
    setScrollY(gScrollY, preset);
    const int activeRow = focusedRow();
    if (y < kVisibleTopY || y >= kVisibleBottomY) { clearFocusAndCommit(); return; }

    for (int row = 0; row < kRowCount; ++row) {
        const SDL_Rect rowRect = getRowRect(row, preset, gScrollY);
        if (!pointInRect(x, y, rowRect)) continue;
        if (row == RowLanguage && !isLanguageEnabled()) { clearFocusAndCommit(); return; }
        sidebarFocused = false;
        if (activeRow >= 0 && activeRow != row) { gRowFocused[activeRow] = false; commitDirty(); }
        const SDL_Rect boxRect = getValueBoxRect(row, rowRect, preset);
        const SDL_Rect minusBtnRect = getStepBtnRect(boxRect, false);
        const SDL_Rect plusBtnRect = getStepBtnRect(boxRect, true);
        const SDL_Rect valueInnerRect = getValueInnerRect(boxRect, minusBtnRect, plusBtnRect);
        if (pointInRect(x, y, minusBtnRect)) { stepRow(row, -1); gRowFocused[row] = true; }
        else if (pointInRect(x, y, plusBtnRect)) { stepRow(row, 1); gRowFocused[row] = true; }
        else if (pointInRect(x, y, valueInnerRect)) { gRowFocused[row] = false; commitDirty(); }
        else { gRowFocused[row] = true; }
        ensureRowVisible(row, preset);
        return;
    }
    clearFocusAndCommit();
}

void drawAudioConfigViewContent(SDL_Renderer* renderer, bool focused,
                              const SDL_Color& textColor, const SDL_Color& mutedColor) {
    if (!renderer) return;
    initialize();
    const int preset = getActiveInterfaceFontSizePreset();
    setScrollY(gScrollY, preset);

    SDL_Rect prevClip = {}; const SDL_bool hadClip = SDL_RenderIsClipEnabled(renderer);
    SDL_RenderGetClipRect(renderer, &prevClip);
    SDL_Rect combinedClip = kContentClip;
    if (hadClip) { SDL_Rect inter = {}; if (!SDL_IntersectRect(&kContentClip, &prevClip, &inter)) return; combinedClip = inter; }
    SDL_RenderSetClipRect(renderer, &combinedClip);

    const int statusSize = scaleStatus(preset);
    const XPlayerThemePalette& palette = xPlayerPalette(xPlayerCurrentTheme());
    const Uint32 now = SDL_GetTicks();
    std::string rowLabelStrings[kRowCount];
    for (int row = 0; row < kRowCount; ++row) rowLabelStrings[row] = rowValueText(row);

    for (int row = 0; row < kRowCount; ++row) {
        const SDL_Rect rowRect = getRowRect(row, preset, gScrollY);
        const bool isFocusedRow = focused && gRowFocused[row];
        drawRow(renderer, palette, textColor, mutedColor, isFocusedRow, row, rowRect,
                rowTitle(row), rowDescription(row), rowLabelStrings[row].c_str(), preset);

        const bool lockActive = isLockActiveFor(gSaveLockUntil[row], now);
        if (lockActive || gDirty[row] || isFocusedRow) {
            const char* name = rowSettingName(row);
            std::string statusText;
            if (lockActive) statusText = std::string("Audio ") + name + " saved to SD card.";
            else if (gDirty[row]) statusText = std::string("Unsaved ") + name + ": press A or exit (DOWN / B) to save.";
            else statusText = std::string("LEFT/RIGHT or -/+ to change ") + name + "; A or tap value to confirm.";
            const SDL_Color statusColor = lockActive ? SDL_Color{70,220,145,255} : mutedColor;
            drawUIText(renderer, statusText.c_str(), rowRect.x + 20, rowRect.y + rowRect.h + kStatusGapY, statusSize, statusColor, false);
        }
    }

    if (hadClip) SDL_RenderSetClipRect(renderer, &prevClip); else SDL_RenderSetClipRect(renderer, nullptr);
}

int audioConfigViewScrollY() { return gScrollY; }
int audioConfigViewMaxScrollY() { return getMaxScrollY(getActiveInterfaceFontSizePreset()); }
void audioConfigViewSetScrollY(int targetY) { setScrollY(targetY, getActiveInterfaceFontSizePreset()); }

void cleanupAudioConfigViewFontCache() {
    for (auto& e : g_fontCache) {
        if (e.font) TTF_CloseFont(e.font);
    }
    g_fontCache.clear();
}