#include "Config/InterfaceConfigView.h"
#include "Config/InterfaceConfig.h"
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

constexpr const char* kInterfaceFallbackFontPath = "romfs:/resources/fonts/Roboto-Black.ttf";
constexpr int kContentLeftX = 326;
constexpr SDL_Rect kSidebarRect = {48, 93, 246, 575};

constexpr SDL_Rect kContentClipRect = {320, 172, 922, 488};
constexpr int kMaxContentScrollY = 445;
constexpr int kDropdownAutoScrollY = 355;
constexpr int kFontSizeAutoScrollY = 445;
constexpr int kContentDragStepPx = 24;

constexpr int kAppearanceTitleY = 220;
constexpr SDL_Rect kThemeCardRects[] = {
    {326, 268, 285, 132},
    {625, 268, 285, 132},
    {924, 268, 285, 132},
    {326, 405, 285, 152},
    {625, 405, 285, 152},
    {924, 405, 285, 152}
};

constexpr int kFirstDividerBaseY = 670;
constexpr int kChooseFontLabelY = 698;
constexpr SDL_Rect kFontComboRect = {326, 740, 736, 48};
constexpr int kFontStatusY = 796;
constexpr int kFontDropdownX = 326;
constexpr int kFontDropdownY = 794;
constexpr int kFontDropdownW = 736;
constexpr int kFontOptionH = 40;
constexpr int kMaxVisibleFontOptions = 4;

constexpr int kSecondDividerBaseY = 838;
constexpr int kFontSizeLabelY = 866;
constexpr SDL_Rect kFontSizeOptionRects[InterfaceFontSizeCount] = {
    {326, 908, 234, 54},
    {566, 908, 234, 54},
    {806, 908, 234, 54}
};
constexpr int kFontSizeStatusY = 970;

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

constexpr int kFontSizeDelta[InterfaceFontSizeCount] = {
    3,
    7,
    12
};

constexpr float kFontDragStepPx = 22.0f;
constexpr float kFontTapMoveThreshold = 10.0f;
constexpr size_t kMaxDescriptionLineChars = 19;
constexpr Uint32 kDropdownToggleDebounceMs = 180;

Uint32 gLastDropdownToggleTicks = 0;

