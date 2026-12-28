#include "Config/InterfaceConfigView.h"
#include "Config/InterfaceConfig.h"
#include "Config/SettingsContentClip.h"
#include "XPlayerStyle.h"
#include "UIFonts.h"

#include <SDL2/SDL_ttf.h>
#include <dirent.h>
#include <sys/stat.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr const char* kInterfaceFallbackFontPath = "romfs:/resources/fonts/Roboto-Bold.ttf";
constexpr int kContentLeftX = 285;
constexpr SDL_Rect kSidebarRect = {16, 94, 288, 610};

constexpr SDL_Rect kContentClipRect = {
    SettingsLayout::kContentClip.x - 1,
    SettingsLayout::kContentClipTop,
    SettingsLayout::kContentClip.w + 3,
    SettingsLayout::kContentClipBottom - SettingsLayout::kContentClipTop
};
constexpr int kMaxContentScrollY = 625;
constexpr int kContentDragStepPx = 24;

constexpr int kAppearanceTitleY = 220;
constexpr int kThemeCardTopY = 268;
constexpr int kThemeCardColumns = 3;

constexpr int kFirstDividerBaseY = 670;
constexpr int kChooseFontLabelY = 698;
constexpr SDL_Rect kFontComboRect = {285, 740, 470, 48};
constexpr SDL_Rect kFontBoldCheckRect = {771, 740, 123, 48};
constexpr int kFontStatusY = 796;
constexpr int kFontDropdownX = 326;
constexpr int kFontDropdownY = 794;
constexpr int kFontDropdownW = 430;
constexpr int kFontOptionH = 40;
constexpr int kMaxVisibleFontOptions = 4;

constexpr int kSecondDividerBaseY = 838;
constexpr int kFontSizeLabelY = 866;
constexpr SDL_Rect kFontSizeOptionRects[InterfaceFontSizeCount] = {
    {285, 908, 220, 54},
    {547, 908, 220, 54},
    {809, 908, 220, 54}
};
constexpr int kFontSizeStatusY = 970;

constexpr int kThirdDividerBaseY = 1018;
constexpr int kTransparentPanelsLabelY = 1046;
constexpr SDL_Rect kTransparentPanelsRect = {285, 1088, 234, 54};
constexpr int kTransparentPanelsStatusY = 1152;

constexpr const char* kFontSizeNames[InterfaceFontSizeCount] = {
    "Small",
    "Medium",
    "Large"
};

constexpr const char* kFontSizeIniNames[InterfaceFontSizeCount] = {
    "small",
    "medium",
    "large"
};

constexpr float kFontDragStepPx = 22.0f;
constexpr float kFontTapMoveThreshold = 10.0f;
constexpr size_t kMaxDescriptionLineChars = 19;
constexpr Uint32 kDropdownToggleDebounceMs = 180;
constexpr Uint32 kSaveLockDurationMs = 1500;

Uint32 gLastDropdownToggleTicks = 0;
Uint32 gThemeSaveLockUntilTick = 0;
Uint32 gFontSaveLockUntilTick = 0;
Uint32 gFontSizeSaveLockUntilTick = 0;
bool gFontSizeSaveSucceeded = false;
Uint32 gTransparentPanelsSaveLockUntilTick = 0;

void startThemeSaveLock() {
    gThemeSaveLockUntilTick = SDL_GetTicks() + kSaveLockDurationMs;
}

bool isThemeSaveLockActive(Uint32 now) {
    if (gThemeSaveLockUntilTick == 0)
        return false;
    if (static_cast<Sint32>(gThemeSaveLockUntilTick - now) > 0)
        return true;
    gThemeSaveLockUntilTick = 0;
    return false;
}

void startFontSaveLock() {
    gFontSaveLockUntilTick = SDL_GetTicks() + kSaveLockDurationMs;
}

bool isFontSaveLockActive(Uint32 now) {
    if (gFontSaveLockUntilTick == 0)
        return false;
    if (static_cast<Sint32>(gFontSaveLockUntilTick - now) > 0)
        return true;
    gFontSaveLockUntilTick = 0;
    return false;
}

void startFontSizeSaveLock() {
    gFontSizeSaveLockUntilTick = SDL_GetTicks() + kSaveLockDurationMs;
}

bool isFontSizeSaveLockActive(Uint32 now) {
    if (gFontSizeSaveLockUntilTick == 0)
        return false;
    if (static_cast<Sint32>(gFontSizeSaveLockUntilTick - now) > 0)
        return true;
    gFontSizeSaveLockUntilTick = 0;
    return false;
}

void startTransparentPanelsSaveLock() {
    gTransparentPanelsSaveLockUntilTick = SDL_GetTicks() + kSaveLockDurationMs;
}

bool isTransparentPanelsSaveLockActive(Uint32 now) {
    if (gTransparentPanelsSaveLockUntilTick == 0)
        return false;
    if (static_cast<Sint32>(gTransparentPanelsSaveLockUntilTick - now) > 0)
        return true;
    gTransparentPanelsSaveLockUntilTick = 0;
    return false;
}

struct InterfaceFontCacheEntry {
    std::string path;
    int size = 0;
    TTF_Font* font = nullptr;
};

std::vector<InterfaceFontCacheEntry> g_interfaceFontCache;

TTF_Font* getInterfaceCachedFont(const std::string& path, int fontSize) {
    if (path.empty() || fontSize <= 0) return nullptr;
    for (auto& e : g_interfaceFontCache) {
        if (e.size == fontSize && e.path == path) return e.font;
    }
    TTF_Font* font = TTF_OpenFont(path.c_str(), fontSize);
    if (!font && path != kInterfaceFallbackFontPath) {
        font = TTF_OpenFont(kInterfaceFallbackFontPath, fontSize);
    }
    g_interfaceFontCache.push_back({path, fontSize, font});
    return font;
}

int measureInterfaceTextWidth(const std::string& text, const char* fontPathPtr,
                               int fontSize, bool bold) {
    if (text.empty()) {
        return 0;
    }

    if (TTF_WasInit() && fontSize > 0) {
        const std::string resolved = (fontPathPtr && fontPathPtr[0] != '\0')
            ? std::string(fontPathPtr)
            : (bold
                ? ((getActiveBoldUIFont().empty()
                    ? std::string(kInterfaceFallbackFontPath)
                    : getActiveBoldUIFont()))
                : (getActiveUIFont().empty()
                    ? std::string(kInterfaceFallbackFontPath)
                    : getActiveUIFont()));

        TTF_Font* font = getInterfaceCachedFont(resolved, fontSize);
        if (font) {
            int w = 0;
            int h = 0;
            const int rc = TTF_SizeUTF8(font, text.c_str(), &w, &h);
            if (rc == 0 && w >= 0) {
                return w;
            }
        }
    }

    const int approxCharW = std::max(10, (fontSize * 12) / 24);
    return static_cast<int>(text.size()) * approxCharW;
}

void drawClippedInterfaceText(SDL_Renderer* renderer,
                              const SDL_Rect& clipRect,
                              const char* text,
                              const char* fontPathPtr,
                              int x,
                              int y,
                              int size,
                              SDL_Color color,
                              bool bold) {
    if (!renderer || !text || !text[0] || clipRect.w <= 0 || clipRect.h <= 0) {
        return;
    }

    SDL_Rect prevClip;
    const SDL_bool hadClip = SDL_RenderIsClipEnabled(renderer);
    SDL_RenderGetClipRect(renderer, &prevClip);

    SDL_Rect combined = clipRect;
    if (hadClip) {
        SDL_Rect inter = {};
        if (!SDL_IntersectRect(&clipRect, &prevClip, &inter)) {
            return;
        }
        combined = inter;
    }

    SDL_RenderSetClipRect(renderer, &combined);
    drawUITextStyled(renderer, text, fontPathPtr, x, y, size, color, bold,
                     UITextAlign::Left, -1);

    if (hadClip) {
        SDL_RenderSetClipRect(renderer, &prevClip);
    } else {
        SDL_RenderSetClipRect(renderer, nullptr);
    }
}

int clampInt(int value, int low, int high) {
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

int wrapCircularIndex(int index, int delta, int count) {
    if (count <= 0) {
        return 0;
    }
    return ((index + delta) % count + count) % count;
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

int scalePlaybackStatusFontSize(int preset) {
    switch (preset) {
        case InterfaceFontSizeSmall: return 16;
        case InterfaceFontSizeLarge: return 24;
        case InterfaceFontSizeMedium:
        default: return 20;
    }
}

bool pointInRect(float x, float y, const SDL_Rect& r) {
    return x >= static_cast<float>(r.x) &&
           x <= static_cast<float>(r.x + r.w) &&
           y >= static_cast<float>(r.y) &&
           y <= static_cast<float>(r.y + r.h);
}

SDL_Rect offsetRectY(const SDL_Rect& r, int dy) {
    return {r.x, r.y - dy, r.w, r.h};
}

SDL_Rect getThemeCardRect(int index, int presetIndex, int scrollY) {
    const int safeIdx = clampInt(index, 0, XPlayerThemeCount - 1);
    const int col = safeIdx % kThemeCardColumns;
    const int row = safeIdx / kThemeCardColumns;

    const int gapX = 15;
    int cardW = 285;
    int cardH = 150;
    if (presetIndex == InterfaceFontSizeSmall) {
        cardW = 270;
        cardH = 140;
    } else if (presetIndex == InterfaceFontSizeLarge) {
        cardW = 300;
        cardH = 162;
    }

    const int rowGapY = 15;
    const int y = kThemeCardTopY - scrollY + row * (cardH + rowGapY);
    const int x = kContentLeftX + col * (cardW + gapX);
    return {x, y, cardW, cardH};
}

int getAppearanceBottomY(int presetIndex, int scrollY) {
    const SDL_Rect lastCard = getThemeCardRect(
        XPlayerThemeCount - 1,
        presetIndex,
        scrollY
    );
    return lastCard.y + lastCard.h;
}

int getAppearanceLayoutOffset(int presetIndex) {
    return std::max(
        0,
        getAppearanceBottomY(presetIndex, 0) + 92 - kFirstDividerBaseY
    );
}

int getLayoutY(int baseY, int presetIndex) {
    return baseY + getAppearanceLayoutOffset(presetIndex);
}

SDL_Rect getLayoutRect(const SDL_Rect& baseRect, int presetIndex) {
    SDL_Rect rect = baseRect;
    rect.y += getAppearanceLayoutOffset(presetIndex);
    return rect;
}

int getMaxContentScrollY(int presetIndex) {
    return kMaxContentScrollY + getAppearanceLayoutOffset(presetIndex);
}

void setContentScroll(InterfaceConfigViewState& state, int targetY) {
    state.contentScrollY = clampInt(
        targetY,
        0,
        getMaxContentScrollY(state.activeFontSize)
    );
}

void ensureRectVisibleInContent(InterfaceConfigViewState& state,
                                const SDL_Rect& targetRectUnscrolled,
                                int topPadding = 56,
                                int bottomPadding = 24) {
    const int clipTop = kContentClipRect.y + topPadding;
    const int clipBottom = kContentClipRect.y + kContentClipRect.h - bottomPadding;
    if (clipBottom <= clipTop) {
        return;
    }

    int nextScroll = state.contentScrollY;
    const int bottomAfterScroll = targetRectUnscrolled.y + targetRectUnscrolled.h - nextScroll;

    if (bottomAfterScroll > clipBottom) {
        nextScroll += (bottomAfterScroll - clipBottom);
    }
    const int topAfterDown = targetRectUnscrolled.y - nextScroll;
    if (topAfterDown < clipTop) {
        nextScroll += (topAfterDown - clipTop);
    }

    setContentScroll(state, nextScroll);
}

void focusLeftSidebarBlock(InterfaceConfigViewState& state, bool& sidebarFocused) {
    state.focusOnTransparentPanelsSection = false;
    state.focusOnFontSizeSection = false;
    state.focusOnFontSection = false;
    state.fontDropdownOpen = false;
    state.fontTouchDragging = false;
    state.fontTouchMoved = false;
    state.contentTouchDragging = false;
    state.contentTouchMoved = false;
    state.contentDragTargetDropdown = false;
    state.lastThemeTap = -1;
    setContentScroll(state, 0);
    sidebarFocused = true;
}

SDL_Rect getFontDropdownRect(int fontCount, int presetIndex, int scrollY) {
    const int visibleCount = std::min(fontCount, kMaxVisibleFontOptions);
    return {
        kFontDropdownX,
        getLayoutY(kFontDropdownY, presetIndex) - scrollY,
        kFontDropdownW,
        visibleCount * kFontOptionH
    };
}

void ensureFontOptionVisible(InterfaceConfigViewState& state, int fontCount) {
    if (fontCount <= 0) {
        state.selectedFont = 0;
        state.fontScrollOffset = 0;
        return;
    }

    state.selectedFont = clampInt(state.selectedFont, 0, fontCount - 1);
    const int maxOffset = std::max(0, fontCount - kMaxVisibleFontOptions);

    if (state.selectedFont < state.fontScrollOffset) {
        state.fontScrollOffset = state.selectedFont;
    } else if (state.selectedFont >= state.fontScrollOffset + kMaxVisibleFontOptions) {
        state.fontScrollOffset = state.selectedFont - kMaxVisibleFontOptions + 1;
    }

    state.fontScrollOffset = clampInt(state.fontScrollOffset, 0, maxOffset);
}

const char* themeDescription(int themeIndex) {
    switch (themeIndex) {
        case XPlayerThemeNSClassic:
            return "Joy-Con blue to\nred";
        case XPlayerThemeAuroraNight:
            return "Aurora teal to violet";
        case XPlayerThemeEmeraldSunset:
            return "Emerald to sunset gold";
        case XPlayerThemeObsidianGold:
            return "Obsidian black to gold";
        case XPlayerThemeArcticIce:
            return "Ice blue to silver";
        case XPlayerThemeCyberpunkMagenta:
            return "Violet to neon\npink";
        case XPlayerThemeMonochrome:
            return "Graphite and silver";
        case XPlayerThemeRadioactive:
            return "Toxic lime to phosphor mint";
        case XPlayerThemePaperInk:
            return "Parchment to dark sepia";
        default:
            return "Joy-Con blue to\nred";
    }
}

std::string trimViewWhitespace(const std::string& input) {
    size_t start = 0;
    while (start < input.size() &&
           std::isspace(static_cast<unsigned char>(input[start]))) {
        ++start;
    }

    size_t end = input.size();
    while (end > start &&
           std::isspace(static_cast<unsigned char>(input[end - 1]))) {
        --end;
    }

    return input.substr(start, end - start);
}

std::vector<std::string> splitThemeDescription(const char* desc) {
    std::vector<std::string> lines;
    if (!desc || desc[0] == '\0') {
        return lines;
    }

    const std::string text(desc);
    const size_t nl = text.find('\n');
    if (nl != std::string::npos) {
        const std::string first = trimViewWhitespace(text.substr(0, nl));
        const std::string second = trimViewWhitespace(text.substr(nl + 1));
        if (!first.empty()) lines.push_back(first);
        if (!second.empty()) lines.push_back(second);
        return lines;
    }
    if (text.size() <= kMaxDescriptionLineChars) {
        lines.push_back(text);
        return lines;
    }

    size_t splitPos = text.rfind(' ', kMaxDescriptionLineChars);
    if (splitPos == std::string::npos || splitPos == 0) {
        splitPos = kMaxDescriptionLineChars;
    }

    const std::string first = trimViewWhitespace(text.substr(0, splitPos));
    const std::string second = trimViewWhitespace(text.substr(splitPos));

    if (!first.empty()) {
        lines.push_back(first);
    }
    if (!second.empty()) {
        lines.push_back(second);
    }
    return lines;
}

std::string currentViewFontPath(const InterfaceConfigViewState& state,
                                const std::vector<InterfaceFontEntry>& fonts) {
    if (state.activeFont >= 0 && state.activeFont < static_cast<int>(fonts.size())) {
        const auto& f = fonts[state.activeFont];
        return state.fontBold ? (f.boldPath.empty() ? f.regularPath : f.boldPath)
                              : (f.regularPath.empty() ? f.boldPath : f.regularPath);
    }

    const std::string& active = getActiveUIFont();
    if (!active.empty())
        return active;

    return std::string();
}

bool applyFontAtIndex(InterfaceConfigViewState& state,
                      const std::vector<InterfaceFontEntry>& fonts,
                      int index) {
    if (index < 0 || index >= static_cast<int>(fonts.size()))
        return false;

    state.selectedFont = index;
    const std::string path = state.fontBold
        ? (fonts[index].boldPath.empty() ? fonts[index].regularPath : fonts[index].boldPath)
        : (fonts[index].regularPath.empty() ? fonts[index].boldPath : fonts[index].regularPath);

    const bool sameFont = (state.activeFont == index && getActiveUIFont() == path &&
                           getActiveInterfaceFontBold() == state.fontBold);
    if (sameFont)
        return true;

    state.fontSaved = setActiveUIFont(path.c_str());
    if (state.fontSaved) {
        state.activeFont = index;
        setActiveInterfaceFontBold(state.fontBold);
        state.fontSaved = writeInterfaceConfig(state.activeFontSize,
                                               path,
                                               state.fontBold,
                                               getInterfacePanelOpacity());
    }
    syncActiveBoldFontFromActiveFont();
    state.fontSaveAttempted = true;
    if (state.fontSaved)
        startFontSaveLock();
    else
        gFontSaveLockUntilTick = 0;
    return state.fontSaved;
}

void applyFontSizePreset(InterfaceConfigViewState& state, int presetIndex) {
    const int idx = clampInt(presetIndex, 0, InterfaceFontSizeCount - 1);
    state.selectedFontSize = idx;
    if (state.activeFontSize == idx && getActiveInterfaceFontSizePreset() == idx)
        return;
    state.activeFontSize = idx;
    setActiveInterfaceFontSizePreset(idx);

    const auto& fonts = interfaceAvailableFonts();
    gFontSizeSaveSucceeded = writeInterfaceConfig(idx, currentViewFontPath(state, fonts),
                                                  state.fontBold,
                                                  getInterfacePanelOpacity());
    if (gFontSizeSaveSucceeded)
        startFontSizeSaveLock();
    else
        gFontSizeSaveLockUntilTick = 0;
}


void applyTransparentPanels(InterfaceConfigViewState& state, int mode) {
    const int safe = (mode == InterfacePanelOpacitySolid)
        ? InterfacePanelOpacitySolid
        : InterfacePanelOpacityTransparent;
    state.panelOpacity = safe;
    setInterfacePanelOpacity(safe);
    const auto& fonts = interfaceAvailableFonts();
    state.transparentPanelsSaved = writeInterfaceConfig(state.activeFontSize,
                                                        currentViewFontPath(state, fonts),
                                                        state.fontBold,
                                                        safe);
    state.transparentPanelsSaveAttempted = true;
    if (state.transparentPanelsSaved)
        startTransparentPanelsSaveLock();
    else
        gTransparentPanelsSaveLockUntilTick = 0;
}

void applyThemeAtIndex(InterfaceConfigViewState& state, int themeIndex) {
    if (themeIndex == xPlayerCurrentTheme()) {
        state.selectedTheme = themeIndex;
        return;
    }
    state.themeSaved = xPlayerSetTheme(themeIndex);
    state.themeSaveAttempted = true;
    state.lastThemeTap = -1;
    if (state.themeSaved)
        startThemeSaveLock();
    else
        gThemeSaveLockUntilTick = 0;
}

} // namespace

void initInterfaceConfigViewState(InterfaceConfigViewState& state) {
    const int savedPreset = getSavedInterfaceFontSizePreset();
    const int activePreset = getActiveInterfaceFontSizePreset();

    state.selectedTheme = xPlayerCurrentTheme();
    state.themeSaved = false;
    state.themeSaveAttempted = false;
    state.lastThemeTap = -1;
    state.lastThemeTapTime = 0;

    state.focusOnFontSection = false;
    state.fontDropdownOpen = false;
    state.selectedFont = 0;
    state.activeFont = 0;
    state.fontScrollOffset = 0;
    state.fontBold = getSavedInterfaceFontBold();
    state.fontSaved = false;
    state.fontSaveAttempted = false;

    {
        const auto& fonts = interfaceAvailableFonts();
        const std::string activePath = getActiveUIFont();
        for (int i = 0; i < static_cast<int>(fonts.size()); ++i) {
            if (fonts[i].regularPath == activePath || fonts[i].boldPath == activePath) {
                state.activeFont = i;
                state.selectedFont = i;
                break;
            }
        }
    }

    state.focusOnFontSizeSection = false;
    state.selectedFontSize = savedPreset;
    state.activeFontSize = activePreset;

    state.focusOnTransparentPanelsSection = false;
    state.panelOpacity = InterfacePanelOpacityTransparent;
    state.transparentPanelsSaved = false;
    state.transparentPanelsSaveAttempted = false;

    state.contentItemFocused = true;

    state.contentScrollY = 0;
    state.contentTouchDragging = false;
    state.contentTouchMoved = false;
    state.contentDragTargetDropdown = false;

    state.fontTouchDragging = false;
    state.fontTouchMoved = false;
    state.fontTouchAnchorY = 0.0f;
    state.hasActiveFinger = false;
    state.activeFingerId = 0;
    state.lastPointerY = 0.0f;
    state.dragAccumY = 0.0f;
    state.totalDragDist = 0.0f;
    gLastDropdownToggleTicks = 0;
    gThemeSaveLockUntilTick = 0;
    gFontSaveLockUntilTick = 0;
    gFontSizeSaveLockUntilTick = 0;
    gFontSizeSaveSucceeded = false;
    gTransparentPanelsSaveLockUntilTick = 0;

    const auto& fonts = interfaceAvailableFonts();
    const int fontCount = static_cast<int>(fonts.size());
    const std::string& activePath = getActiveUIFont();
    for (int i = 0; i < fontCount; ++i) {
        if (fonts[i].regularPath == activePath || fonts[i].boldPath == activePath) {
            state.activeFont = i;
            state.selectedFont = i;
            break;
        }
    }

    ensureFontOptionVisible(state, fontCount);
    setContentScroll(state, 0);
}

void handleInterfaceConfigViewInput(InterfaceConfigViewState& state,
                                bool focused,
                                u64 buttonsDown,
                                bool left,
                                bool right,
                                bool up,
                                bool down,
                                bool& sidebarFocused) {
    if (!focused) {
        state.fontDropdownOpen = false;
        state.fontTouchDragging = false;
        state.contentTouchDragging = false;
        return;
    }

    const int globalFontSize = getActiveInterfaceFontSizePreset();
    if (state.activeFontSize != globalFontSize) {
        state.activeFontSize = globalFontSize;
        state.selectedFontSize = globalFontSize;
    }
    const int globalOpacity = getInterfacePanelOpacity();
    if (state.panelOpacity != globalOpacity) {
        state.panelOpacity = globalOpacity;
    }

    const auto& fonts = interfaceAvailableFonts();
    const int fontCount = static_cast<int>(fonts.size());
    ensureFontOptionVisible(state, fontCount);

    if (state.focusOnTransparentPanelsSection) {
        state.fontDropdownOpen = false;

        if (!state.contentItemFocused) {
            if (left) {
                sidebarFocused = true;
                return;
            }
            if (down) {
                state.contentItemFocused = true;
                state.focusOnTransparentPanelsSection = false;
                state.focusOnFontSizeSection = false;
                state.focusOnFontSection = false;
                state.selectedTheme = 0;
                state.themeSaveAttempted = false;
                state.lastThemeTap = -1;
                setContentScroll(state, 0);
                return;
            }
            if (up || right || (buttonsDown & HidNpadButton_A)) {
                state.contentItemFocused = true;
            }
            return;
        }

        if (left || right || (buttonsDown & HidNpadButton_A)) {
            const int next = (state.panelOpacity == InterfacePanelOpacitySolid)
                ? InterfacePanelOpacityTransparent
                : InterfacePanelOpacitySolid;
            applyTransparentPanels(state, next);
        }

        if (up) {
            state.focusOnTransparentPanelsSection = false;
            state.focusOnFontSizeSection = true;
            state.selectedFontSize = state.activeFontSize;
            const SDL_Rect r = getLayoutRect(kFontSizeOptionRects[state.selectedFontSize],
                                               state.activeFontSize);
            ensureRectVisibleInContent(state, {r.x, r.y - 44, r.w, r.h + 44});
        }

        if (down) {
            state.contentItemFocused = false;
        }
        return;
    }

    if (state.focusOnFontSizeSection) {
        state.fontDropdownOpen = false;

        if (left) {
            state.selectedFontSize = wrapCircularIndex(state.selectedFontSize, -1,
                                                       InterfaceFontSizeCount);
        }

        if (right) {
            state.selectedFontSize = wrapCircularIndex(state.selectedFontSize, 1,
                                                       InterfaceFontSizeCount);
        }

        if (up) {
            state.selectedFontSize = state.activeFontSize;
            state.focusOnFontSizeSection = false;
            state.focusOnFontBold = true;
            const SDL_Rect r = getLayoutRect(kFontBoldCheckRect, state.activeFontSize);
            ensureRectVisibleInContent(state, {r.x, r.y - 10, r.w, r.h + 20});
        }

        if (down) {
            state.selectedFontSize = state.activeFontSize;
            state.focusOnFontSizeSection = false;
            state.focusOnTransparentPanelsSection = true;
            state.contentItemFocused = true;
            const SDL_Rect r = getLayoutRect(kTransparentPanelsRect, state.activeFontSize);
            ensureRectVisibleInContent(state, {r.x, r.y - 44, r.w, r.h + 70});
        }

        if (buttonsDown & HidNpadButton_A) {
            applyFontSizePreset(state, state.selectedFontSize);
        }
        return;
    }

    if (state.focusOnFontBold) {
        state.fontDropdownOpen = false;
        if (left) {
            sidebarFocused = true;
            return;
        }
        if (up) {
            state.focusOnFontBold = false;
            state.focusOnFontSection = true;
            const SDL_Rect r = getLayoutRect(kFontComboRect, state.activeFontSize);
            ensureRectVisibleInContent(state, {r.x, r.y - 44, r.w, r.h + 44});
            return;
        }
        if (down) {
            state.focusOnFontBold = false;
            state.focusOnFontSizeSection = true;
            state.selectedFontSize = state.activeFontSize;
            const SDL_Rect r = getLayoutRect(kFontSizeOptionRects[state.selectedFontSize], state.activeFontSize);
            ensureRectVisibleInContent(state, {r.x, r.y - 44, r.w, r.h + 44});
            return;
        }
        if (buttonsDown & (HidNpadButton_A | HidNpadButton_X)) {
            state.fontBold = !state.fontBold;
            if (fontCount > 0) applyFontAtIndex(state, fonts, state.selectedFont);
            return;
        }
        return;
    }

    if (state.focusOnFontSection && fontCount > 0) {
        if (left) {
            state.fontDropdownOpen = false;
            state.fontScrollOffset = 0;
            state.selectedFont = wrapCircularIndex(state.selectedFont, -1, fontCount);
            state.fontSaveAttempted = false;
        }

        if (right) {
            state.fontDropdownOpen = false;
            state.fontScrollOffset = 0;
            state.selectedFont = wrapCircularIndex(state.selectedFont, 1, fontCount);
            state.fontSaveAttempted = false;
        }

        if (up) {
            state.fontDropdownOpen = false;
            state.fontScrollOffset = 0;
            state.focusOnFontSection = false;
            state.fontSaveAttempted = false;
            const SDL_Rect card = getThemeCardRect(state.selectedTheme, state.activeFontSize, 0);
            if (state.selectedTheme < kThemeCardColumns) {
                setContentScroll(state, 0);
            } else {
                ensureRectVisibleInContent(state, card);
            }
        }

        if (down) {
            state.fontDropdownOpen = false;
            state.fontScrollOffset = 0;
            state.focusOnFontSection = false;
            state.focusOnFontBold = true;
            state.fontSaveAttempted = false;
            const SDL_Rect r = getLayoutRect(kFontBoldCheckRect, state.activeFontSize);
            ensureRectVisibleInContent(state, {r.x, r.y - 10, r.w, r.h + 20});
        }

        if (buttonsDown & HidNpadButton_A) {
            if (state.fontDropdownOpen) {
                applyFontAtIndex(state, fonts, state.selectedFont);
                state.fontDropdownOpen = false;
            } else {
                applyFontAtIndex(state, fonts, state.selectedFont);
            }
        }
        return;
    }

    state.fontDropdownOpen = false;

    if (left) {
        const int rowStart =
            (state.selectedTheme / kThemeCardColumns) * kThemeCardColumns;
        const int rowCount = std::min(
            kThemeCardColumns,
            XPlayerThemeCount - rowStart
        );
        const int colInRow = state.selectedTheme - rowStart;
        state.selectedTheme = rowStart + wrapCircularIndex(colInRow, -1, rowCount);
        state.themeSaveAttempted = false;
        state.lastThemeTap = -1;
    }

    if (right) {
        const int rowStart =
            (state.selectedTheme / kThemeCardColumns) * kThemeCardColumns;
        const int rowCount = std::min(
            kThemeCardColumns,
            XPlayerThemeCount - rowStart
        );
        const int colInRow = state.selectedTheme - rowStart;
        state.selectedTheme = rowStart + wrapCircularIndex(colInRow, 1, rowCount);
        state.themeSaveAttempted = false;
        state.lastThemeTap = -1;
    }

    if (up && state.selectedTheme >= kThemeCardColumns) {
        state.selectedTheme -= kThemeCardColumns;
        state.themeSaveAttempted = false;
        state.lastThemeTap = -1;
        if (state.selectedTheme < kThemeCardColumns) {
            setContentScroll(state, 0);
        } else {
            const SDL_Rect card = getThemeCardRect(state.selectedTheme, state.activeFontSize, 0);
            ensureRectVisibleInContent(state, card);
        }
    }

    if (down) {
        if (state.selectedTheme + kThemeCardColumns < XPlayerThemeCount) {
            state.selectedTheme += kThemeCardColumns;
            state.themeSaveAttempted = false;
            state.lastThemeTap = -1;
            const SDL_Rect card = getThemeCardRect(state.selectedTheme, state.activeFontSize, 0);
            ensureRectVisibleInContent(state, card);
        } else if (fontCount > 0) {
            state.focusOnFontSection = true;
            state.focusOnFontBold = false;
            state.focusOnFontSizeSection = false;
            state.focusOnTransparentPanelsSection = false;
            state.fontSaveAttempted = false;
            const SDL_Rect r = getLayoutRect(kFontComboRect, state.activeFontSize);
            ensureRectVisibleInContent(state, {r.x, r.y - 44, r.w, r.h + 44});
        } else {
            state.focusOnFontSection = false;
            state.focusOnFontBold = false;
            state.focusOnFontSizeSection = true;
            state.focusOnTransparentPanelsSection = false;
            state.selectedFontSize = state.activeFontSize;
            const SDL_Rect r = getLayoutRect(kFontSizeOptionRects[state.selectedFontSize],
                                               state.activeFontSize);
            ensureRectVisibleInContent(state, {r.x, r.y - 44, r.w, r.h + 44});
        }
    }

    if (buttonsDown & HidNpadButton_A) {
        applyThemeAtIndex(state, state.selectedTheme);
    }
}

void handleInterfaceConfigViewTouch(InterfaceConfigViewState& state,
                                float touchX,
                                float touchY,
                                bool& sidebarFocused) {
    if (pointInRect(touchX, touchY, kSidebarRect)) {
        focusLeftSidebarBlock(state, sidebarFocused);
        return;
    }

    const auto& fonts = interfaceAvailableFonts();
    const int fontCount = static_cast<int>(fonts.size());
    ensureFontOptionVisible(state, fontCount);

    const int scrollY = state.contentScrollY;
    const int sizePreset = getActiveInterfaceFontSizePreset();
    const SDL_Rect comboRect = offsetRectY(
        getLayoutRect(kFontComboRect, sizePreset),
        scrollY
    );

    if (state.fontDropdownOpen && fontCount > 0) {
        const SDL_Rect popupRect = getFontDropdownRect(
            fontCount,
            sizePreset,
            scrollY
        );
        if (pointInRect(touchX, touchY, popupRect)) {
            sidebarFocused = false;
            state.focusOnFontSection = true;
            state.focusOnFontSizeSection = false;
            state.fontTouchDragging = true;
            state.fontTouchMoved = false;
            state.contentTouchDragging = false;
            state.contentTouchMoved = false;
            state.contentDragTargetDropdown = false;
            state.fontTouchAnchorY = touchY;
            state.lastPointerY = touchY;
            state.dragAccumY = 0.0f;
            state.totalDragDist = 0.0f;
            return;
        }
    }

    const SDL_Rect boldRectTouch = offsetRectY(getLayoutRect(kFontBoldCheckRect, sizePreset), scrollY);
    if (pointInRect(touchX, touchY, boldRectTouch)) {
        sidebarFocused = false;
        state.focusOnFontSection = false;
        state.focusOnFontBold = true;
        state.focusOnFontSizeSection = false;
        state.focusOnTransparentPanelsSection = false;
        state.fontDropdownOpen = false;
        state.fontBold = !state.fontBold;
        if (fontCount > 0) applyFontAtIndex(state, fonts, state.selectedFont);
        return;
    }

    if (fontCount > 0 && pointInRect(touchX, touchY, comboRect)) {
        sidebarFocused = false;
        state.focusOnFontSection = true;
        state.focusOnFontBold = false;
        state.focusOnFontSizeSection = false;
        state.focusOnTransparentPanelsSection = false;
        state.fontTouchDragging = false;
        state.contentTouchDragging = true;
        state.contentTouchMoved = false;
        state.contentDragTargetDropdown = true;
        state.lastPointerY = touchY;
        state.dragAccumY = 0.0f;
        state.totalDragDist = 0.0f;
        ensureFontOptionVisible(state, fontCount);
        return;
    }

    for (int i = 0; i < InterfaceFontSizeCount; ++i) {
        const SDL_Rect sizeRect = offsetRectY(
            getLayoutRect(kFontSizeOptionRects[i], sizePreset),
            scrollY
        );
        if (pointInRect(touchX, touchY, sizeRect)) {
            sidebarFocused = false;
            state.focusOnFontSection = false;
            state.focusOnFontSizeSection = true;
            state.focusOnTransparentPanelsSection = false;
            state.fontDropdownOpen = false;
            state.fontTouchDragging = false;
            state.contentTouchDragging = true;
            state.contentTouchMoved = false;
            state.contentDragTargetDropdown = false;
            state.lastThemeTap = -1;
            state.lastPointerY = touchY;
            state.dragAccumY = 0.0f;
            state.totalDragDist = 0.0f;
            applyFontSizePreset(state, i);
            return;
        }
    }

    const SDL_Rect transparentRect = offsetRectY(
        getLayoutRect(kTransparentPanelsRect, sizePreset),
        scrollY
    );
    if (pointInRect(touchX, touchY, transparentRect)) {
        sidebarFocused = false;
        state.focusOnFontSection = false;
        state.focusOnFontSizeSection = false;
        state.focusOnTransparentPanelsSection = true;
        state.contentItemFocused = true;
        state.fontDropdownOpen = false;
        state.fontTouchDragging = false;
        state.contentTouchDragging = true;
        state.contentTouchMoved = false;
        state.contentDragTargetDropdown = false;
        state.lastThemeTap = -1;
        state.lastPointerY = touchY;
        state.dragAccumY = 0.0f;
        state.totalDragDist = 0.0f;
        const int next = (state.panelOpacity == InterfacePanelOpacitySolid)
            ? InterfacePanelOpacityTransparent
            : InterfacePanelOpacitySolid;
        applyTransparentPanels(state, next);
        return;
    }

    bool touchedThemeCard = false;

    for (int i = 0; i < XPlayerThemeCount; ++i) {
        const SDL_Rect card = getThemeCardRect(i, sizePreset, scrollY);
        if (pointInRect(touchX, touchY, card)) {
            sidebarFocused = false;
            state.focusOnFontSection = false;
            state.focusOnFontSizeSection = false;
            state.focusOnTransparentPanelsSection = false;
            state.fontDropdownOpen = false;
            state.fontTouchDragging = false;
            state.contentTouchDragging = true;
            state.contentTouchMoved = false;
            state.contentDragTargetDropdown = false;
            state.lastPointerY = touchY;
            state.dragAccumY = 0.0f;
            state.totalDragDist = 0.0f;
            touchedThemeCard = true;
            const Uint32 now = SDL_GetTicks();
            if (state.lastThemeTap == i && now - state.lastThemeTapTime <= 650) {
                applyThemeAtIndex(state, i);
            } else {
                state.selectedTheme = i;
                state.themeSaveAttempted = false;
                state.lastThemeTap = i;
                state.lastThemeTapTime = now;
            }
            break;
        }
    }

    if (!touchedThemeCard) {
        state.lastThemeTap = -1;
    }

    if (pointInRect(touchX, touchY, kContentClipRect)) {
        sidebarFocused = false;
        state.fontDropdownOpen = false;
        state.fontTouchDragging = false;
        state.contentTouchDragging = true;
        state.contentTouchMoved = false;
        state.contentDragTargetDropdown = false;
        state.lastPointerY = touchY;
        state.dragAccumY = 0.0f;
        state.totalDragDist = 0.0f;
    }
}

void handleInterfaceConfigViewTouchEvent(InterfaceConfigViewState& state,
                                     const SDL_Event& event,
                                     int renderW,
                                     int renderH,
                                     bool& sidebarFocused) {
    const bool isFingerDown = (event.type == SDL_FINGERDOWN);
    const bool isFingerMotion = (event.type == SDL_FINGERMOTION);
    const bool isFingerUp = (event.type == SDL_FINGERUP);

    const bool isMouseDown = (event.type == SDL_MOUSEBUTTONDOWN &&
                              event.button.button == SDL_BUTTON_LEFT);
    const bool isMouseMotion = (event.type == SDL_MOUSEMOTION);
    const bool isMouseUp = (event.type == SDL_MOUSEBUTTONUP &&
                            event.button.button == SDL_BUTTON_LEFT);

    if (!isFingerDown && !isFingerMotion && !isFingerUp &&
        !isMouseDown && !isMouseMotion && !isMouseUp) {
        return;
    }

    if ((isMouseDown || isMouseMotion || isMouseUp) && state.hasActiveFinger) {
        return;
    }

    if (isFingerMotion && state.hasActiveFinger &&
        event.tfinger.fingerId != state.activeFingerId) {
        return;
    }

    if (isFingerUp && state.hasActiveFinger &&
        event.tfinger.fingerId != state.activeFingerId) {
        return;
    }

    const auto& fonts = interfaceAvailableFonts();
    const int fontCount = static_cast<int>(fonts.size());
    const int sizePreset = state.activeFontSize;

    float x = 0.0f;
    float y = 0.0f;

    if (isFingerDown || isFingerMotion || isFingerUp) {
        x = event.tfinger.x * static_cast<float>(renderW);
        y = event.tfinger.y * static_cast<float>(renderH);
    } else {
        if (isMouseMotion && (event.motion.state & SDL_BUTTON_LMASK) == 0 &&
            !state.fontTouchDragging && !state.contentTouchDragging) {
            return;
        }
        x = static_cast<float>(event.button.x);
        y = static_cast<float>(event.button.y);
    }

    if (isFingerDown || isMouseDown) {
        if (isFingerDown) {
            state.hasActiveFinger = true;
            state.activeFingerId = event.tfinger.fingerId;
        }
        handleInterfaceConfigViewTouch(state, x, y, sidebarFocused);
        return;
    }

    if (isFingerMotion || isMouseMotion) {
        const float stepDelta = y - state.lastPointerY;
        state.lastPointerY = y;
        state.totalDragDist += std::fabs(stepDelta);

        if ((stepDelta < 0.0f && state.dragAccumY > 0.0f) ||
            (stepDelta > 0.0f && state.dragAccumY < 0.0f)) {
            state.dragAccumY = 0.0f;
        }
        state.dragAccumY += stepDelta;

        if (state.totalDragDist >= kFontTapMoveThreshold) {
            state.fontTouchMoved = true;
            state.contentTouchMoved = true;
        }

        if (state.fontTouchDragging && state.fontDropdownOpen && fontCount > 0) {
            const int visibleCount = std::min(fontCount, kMaxVisibleFontOptions);
            const int maxOffset = std::max(0, fontCount - visibleCount);

            while (state.dragAccumY <= -kFontDragStepPx) {
                state.dragAccumY += kFontDragStepPx;
                if (state.fontScrollOffset < maxOffset) {
                    ++state.fontScrollOffset;
                    state.selectedFont = clampInt(state.fontScrollOffset + visibleCount - 1,
                                                  0, fontCount - 1);
                } else {
                    state.selectedFont = clampInt(state.selectedFont + 1, 0, fontCount - 1);
                }
            }

            while (state.dragAccumY >= kFontDragStepPx) {
                state.dragAccumY -= kFontDragStepPx;
                if (state.fontScrollOffset > 0) {
                    --state.fontScrollOffset;
                    state.selectedFont = clampInt(state.fontScrollOffset, 0, fontCount - 1);
                } else {
                    state.selectedFont = clampInt(state.selectedFont - 1, 0, fontCount - 1);
                }
            }
            return;
        }

        if (state.contentTouchDragging) {
            const float stepPx = static_cast<float>(kContentDragStepPx);
            while (state.dragAccumY <= -stepPx) {
                state.dragAccumY += stepPx;
                setContentScroll(state, state.contentScrollY + kContentDragStepPx);
            }

            while (state.dragAccumY >= stepPx) {
                state.dragAccumY -= stepPx;
                setContentScroll(state, state.contentScrollY - kContentDragStepPx);
            }
        }
        return;
    }

    if (isFingerUp || isMouseUp) {
        if (isFingerUp) {
            state.hasActiveFinger = false;
            state.activeFingerId = 0;
        }

        const bool wasDrag = state.fontTouchMoved ||
                             state.contentTouchMoved ||
                             (state.totalDragDist >= kFontTapMoveThreshold);

        const bool wasDropdownDrag = state.fontTouchDragging;
        const bool wasContentDrag = state.contentTouchDragging;
        const bool toggleDropdownOnTap = state.contentDragTargetDropdown;

        state.fontTouchDragging = false;
        state.fontTouchMoved = false;
        state.contentTouchDragging = false;
        state.contentTouchMoved = false;
        state.contentDragTargetDropdown = false;
        state.dragAccumY = 0.0f;
        state.totalDragDist = 0.0f;

        if (wasDropdownDrag && !wasDrag && state.fontDropdownOpen && fontCount > 0) {
            const int scrollY = state.contentScrollY;
            const int visibleCount = std::min(fontCount, kMaxVisibleFontOptions);
            const int maxOffset = std::max(0, fontCount - visibleCount);
            const int startIdx = clampInt(state.fontScrollOffset, 0, maxOffset);

            for (int row = 0; row < visibleCount; ++row) {
                const SDL_Rect itemRect = {
                    kFontDropdownX,
                    getLayoutY(kFontDropdownY, sizePreset) -
                        scrollY + row * kFontOptionH,
                    kFontDropdownW,
                    kFontOptionH
                };
                if (pointInRect(x, y, itemRect)) {
                    sidebarFocused = false;
                    state.focusOnFontSection = true;
                    state.focusOnFontBold = false;
                    state.focusOnFontSizeSection = false;
                    applyFontAtIndex(state, fonts, startIdx + row);
                    state.fontDropdownOpen = false;
                    gLastDropdownToggleTicks = SDL_GetTicks();
                    return;
                }
            }
        }

        if (wasContentDrag && !wasDrag && toggleDropdownOnTap && fontCount > 0) {
            const int scrollY = state.contentScrollY;
            const SDL_Rect comboRect = offsetRectY(
                getLayoutRect(kFontComboRect, sizePreset),
                scrollY
            );
            const Uint32 now = SDL_GetTicks();
            if (pointInRect(x, y, comboRect) &&
                (now - gLastDropdownToggleTicks >= kDropdownToggleDebounceMs)) {
                state.fontDropdownOpen = !state.fontDropdownOpen;
                gLastDropdownToggleTicks = now;
                if (state.fontDropdownOpen) {
                    ensureFontOptionVisible(state, fontCount);
                }
            }
        }
    }
}

void drawInterfaceConfigViewContent(SDL_Renderer* renderer,
                                const InterfaceConfigViewState& state,
                                bool focused,
                                const SDL_Color& textColor,
                                const SDL_Color& mutedColor) {
    if (!renderer) {
        return;
    }

    SDL_Rect prevClip = {};
    const SDL_bool hadClip = SDL_RenderIsClipEnabled(renderer);
    SDL_RenderGetClipRect(renderer, &prevClip);

    SDL_Rect combined = kContentClipRect;
    if (hadClip) {
        SDL_Rect inter = {};
        if (!SDL_IntersectRect(&kContentClipRect, &prevClip, &inter)) {
            return;
        }
        combined = inter;
    }
    SDL_RenderSetClipRect(renderer, &combined);

    const int scrollY = state.contentScrollY;
    const int sizePreset = getActiveInterfaceFontSizePreset();
    const int currentTheme = xPlayerCurrentTheme();
    const XPlayerThemePalette& activePalette = xPlayerPalette(currentTheme);

    drawUITextStyled(renderer, "Choose an appearance", nullptr, kContentLeftX,
                     kAppearanceTitleY - scrollY,
                     scalePlaybackTitleFontSize(sizePreset),
                     textColor, true, UITextAlign::Left, -1);

    const int themeNameFontSize = scalePlaybackTitleFontSize(sizePreset);
    const int themeDescFontSize = scalePlaybackDescFontSize(sizePreset);
    const int activeBadgeFontSize = std::max(10, scaleValueFontSize(sizePreset) - 4);
    const int readyBadgeFontSize = std::max(10, scaleValueFontSize(sizePreset) - 4);

    for (int i = 0; i < XPlayerThemeCount; ++i) {
        const SDL_Rect card = getThemeCardRect(i, sizePreset, scrollY);
        const XPlayerThemePalette& preview = xPlayerPalette(i);

        const bool selected = (focused && !state.focusOnFontSection && !state.focusOnFontBold && !state.focusOnFontSizeSection &&
                               !state.focusOnTransparentPanelsSection &&
                               state.contentItemFocused && state.selectedTheme == i);
        if (selected) {
            drawXPlayerGradientRect(renderer, card,
                                    xPlayerPalette(xPlayerCurrentTheme()).darkBlue,
                                    xPlayerPalette(xPlayerCurrentTheme()).darkRed);
        } else {
            SDL_SetRenderDrawColor(renderer, 16, 23, 38, 255);
            SDL_RenderFillRect(renderer, &card);
        }

        if (selected) {
            drawXPlayerActiveFrame(renderer, card);
        } else {
            drawXPlayerBrowserFrame(renderer, card);
        }

        const SDL_Rect previewBand = {
            card.x + 14,
            card.y + 8,
            card.w - 28,
            6
        };
        drawXPlayerGradientRect(renderer, previewBand,
                                preview.accentBlue, preview.accentRed);

        const int badgeFontSize = (currentTheme == i) ? activeBadgeFontSize : readyBadgeFontSize;
        const int badgeY = card.y + card.h - badgeFontSize - 10;
        const int cardTextLeft = card.x + 14;
        const int cardTextRight = card.x + card.w - 14;

        const int nameY = card.y + 18;
        const int descY = nameY + themeNameFontSize + 4;
        const std::vector<std::string> descLines = splitThemeDescription(themeDescription(i));

        const int bodyClipBottom = (currentTheme == i || state.selectedTheme == i)
            ? std::max(descY + 4, badgeY - 4)
            : (card.y + card.h - 10);
        const SDL_Rect cardBodyClip = {
            cardTextLeft,
            nameY,
            std::max(1, cardTextRight - cardTextLeft),
            std::max(1, bodyClipBottom - nameY)
        };

        const SDL_Color titleColor = selected ? SDL_Color{245, 248, 255, 255}
                                               : SDL_Color{235, 240, 248, 255};
        drawClippedInterfaceText(renderer, cardBodyClip, xPlayerThemeName(i),
                                 nullptr, cardTextLeft, nameY, themeNameFontSize,
                                 titleColor, true);

        for (size_t lineIdx = 0; lineIdx < descLines.size(); ++lineIdx) {
            const int lineY = descY + static_cast<int>(lineIdx) * (themeDescFontSize + 2);
            drawClippedInterfaceText(renderer, cardBodyClip, descLines[lineIdx].c_str(),
                                     nullptr, cardTextLeft, lineY, themeDescFontSize,
                                     mutedColor, false);
        }

        const SDL_Rect cardBadgeClip = {
            cardTextLeft,
            badgeY,
            std::max(1, cardTextRight - cardTextLeft),
            std::max(1, badgeFontSize + 4)
        };

        if (currentTheme == i) {
            drawClippedInterfaceText(renderer, cardBadgeClip, "ACTIVE", nullptr,
                                     cardTextLeft, badgeY, activeBadgeFontSize,
                                     preview.accentBlue, true);
        } else if (state.selectedTheme == i) {
            drawClippedInterfaceText(renderer, cardBadgeClip, "READY TO APPLY", nullptr,
                                     cardTextLeft, badgeY, readyBadgeFontSize,
                                     preview.accentBlue, true);
        }
    }

    const Uint32 now = SDL_GetTicks();
    const bool themeLockActive = isThemeSaveLockActive(now) &&
                                 (state.selectedTheme == currentTheme) &&
                                 state.themeSaveAttempted &&
                                 state.themeSaved;
    const char* statusText = state.selectedTheme != currentTheme
        ? "Press A or double tap the selected card to apply."
        : themeLockActive
            ? "Theme saved to SD card."
            : "Current theme is active.";
    const SDL_Color statusColor = themeLockActive
        ? SDL_Color{70, 220, 145, 255}
        : mutedColor;

    const int statusFontSize = scalePlaybackStatusFontSize(sizePreset);
    const int statusY = getAppearanceBottomY(sizePreset, scrollY) + 12;
    const SDL_Rect statusClip = {
        kContentLeftX,
        statusY,
        904,
        std::max(1, statusFontSize + 6)
    };
    drawClippedInterfaceText(renderer, statusClip, statusText, nullptr,
                             kContentLeftX, statusY, statusFontSize,
                             statusColor, false);

    const SDL_Rect firstDivider = {
        kContentLeftX,
        getLayoutY(kFirstDividerBaseY, sizePreset) - scrollY,
        904,
        2
    };
    SDL_SetRenderDrawColor(renderer, 52, 68, 98, 255);
    SDL_RenderFillRect(renderer, &firstDivider);

    const auto& fonts = interfaceAvailableFonts();
    const int fontCount = static_cast<int>(fonts.size());

    drawUITextStyled(renderer, "Choose a font", nullptr, kContentLeftX,
                     getLayoutY(kChooseFontLabelY, sizePreset) - scrollY,
                     scalePlaybackTitleFontSize(sizePreset),
                     textColor, true, UITextAlign::Left, -1);

    const SDL_Rect comboRect = offsetRectY(
        getLayoutRect(kFontComboRect, sizePreset),
        scrollY
    );
    SDL_SetRenderDrawColor(renderer, 16, 23, 38, 255);
    SDL_RenderFillRect(renderer, &comboRect);

    if (focused && state.focusOnFontSection) {
        drawXPlayerActiveFrame(renderer, comboRect);
    } else {
        drawXPlayerBrowserFrame(renderer, comboRect);
    }

    if (fontCount > 0) {
        const int shownIdx = clampInt(state.selectedFont, 0, fontCount - 1);
        const char* itemFontPtr = state.fontBold
            ? fonts[shownIdx].boldPath.c_str()
            : fonts[shownIdx].regularPath.c_str();
        const int comboTextSize = scaleValueFontSize(sizePreset);
        const int comboTextY = comboRect.y + std::max(6, (comboRect.h - comboTextSize) / 2 - 2);

        const char* badgeText = (state.activeFont == shownIdx) ? "ACTIVE" : "SELECT";
        const SDL_Color& badgeColor = (state.activeFont == shownIdx)
            ? activePalette.accentBlue
            : mutedColor;
        const int badgeSize = scaleValueFontSize(sizePreset);
        const int arrowSize = scaleValueFontSize(sizePreset);

        const int badgeW = measureInterfaceTextWidth(
            badgeText, nullptr, badgeSize, state.activeFont == shownIdx);
        const int arrowW = measureInterfaceTextWidth("v", nullptr, arrowSize, true);
        const int arrowX = comboRect.x + comboRect.w - 18 - arrowW;
        const int badgeX = arrowX - 18 - badgeW;

        const int nameLeft = comboRect.x + 14;
        const int nameClipRight = std::max(nameLeft + 40, badgeX - 12);
        const SDL_Rect comboNameClip = {
            nameLeft,
            comboRect.y + 4,
            nameClipRight - nameLeft,
            std::max(1, comboRect.h - 8)
        };

        drawClippedInterfaceText(renderer, comboNameClip,
                                 fonts[shownIdx].displayName.c_str(),
                                 itemFontPtr, nameLeft, comboTextY,
                                 comboTextSize, textColor, true);

        drawUITextStyled(renderer, badgeText, nullptr,
                         badgeX,
                         comboRect.y + std::max(8, (comboRect.h - badgeSize) / 2 - 1),
                         badgeSize,
                         badgeColor, state.activeFont == shownIdx,
                         UITextAlign::Left, -1);

        const char* arrowText = state.fontDropdownOpen ? "^" : "v";
        drawUITextStyled(renderer, arrowText, nullptr,
                         arrowX,
                         comboRect.y + std::max(7, (comboRect.h - arrowSize) / 2 - 1),
                         arrowSize,
                         textColor, true, UITextAlign::Left, -1);
    }

    // Bold checkbox
    {
        const SDL_Rect boldRect = offsetRectY(getLayoutRect(kFontBoldCheckRect, sizePreset), scrollY);
        SDL_SetRenderDrawColor(renderer, 16, 23, 38, 255);
        SDL_RenderFillRect(renderer, &boldRect);
        if (focused && state.focusOnFontBold) {
            drawXPlayerActiveFrame(renderer, boldRect);
        } else {
            drawXPlayerBrowserFrame(renderer, boldRect);
        }

        const int boxSize = 24;
        const int boxX = boldRect.x + 12;
        const int boxY = boldRect.y + (boldRect.h - boxSize) / 2;
        const SDL_Rect boxRect = {boxX, boxY, boxSize, boxSize};
        SDL_SetRenderDrawColor(renderer, 24, 34, 52, 255);
        SDL_RenderFillRect(renderer, &boxRect);
        SDL_SetRenderDrawColor(renderer, activePalette.accentBlue.r, activePalette.accentBlue.g, activePalette.accentBlue.b, 255);
        SDL_RenderDrawRect(renderer, &boxRect);
        if (state.fontBold) {
            const SDL_Rect inner = {boxX + 4, boxY + 4, boxSize - 8, boxSize - 8};
            drawXPlayerGradientRect(renderer, inner, activePalette.accentBlue, activePalette.accentRed);
        }
        const int boldLabelSize = scaleValueFontSize(sizePreset);
        drawUITextStyled(renderer, "Bold", nullptr,
                         boxX + boxSize + 10,
                         boldRect.y + std::max(6, (boldRect.h - boldLabelSize) / 2 - 2),
                         boldLabelSize, state.fontBold ? textColor : mutedColor, state.fontBold,
                         UITextAlign::Left, -1);
    }

    const bool fontLockActive = isFontSaveLockActive(now);
    const char* fontExplanationText = (fontCount <= 0)
        ? "No fonts found in romfs:/resources/fonts."
        : fontLockActive
            ? "Font applied and saved to SD card."
            : (state.fontSaveAttempted && !state.fontSaved)
                ? "Font applied for this session; SD save failed."
                : (state.selectedFont != state.activeFont)
                    ? "Press A or tap to apply the selected font."
                    : "Active interface typeface.";
    const SDL_Color fontExplanationColor = fontLockActive
        ? SDL_Color{70, 220, 145, 255}
        : mutedColor;
    const int fontExpFontSize = scalePlaybackStatusFontSize(sizePreset);
    const int fontExpY = getLayoutY(kFontStatusY, sizePreset) - scrollY;
    const SDL_Rect fontExpClip = {
        kContentLeftX,
        fontExpY,
        904,
        std::max(1, fontExpFontSize + 6)
    };
    drawClippedInterfaceText(renderer, fontExpClip, fontExplanationText, nullptr,
                             kContentLeftX, fontExpY, fontExpFontSize,
                             fontExplanationColor, false);

    const SDL_Rect secondDivider = {
        kContentLeftX,
        getLayoutY(kSecondDividerBaseY, sizePreset) - scrollY,
        904,
        2
    };
    SDL_SetRenderDrawColor(renderer, 52, 68, 98, 255);
    SDL_RenderFillRect(renderer, &secondDivider);

    drawUITextStyled(renderer, "Font size", nullptr, kContentLeftX,
                     getLayoutY(kFontSizeLabelY, sizePreset) - scrollY,
                     scalePlaybackTitleFontSize(sizePreset),
                     textColor, true, UITextAlign::Left, -1);

    for (int i = 0; i < InterfaceFontSizeCount; ++i) {
        const SDL_Rect optRect = offsetRectY(
            getLayoutRect(kFontSizeOptionRects[i], sizePreset),
            scrollY
        );
        const bool isSelected = (state.selectedFontSize == i);
        const bool isActive = (state.activeFontSize == i);

        if (isActive) {
            drawXPlayerGradientRect(renderer, optRect,
                                    activePalette.darkBlue, activePalette.darkRed);
        } else {
            SDL_SetRenderDrawColor(renderer, 16, 23, 38, 255);
            SDL_RenderFillRect(renderer, &optRect);
        }

        if (focused && state.focusOnFontSizeSection && isSelected) {
            drawXPlayerActiveFrame(renderer, optRect);
        } else {
            drawXPlayerBrowserFrame(renderer, optRect);
        }

        const int optionTextSize = scaleValueFontSize(sizePreset);
        const int optionTextY = optRect.y + std::max(6, (optRect.h - optionTextSize) / 2 - 2);
        const SDL_Rect optClip = {
            optRect.x + 8,
            optRect.y + 4,
            std::max(1, optRect.w - 16),
            std::max(1, optRect.h - 8)
        };

        SDL_Rect combinedOptClip = {};
        if (SDL_IntersectRect(&combined, &optClip, &combinedOptClip)) {
            SDL_RenderSetClipRect(renderer, &combinedOptClip);
            drawUITextStyled(renderer, kFontSizeNames[i], nullptr,
                             optRect.x + optRect.w / 2,
                             optionTextY,
                             optionTextSize,
                             (isSelected || isActive) ? textColor : mutedColor,
                             isSelected || isActive,
                             UITextAlign::CenterAtX,
                             optRect.x + optRect.w / 2);
            SDL_RenderSetClipRect(renderer, &combined);
        }
    }

    const bool fontSizeLockActive = isFontSizeSaveLockActive(now);
    const char* fontSizeExplanationText = fontSizeLockActive
        ? "Font size applied and saved to SD card."
        : (gFontSizeSaveLockUntilTick == 0 && state.selectedFontSize == state.activeFontSize && !gFontSizeSaveSucceeded)
            ? "Adjusts text scale across configuration screens."
            : !gFontSizeSaveSucceeded
                ? "Font size applied for this session; SD save failed."
                : "Adjusts text scale across configuration screens.";
    const SDL_Color fontSizeExplanationColor = fontSizeLockActive
        ? SDL_Color{70, 220, 145, 255}
        : mutedColor;
    const int fontSizeExpFontSize = scalePlaybackStatusFontSize(sizePreset);
    const int fontSizeExpY = getLayoutY(kFontSizeStatusY, sizePreset) -
                             scrollY;
    const SDL_Rect fontSizeExpClip = {
        kContentLeftX,
        fontSizeExpY,
        904,
        std::max(1, fontSizeExpFontSize + 6)
    };
    drawClippedInterfaceText(renderer, fontSizeExpClip, fontSizeExplanationText, nullptr,
                             kContentLeftX, fontSizeExpY, fontSizeExpFontSize,
                             fontSizeExplanationColor, false);

    const SDL_Rect thirdDivider = {
        kContentLeftX,
        getLayoutY(kThirdDividerBaseY, sizePreset) - scrollY,
        904,
        2
    };
    SDL_SetRenderDrawColor(renderer, 52, 68, 98, 255);
    SDL_RenderFillRect(renderer, &thirdDivider);

    drawUITextStyled(renderer, "Transparent panels", nullptr, kContentLeftX,
                     getLayoutY(kTransparentPanelsLabelY, sizePreset) - scrollY,
                     scalePlaybackTitleFontSize(sizePreset),
                     textColor, true, UITextAlign::Left, -1);

    const SDL_Rect transparentRect = offsetRectY(
        getLayoutRect(kTransparentPanelsRect, sizePreset),
        scrollY
    );
    SDL_SetRenderDrawColor(renderer, 16, 23, 38, 255);
    SDL_RenderFillRect(renderer, &transparentRect);
    if (focused && state.focusOnTransparentPanelsSection && state.contentItemFocused) {
        drawXPlayerActiveFrame(renderer, transparentRect);
    } else {
        drawXPlayerBrowserFrame(renderer, transparentRect);
    }

    const bool transparentOn = (state.panelOpacity != InterfacePanelOpacitySolid);
    const char* transparentLabel = transparentOn ? "ON" : "OFF";
    const int transparentTextSize = scaleValueFontSize(sizePreset);

    // Toggle track
    const int trackW = 74;
    const int trackH = 30;
    const int trackX = transparentRect.x + 16;
    const int trackY = transparentRect.y + (transparentRect.h - trackH) / 2;
    const SDL_Rect trackRect = {trackX, trackY, trackW, trackH};
    if (transparentOn) {
        drawXPlayerGradientRect(renderer, trackRect, activePalette.accentBlue, activePalette.accentRed);
    } else {
        drawXPlayerGradientRect(renderer, trackRect, activePalette.darkBlue, activePalette.darkRed);
    }
    SDL_SetRenderDrawColor(renderer, activePalette.accentBlue.r, activePalette.accentBlue.g, activePalette.accentBlue.b, 255);
    SDL_RenderDrawLine(renderer, trackRect.x, trackRect.y, trackRect.x + trackRect.w - 1, trackRect.y);
    SDL_RenderDrawLine(renderer, trackRect.x, trackRect.y + trackRect.h - 1, trackRect.x + trackRect.w - 1, trackRect.y + trackRect.h - 1);
    SDL_SetRenderDrawColor(renderer, activePalette.accentRed.r, activePalette.accentRed.g, activePalette.accentRed.b, 255);
    SDL_RenderDrawLine(renderer, trackRect.x, trackRect.y, trackRect.x, trackRect.y + trackRect.h - 1);
    SDL_RenderDrawLine(renderer, trackRect.x + trackRect.w - 1, trackRect.y, trackRect.x + trackRect.w - 1, trackRect.y + trackRect.h - 1);

    // Knob
    const int knobPad = 3;
    const int knobSize = trackH - knobPad * 2;
    const int knobX = transparentOn ? (trackX + trackW - knobPad - knobSize) : (trackX + knobPad);
    const SDL_Rect knobRect = {knobX, trackY + knobPad, knobSize, knobSize};
    SDL_SetRenderDrawColor(renderer, 240, 244, 250, 255);
    SDL_RenderFillRect(renderer, &knobRect);

    const int labelX = trackX + trackW + 18;
    const int transparentTextY = transparentRect.y + std::max(6, (transparentRect.h - transparentTextSize) / 2 - 2);
    drawUITextStyled(renderer, transparentLabel, nullptr,
                     labelX,
                     transparentTextY,
                     transparentTextSize,
                     transparentOn ? activePalette.accentBlue : mutedColor,
                     true,
                     UITextAlign::Left, -1);

    const bool transparentLockActive = isTransparentPanelsSaveLockActive(now);
    const char* transparentExplanationText = transparentLockActive
        ? (state.transparentPanelsSaved ? "Transparent panels saved to SD card."
                                        : "Applied for this session; SD save failed.")
        : "Affects large panels in Settings, File Browser and About.";
    const SDL_Color transparentExplanationColor = transparentLockActive
        ? (state.transparentPanelsSaved ? SDL_Color{70, 220, 145, 255} : mutedColor)
        : mutedColor;
    const int transparentExpFontSize = scalePlaybackStatusFontSize(sizePreset);
    const int transparentExpY = getLayoutY(kTransparentPanelsStatusY, sizePreset) - scrollY;
    const SDL_Rect transparentExpClip = {
        kContentLeftX,
        transparentExpY,
        904,
        std::max(1, transparentExpFontSize + 6)
    };
    drawClippedInterfaceText(renderer, transparentExpClip, transparentExplanationText, nullptr,
                             kContentLeftX, transparentExpY, transparentExpFontSize,
                             transparentExplanationColor, false);

    if (state.fontDropdownOpen && fontCount > 0) {
        const int visibleCount = std::min(fontCount, kMaxVisibleFontOptions);
        const int maxOffset = std::max(0, fontCount - visibleCount);
        const int startIdx = clampInt(state.fontScrollOffset, 0, maxOffset);
        const SDL_Rect popupRect = getFontDropdownRect(
            fontCount,
            sizePreset,
            scrollY
        );

        SDL_SetRenderDrawColor(renderer, 12, 18, 30, 252);
        SDL_RenderFillRect(renderer, &popupRect);
        drawXPlayerActiveFrame(renderer, popupRect);

        for (int row = 0; row < visibleCount; ++row) {
            const int idx = startIdx + row;
            const SDL_Rect itemRect = {
                kFontDropdownX,
                getLayoutY(kFontDropdownY, sizePreset) -
                    scrollY + row * kFontOptionH,
                kFontDropdownW,
                kFontOptionH
            };

            if (idx == state.selectedFont) {
                const SDL_Rect highlightRect = {
                    itemRect.x + 3,
                    itemRect.y + 2,
                    itemRect.w - 6,
                    itemRect.h - 4
                };
                SDL_SetRenderDrawColor(renderer, 30, 44, 72, 255);
                SDL_RenderFillRect(renderer, &highlightRect);
            }

            const int rowFontSize = scaleValueFontSize(sizePreset);
            const int activeBadgeSize = scaleValueFontSize(sizePreset);
            const int badgeW = (state.activeFont == idx)
                ? measureInterfaceTextWidth("ACTIVE", nullptr, activeBadgeSize, true)
                : 0;
            const int badgeX = itemRect.x + itemRect.w - 18 - badgeW;
            const int rowLeft = itemRect.x + 14;
            const int rowRight = (state.activeFont == idx)
                ? std::max(rowLeft + 40, badgeX - 12)
                : (itemRect.x + itemRect.w - 14);

            const SDL_Rect rowNameClip = {
                rowLeft,
                itemRect.y + 3,
                std::max(1, rowRight - rowLeft),
                std::max(1, itemRect.h - 6)
            };

            const char* rowFontPath = state.fontBold
                ? (fonts[idx].boldPath.empty() ? fonts[idx].regularPath.c_str() : fonts[idx].boldPath.c_str())
                : (fonts[idx].regularPath.empty() ? fonts[idx].boldPath.c_str() : fonts[idx].regularPath.c_str());
            drawClippedInterfaceText(renderer, rowNameClip,
                                     fonts[idx].displayName.c_str(),
                                     rowFontPath,
                                     rowLeft,
                                     itemRect.y + std::max(5, (itemRect.h - rowFontSize) / 2 - 2),
                                     rowFontSize,
                                     (idx == state.selectedFont) ? textColor : mutedColor,
                                     idx == state.selectedFont);

            if (state.activeFont == idx) {
                drawUITextStyled(renderer, "ACTIVE", nullptr,
                                 badgeX,
                                 itemRect.y + std::max(7, (itemRect.h - activeBadgeSize) / 2 - 1),
                                 activeBadgeSize,
                                 activePalette.accentBlue, true,
                                 UITextAlign::Left, -1);
            }
        }
    }

    if (hadClip) {
        SDL_RenderSetClipRect(renderer, &prevClip);
    } else {
        SDL_RenderSetClipRect(renderer, nullptr);
    }
}
void cleanupInterfaceConfigViewFontCache() {
    for (auto& e : g_interfaceFontCache) {
        if (e.font) TTF_CloseFont(e.font);
    }
    g_interfaceFontCache.clear();
}