int measureInterfaceTextWidth(const std::string& text, const char* fontPathPtr, int fontSize) {
    if (text.empty()) {
        return 0;
    }

    if (TTF_WasInit() && fontSize > 0) {
        const std::string resolved = (fontPathPtr && fontPathPtr[0] != '\0')
            ? std::string(fontPathPtr)
            : (getActiveUIFont().empty() ? std::string(kInterfaceFallbackFontPath) : getActiveUIFont());

        TTF_Font* font = TTF_OpenFont(resolved.c_str(), fontSize);
        if (!font && resolved != kInterfaceFallbackFontPath) {
            font = TTF_OpenFont(kInterfaceFallbackFontPath, fontSize);
        }
        if (font) {
            int w = 0;
            int h = 0;
            const int rc = TTF_SizeUTF8(font, text.c_str(), &w, &h);
            TTF_CloseFont(font);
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

int scaledFontSize(int baseSize, int presetIndex) {
    const int idx = clampInt(presetIndex, 0, InterfaceFontSizeCount - 1);
    return std::max(16, baseSize + kFontSizeDelta[idx]);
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

int appearanceCardGapX(int presetIndex) {
    const int idx = clampInt(presetIndex, 0, InterfaceFontSizeCount - 1);
    if (idx == InterfaceFontSizeLarge) {
        return 10;
    }
    return 14;
}

int appearanceCardGrowH(int presetIndex) {
    const int idx = clampInt(presetIndex, 0, InterfaceFontSizeCount - 1);
    if (idx == InterfaceFontSizeSmall) {
        return 0;
    }
    if (idx == InterfaceFontSizeLarge) {
        return 16;
    }
    return 8;
}

int appearanceRowGapY(int presetIndex) {
    const int idx = clampInt(presetIndex, 0, InterfaceFontSizeCount - 1);
    if (idx == InterfaceFontSizeLarge) {
        return 14;
    }
    return 10;
}

SDL_Rect getThemeCardRect(int index, int presetIndex, int scrollY) {
    const int safeIdx = clampInt(index, 0, XPlayerThemeCount - 1);
    const SDL_Rect base = kThemeCardRects[safeIdx];
    const int col = safeIdx % 3;
    const int row = safeIdx / 3;

    constexpr int kAvailableW = 890;
    const int gapX = appearanceCardGapX(presetIndex);
    const int cardW = (kAvailableW - gapX * 2) / 3;

    const int growH = appearanceCardGrowH(presetIndex);
    const int row0H = kThemeCardRects[0].h + growH;
    const int rowGapY = appearanceRowGapY(presetIndex);
    const int cardH = (row == 0) ? row0H : (base.h + growH);

    const int x = kContentLeftX + col * (cardW + gapX);
    const int y = kThemeCardRects[0].y + row * (row0H + rowGapY) - scrollY;
    return {x, y, cardW, cardH};
}

int getAppearanceBottomY(int presetIndex, int scrollY) {
    const SDL_Rect row1Card = getThemeCardRect(3, presetIndex, scrollY);
    return row1Card.y + row1Card.h;
}

const char* displayThemeCardName(int index) {
    if (index == XPlayerThemeNSClassic) {
        return "NS STYLE";
    }
    if (index == XPlayerThemeEmeraldSunset) {
        return "ESMERALD GOLD";
    }
    return xPlayerThemeName(index);
}

void setContentScroll(InterfaceConfigViewState& state, int targetY) {
    state.contentScrollY = clampInt(targetY, 0, kMaxContentScrollY);
}

void focusLeftSidebarBlock(InterfaceConfigViewState& state, bool& sidebarFocused) {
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

SDL_Rect getFontDropdownRect(int fontCount, int scrollY) {
    const int visibleCount = std::min(fontCount, kMaxVisibleFontOptions);
    return {
        kFontDropdownX,
        kFontDropdownY - scrollY,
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
            return "Joy-Con blue to red";
        case XPlayerThemeAuroraNight:
            return "Aurora teal to violet";
        case XPlayerThemeEmeraldSunset:
            return "Emerald to sunset gold";
        case XPlayerThemeObsidianGold:
            return "Obsidian black to gold";
        case XPlayerThemeArcticIce:
            return "Ice blue to silver";
        default:
            return "Violet to neon pink";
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
        return fonts[state.activeFont].romfsPath;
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
    state.fontSaved = setActiveUIFont(fonts[index].romfsPath.c_str());
    if (state.fontSaved) {
        state.activeFont = index;
        state.fontSaved = writeInterfaceConfig(state.activeFontSize,
                                               fonts[index].romfsPath);
    }
    state.fontSaveAttempted = true;
    return state.fontSaved;
}

void applyFontSizePreset(InterfaceConfigViewState& state, int presetIndex) {
    const int idx = clampInt(presetIndex, 0, InterfaceFontSizeCount - 1);
    state.selectedFontSize = idx;
    state.activeFontSize = idx;
    setActiveInterfaceFontSizePreset(idx);

    const auto& fonts = interfaceAvailableFonts();
    writeInterfaceConfig(idx, currentViewFontPath(state, fonts));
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
    state.fontSaved = false;
    state.fontSaveAttempted = false;

    state.focusOnFontSizeSection = false;
    state.selectedFontSize = savedPreset;
    state.activeFontSize = activePreset;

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

    const auto& fonts = interfaceAvailableFonts();
    const int fontCount = static_cast<int>(fonts.size());
    const std::string& activePath = getActiveUIFont();
    for (int i = 0; i < fontCount; ++i) {
        if (fonts[i].romfsPath == activePath) {
            state.activeFont = i;
            state.selectedFont = i;
            break;
        }
    }

    ensureFontOptionVisible(state, fontCount);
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


    const auto& fonts = interfaceAvailableFonts();
    const int fontCount = static_cast<int>(fonts.size());
    ensureFontOptionVisible(state, fontCount);

    if (state.focusOnFontSizeSection) {
        state.fontDropdownOpen = false;
        setContentScroll(state, kFontSizeAutoScrollY);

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
            if (fontCount > 0) {
                state.focusOnFontSection = true;
                setContentScroll(state, kDropdownAutoScrollY);
            } else {
                setContentScroll(state, 0);
            }
        }

        if (down) {
            state.selectedFontSize = state.activeFontSize;
            state.focusOnFontSizeSection = false;
            state.focusOnFontSection = false;
            state.fontDropdownOpen = false;
            sidebarFocused = true;
        }

        if (buttonsDown & HidNpadButton_A) {
            applyFontSizePreset(state, state.selectedFontSize);
        }
        return;
    }

    if (state.focusOnFontSection && fontCount > 0) {
        if (left) {
            state.fontDropdownOpen = false;
            state.fontScrollOffset = 0;
            setContentScroll(state, kDropdownAutoScrollY);
            state.selectedFont = wrapCircularIndex(state.selectedFont, -1, fontCount);
            state.fontSaveAttempted = false;
        }

        if (right) {
            state.fontDropdownOpen = false;
            state.fontScrollOffset = 0;
            setContentScroll(state, kDropdownAutoScrollY);
            state.selectedFont = wrapCircularIndex(state.selectedFont, 1, fontCount);
            state.fontSaveAttempted = false;
        }

        if (up) {
            state.fontDropdownOpen = false;
            state.fontScrollOffset = 0;
            state.focusOnFontSection = false;
            state.fontSaveAttempted = false;
            setContentScroll(state, 0);
        }

        if (down) {
            state.fontDropdownOpen = false;
            state.fontScrollOffset = 0;
            state.focusOnFontSection = false;
            state.focusOnFontSizeSection = true;
            state.selectedFontSize = state.activeFontSize;
            state.fontSaveAttempted = false;
            setContentScroll(state, kFontSizeAutoScrollY);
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
        const int rowStart = (state.selectedTheme / 3) * 3;
        const int rowCount = std::min(3, XPlayerThemeCount - rowStart);
        const int colInRow = state.selectedTheme - rowStart;
        state.selectedTheme = rowStart + wrapCircularIndex(colInRow, -1, rowCount);
        state.themeSaveAttempted = false;
        state.lastThemeTap = -1;
    }

    if (right) {
        const int rowStart = (state.selectedTheme / 3) * 3;
        const int rowCount = std::min(3, XPlayerThemeCount - rowStart);
        const int colInRow = state.selectedTheme - rowStart;
        state.selectedTheme = rowStart + wrapCircularIndex(colInRow, 1, rowCount);
        state.themeSaveAttempted = false;
        state.lastThemeTap = -1;
    }

    if (up && state.selectedTheme >= 3) {
        state.selectedTheme -= 3;
        state.themeSaveAttempted = false;
        state.lastThemeTap = -1;
        setContentScroll(state, 0);
    }

    if (down) {
        if (state.selectedTheme < 3) {
            state.selectedTheme += 3;
            state.themeSaveAttempted = false;
            state.lastThemeTap = -1;
        } else if (fontCount > 0) {
            state.focusOnFontSection = true;
            state.focusOnFontSizeSection = false;
            state.fontSaveAttempted = false;
            setContentScroll(state, kDropdownAutoScrollY);
        } else {
            state.focusOnFontSizeSection = true;
            state.selectedFontSize = state.activeFontSize;
            setContentScroll(state, kFontSizeAutoScrollY);
        }
    }

    if (buttonsDown & HidNpadButton_A) {
        state.themeSaved = xPlayerSetTheme(state.selectedTheme);
        state.themeSaveAttempted = true;
        state.lastThemeTap = -1;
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
    const SDL_Rect comboRect = offsetRectY(kFontComboRect, scrollY);

    if (state.fontDropdownOpen && fontCount > 0) {
        const SDL_Rect popupRect = getFontDropdownRect(fontCount, scrollY);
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

    if (fontCount > 0 && pointInRect(touchX, touchY, comboRect)) {
        sidebarFocused = false;
        state.focusOnFontSection = true;
        state.focusOnFontSizeSection = false;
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
        const SDL_Rect sizeRect = offsetRectY(kFontSizeOptionRects[i], scrollY);
        if (pointInRect(touchX, touchY, sizeRect)) {
            sidebarFocused = false;
            state.focusOnFontSection = false;
            state.focusOnFontSizeSection = true;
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

    bool touchedThemeCard = false;

    for (int i = 0; i < XPlayerThemeCount; ++i) {
        const SDL_Rect card = getThemeCardRect(i, sizePreset, scrollY);
        if (pointInRect(touchX, touchY, card)) {
            sidebarFocused = false;
            state.focusOnFontSection = false;
            state.focusOnFontSizeSection = false;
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
                state.themeSaved = xPlayerSetTheme(i);
                state.themeSaveAttempted = true;
                state.lastThemeTap = -1;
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
                    kFontDropdownY - scrollY + row * kFontOptionH,
                    kFontDropdownW,
                    kFontOptionH
                };
                if (pointInRect(x, y, itemRect)) {
                    sidebarFocused = false;
                    state.focusOnFontSection = true;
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
            const SDL_Rect comboRect = offsetRectY(kFontComboRect, scrollY);
            const Uint32 now = SDL_GetTicks();
            if (pointInRect(x, y, comboRect) &&
                (now - gLastDropdownToggleTicks >= kDropdownToggleDebounceMs)) {
                state.fontDropdownOpen = !state.fontDropdownOpen;
                gLastDropdownToggleTicks = now;
                if (state.fontDropdownOpen) {
                    setContentScroll(state, std::max(state.contentScrollY, kDropdownAutoScrollY));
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

    SDL_Rect prevClip;
    const SDL_bool hadClip = SDL_RenderIsClipEnabled(renderer);
    SDL_RenderGetClipRect(renderer, &prevClip);
    SDL_RenderSetClipRect(renderer, &kContentClipRect);

    const int scrollY = state.contentScrollY;
    const int sizePreset = state.activeFontSize;
    const int currentTheme = xPlayerCurrentTheme();
    const XPlayerThemePalette& activePalette = xPlayerPalette(currentTheme);

    drawUITextStyled(renderer, "Choose an appearance", nullptr, kContentLeftX,
                     kAppearanceTitleY - scrollY,
                     scaledFontSize(28, sizePreset),
                     textColor, true, UITextAlign::Left, -1);

    const int themeNameFontSize = (sizePreset == InterfaceFontSizeSmall) ? 20
                                : (sizePreset == InterfaceFontSizeLarge) ? 28
                                : 24;
    const int themeDescFontSize = (sizePreset == InterfaceFontSizeSmall) ? 16
                                : (sizePreset == InterfaceFontSizeLarge) ? 22
                                : 19;
    const int activeBadgeFontSize = scaledFontSize(13, sizePreset);
    const int readyBadgeFontSize = scaledFontSize(12, sizePreset);

    for (int i = 0; i < XPlayerThemeCount; ++i) {
        const SDL_Rect card = getThemeCardRect(i, sizePreset, scrollY);
        const XPlayerThemePalette& preview = xPlayerPalette(i);

        SDL_SetRenderDrawColor(renderer, 16, 23, 38, 255);
        SDL_RenderFillRect(renderer, &card);

        if (focused && !state.focusOnFontSection && !state.focusOnFontSizeSection &&
            state.selectedTheme == i) {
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

        drawClippedInterfaceText(renderer, cardBodyClip, displayThemeCardName(i),
                                 nullptr, cardTextLeft, nameY, themeNameFontSize,
                                 textColor, true);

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

    const char* statusText = state.selectedTheme != currentTheme
        ? "Press A or double tap the selected card to apply."
        : !state.themeSaveAttempted
            ? "Current theme is active."
            : state.themeSaved
                ? "Theme saved to SD card."
                : "Applied for this session; SD save failed.";

    const int statusFontSize = (sizePreset == InterfaceFontSizeSmall) ? 18
                               : (sizePreset == InterfaceFontSizeLarge) ? 26
                               : 22;
    const int statusY = getAppearanceBottomY(sizePreset, scrollY) + 12;
    const SDL_Rect statusClip = {
        kContentLeftX,
        statusY,
        890,
        std::max(1, statusFontSize + 6)
    };
    drawClippedInterfaceText(renderer, statusClip, statusText, nullptr,
                             kContentLeftX, statusY, statusFontSize,
                             mutedColor, false);

    const SDL_Rect firstDivider = {kContentLeftX, kFirstDividerBaseY - scrollY, 890, 2};
    SDL_SetRenderDrawColor(renderer, 52, 68, 98, 255);
    SDL_RenderFillRect(renderer, &firstDivider);

    const auto& fonts = interfaceAvailableFonts();
    const int fontCount = static_cast<int>(fonts.size());

    drawUITextStyled(renderer, "Choose a font", nullptr, kContentLeftX,
                     kChooseFontLabelY - scrollY,
                     scaledFontSize(24, sizePreset),
                     textColor, true, UITextAlign::Left, -1);

    const SDL_Rect comboRect = offsetRectY(kFontComboRect, scrollY);
    SDL_SetRenderDrawColor(renderer, 16, 23, 38, 255);
    SDL_RenderFillRect(renderer, &comboRect);

    if (focused && state.focusOnFontSection) {
        drawXPlayerActiveFrame(renderer, comboRect);
    } else {
        drawXPlayerBrowserFrame(renderer, comboRect);
    }

    if (fontCount > 0) {
        const int shownIdx = clampInt(state.selectedFont, 0, fontCount - 1);
        const char* itemFontPtr = fonts[shownIdx].romfsPath.c_str();
        const int comboTextSize = scaledFontSize(20, sizePreset);
        const int comboTextY = comboRect.y + std::max(6, (comboRect.h - comboTextSize) / 2 - 2);

        const char* badgeText = (state.activeFont == shownIdx) ? "ACTIVE" : "SELECT";
        const SDL_Color& badgeColor = (state.activeFont == shownIdx)
            ? activePalette.accentBlue
            : mutedColor;
        const int badgeSize = scaledFontSize(15, sizePreset);
        const int arrowSize = scaledFontSize(18, sizePreset);

        const int badgeW = measureInterfaceTextWidth(badgeText, nullptr, badgeSize);
        const int arrowW = measureInterfaceTextWidth("v", nullptr, arrowSize);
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

    const char* fontExplanationText = (fontCount <= 0)
        ? "No fonts found in romfs:/resources/fonts."
        : state.fontSaveAttempted
            ? (state.fontSaved
                ? "Font applied and saved to SD card."
                : "Font applied for this session; SD save failed.")
            : (state.selectedFont != state.activeFont)
                ? "Press A or tap to apply the selected font."
                : "Active interface typeface.";
    const int fontExpFontSize = (sizePreset == InterfaceFontSizeSmall) ? 16
                              : (sizePreset == InterfaceFontSizeLarge) ? 22
                              : 19;
    const int fontExpY = (comboRect.y + comboRect.h) + (kFontStatusY - (kFontComboRect.y + kFontComboRect.h));
    const SDL_Rect fontExpClip = {
        kContentLeftX,
        fontExpY,
        890,
        std::max(1, fontExpFontSize + 6)
    };
    drawClippedInterfaceText(renderer, fontExpClip, fontExplanationText, nullptr,
                             kContentLeftX, fontExpY, fontExpFontSize,
                             mutedColor, false);

    const SDL_Rect secondDivider = {kContentLeftX, kSecondDividerBaseY - scrollY, 890, 2};
    SDL_SetRenderDrawColor(renderer, 52, 68, 98, 255);
    SDL_RenderFillRect(renderer, &secondDivider);

    drawUITextStyled(renderer, "Font size", nullptr, kContentLeftX,
                     kFontSizeLabelY - scrollY,
                     scaledFontSize(23, sizePreset),
                     textColor, true, UITextAlign::Left, -1);

    for (int i = 0; i < InterfaceFontSizeCount; ++i) {
        const SDL_Rect optRect = offsetRectY(kFontSizeOptionRects[i], scrollY);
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

        const int optionBaseSize = (i == InterfaceFontSizeSmall) ? 18
                                   : (i == InterfaceFontSizeLarge) ? 23
                                   : 20;
        const int optionTextSize = scaledFontSize(optionBaseSize, sizePreset);
        const int optionTextY = optRect.y + std::max(6, (optRect.h - optionTextSize) / 2 - 2);
        const SDL_Rect optClip = {
            optRect.x + 8,
            optRect.y + 4,
            std::max(1, optRect.w - 16),
            std::max(1, optRect.h - 8)
        };

        SDL_Rect combinedOptClip = {};
        if (SDL_IntersectRect(&kContentClipRect, &optClip, &combinedOptClip)) {
            SDL_RenderSetClipRect(renderer, &combinedOptClip);
            drawUITextStyled(renderer, kFontSizeNames[i], nullptr,
                             optRect.x + optRect.w / 2,
                             optionTextY,
                             optionTextSize,
                             (isSelected || isActive) ? textColor : mutedColor,
                             isSelected || isActive,
                             UITextAlign::CenterAtX,
                             optRect.x + optRect.w / 2);
            SDL_RenderSetClipRect(renderer, &kContentClipRect);
        }
    }

    const char* fontSizeExplanationText =
        "Adjusts text scale across configuration screens.";
    const int fontSizeExpFontSize = (sizePreset == InterfaceFontSizeSmall) ? 16
                                  : (sizePreset == InterfaceFontSizeLarge) ? 22
                                  : 19;
    const SDL_Rect firstSizeOptRect = offsetRectY(kFontSizeOptionRects[0], scrollY);
    const int fontSizeExpY = (firstSizeOptRect.y + firstSizeOptRect.h) +
                             (kFontSizeStatusY - (kFontSizeOptionRects[0].y + kFontSizeOptionRects[0].h));
    const SDL_Rect fontSizeExpClip = {
        kContentLeftX,
        fontSizeExpY,
        890,
        std::max(1, fontSizeExpFontSize + 6)
    };
    drawClippedInterfaceText(renderer, fontSizeExpClip, fontSizeExplanationText, nullptr,
                             kContentLeftX, fontSizeExpY, fontSizeExpFontSize,
                             mutedColor, false);

    if (state.fontDropdownOpen && fontCount > 0) {
        const int visibleCount = std::min(fontCount, kMaxVisibleFontOptions);
        const int maxOffset = std::max(0, fontCount - visibleCount);
        const int startIdx = clampInt(state.fontScrollOffset, 0, maxOffset);
        const SDL_Rect popupRect = getFontDropdownRect(fontCount, scrollY);

        SDL_SetRenderDrawColor(renderer, 12, 18, 30, 252);
        SDL_RenderFillRect(renderer, &popupRect);
        drawXPlayerActiveFrame(renderer, popupRect);

        for (int row = 0; row < visibleCount; ++row) {
            const int idx = startIdx + row;
            const SDL_Rect itemRect = {
                kFontDropdownX,
                kFontDropdownY - scrollY + row * kFontOptionH,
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

            const int rowFontSize = scaledFontSize(19, sizePreset);
            const int activeBadgeSize = scaledFontSize(15, sizePreset);
            const int badgeW = (state.activeFont == idx)
                ? measureInterfaceTextWidth("ACTIVE", nullptr, activeBadgeSize)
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

            drawClippedInterfaceText(renderer, rowNameClip,
                                     fonts[idx].displayName.c_str(),
                                     fonts[idx].romfsPath.c_str(),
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