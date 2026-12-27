#include "FileBrowser/BrowserView.h"

#include "FileBrowser/BrowserSession.h"
#include "FileBrowser/BrowserCommon.h"
#include "DebugSupport.h"
#include "InterfaceConfig.h"
#include "XPlayerStyle.h"
#include "XPlayerUIDraw.h"
#include "UIFonts.h"
#include "UI/Icons/XPlayerIcons.h"

#include <SDL2/SDL_ttf.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {

struct BrowserTableColumns {
    int nameX;
    int folderIconX;
    int folderTextX;
    int sizeColStartX;
    int sizeColEndX;
    int detailColStartX;
    int detailColEndX;
};

struct BrowserFontCacheEntry {
    std::string path;
    int size;
    TTF_Font* font;
};

constexpr int kBrowserContentX = 307;
constexpr int kBrowserContentW = 930;
constexpr int kBrowserContentRight = kBrowserContentX + kBrowserContentW;

constexpr BrowserTableColumns kBrowserTableCols = {
    307, 320, 342, 940, 1090, 1016, 1227
};

constexpr const char* kBrowserFallbackFontPath = "romfs:/resources/fonts/Roboto-Regular.ttf";
constexpr SDL_Rect kDeleteModalRect = { 340, 240, 600, 210 };
constexpr SDL_Rect kSambaGridClipRect = { kBrowserContentX, 232, kBrowserContentW, 414 };
constexpr int kSambaServerDrawSlots = 9;

static const SDL_Rect sourcePanelRect = { 16, 94, 266, 610 };
static const SDL_Rect localSourceRect = { 31, 211, 235, 86 };
static const SDL_Rect networkSourceRect = { 31, 307, 235, 86 };
static const SDL_Rect usbSourceRect = { 31, 403, 235, 86 };

inline int sambaCardW(int presetIndex) {
    if (presetIndex == InterfaceFontSizeSmall) return 270;
    if (presetIndex == InterfaceFontSizeLarge) return 300;
    return 285;
}
inline int sambaCardH(int presetIndex) {
    if (presetIndex == InterfaceFontSizeSmall) return 120;
    if (presetIndex == InterfaceFontSizeLarge) return 142;
    return 130;
}
inline int sambaCardColStep(int presetIndex) { return sambaCardW(presetIndex) + 15; }
inline int sambaCardRowStep(int presetIndex) { return sambaCardH(presetIndex) + 15; }

struct BrowserListLayout {
    int visibleItems = 0;
    int itemHeight = 0;
    int listStartY = 0;
    int btnX = 0;
    int btnWidth = 0;
    SDL_Rect gridClipRect = {0, 0, 0, 0};
};

static BrowserListLayout makeBrowserListLayout(bool grid, int shiftY, int interfaceFontPreset) {
    BrowserListLayout l;
    l.visibleItems = grid ? kSambaServerDrawSlots : 7;
    l.itemHeight = grid ? sambaCardRowStep(interfaceFontPreset) : 60;
    l.listStartY = (grid ? 236 : 246) + shiftY;
    l.btnX = kBrowserContentX;
    l.btnWidth = kBrowserContentW;
    l.gridClipRect = {
        kSambaGridClipRect.x,
        kSambaGridClipRect.y + shiftY,
        kSambaGridClipRect.w,
        std::max(1, kSambaGridClipRect.h - shiftY)
    };
    return l;
}
constexpr int kBrowserPanelX = 284;
constexpr int kBrowserPanelY = 94;
constexpr int kBrowserPanelW = 980;
constexpr int kBrowserPanelH = 610;
constexpr int kBrowserSubtitleCenterX = kBrowserPanelX + kBrowserPanelW / 2;
constexpr int kBrowserSubtitleX = kBrowserContentX;
constexpr int kBrowserSubtitleStartY = 158;
constexpr int kBrowserSubtitleMaxRightX = kBrowserContentRight - 23;
constexpr int kBrowserExplanationPadX = 20;
constexpr int kBrowserSidebarExitMargin = 20;

static bool gSourceExitFocused = false;

static SDL_Rect getBrowserSidebarExitRect(const SDL_Rect& sourcePanelRect, int sizePreset) {
    const int side = interfaceFontSizeForPreset(sizePreset, 42, 44, 46);

    return {
        sourcePanelRect.x + sourcePanelRect.w - side - kBrowserSidebarExitMargin,
        sourcePanelRect.y + sourcePanelRect.h - side - kBrowserSidebarExitMargin,
        side,
        side
    };
}

static bool pointInBrowserRect(float x, float y, const SDL_Rect& rect) {
    return x >= static_cast<float>(rect.x) &&
           x <= static_cast<float>(rect.x + rect.w) &&
           y >= static_cast<float>(rect.y) &&
           y <= static_cast<float>(rect.y + rect.h);
}

static void drawBrowserSidebarExitButton(SDL_Renderer* renderer,
                                         const SDL_Rect& rect,
                                         bool focused) {
    if (!renderer || rect.w <= 0 || rect.h <= 0)
        return;

    SDL_SetRenderDrawColor(renderer, 16, 23, 38, 255);
    SDL_RenderFillRect(renderer, &rect);

    if (focused)
        drawXPlayerActiveFrame(renderer, rect);
    else
        drawXPlayerBrowserFrame(renderer, rect, 2);

    constexpr int kInnerMargin = 4;
    const SDL_Rect iconRect = {
        rect.x + kInnerMargin,
        rect.y + kInnerMargin,
        rect.w - kInnerMargin * 2,
        rect.h - kInnerMargin * 2
    };

    drawXPlayerExitIcon(renderer, iconRect, focused);
}

static std::string ensureTrailingSlash(std::string text, char slashChar) {
    if (text.empty())
        return text;
    if (text.back() == '/' || text.back() == '\\') {
        text.back() = slashChar;
        return text;
    }
    return text + slashChar;
}

static std::vector<BrowserFontCacheEntry>& browserFontCacheStorage() {
    static std::vector<BrowserFontCacheEntry> cache;
    return cache;
}

static void cleanupBrowserMeasureFonts() {
    auto& cache = browserFontCacheStorage();
    for (auto& entry : cache) {
        if (entry.font) {
            TTF_CloseFont(entry.font);
            entry.font = nullptr;
        }
    }
    cache.clear();
}

static TTF_Font* getCachedBrowserFont(const char* fontPathPtr, int fontSize) {
    if (!TTF_WasInit() || fontSize <= 0)
        return nullptr;

    const std::string resolved = (fontPathPtr && fontPathPtr[0] != '\0')
        ? std::string(fontPathPtr)
        : std::string(kBrowserFallbackFontPath);

    auto& cache = browserFontCacheStorage();
    for (const auto& entry : cache) {
        if (entry.size == fontSize && entry.path == resolved)
            return entry.font;
    }

    TTF_Font* font = TTF_OpenFont(resolved.c_str(), fontSize);
    if (!font && resolved != kBrowserFallbackFontPath)
        font = TTF_OpenFont(kBrowserFallbackFontPath, fontSize);
    cache.push_back({resolved, fontSize, font});
    return font;
}

static int measureBrowserTextWidth(const std::string& text, const char* fontPathPtr, int fontSize) {
    if (text.empty())
        return 0;

    TTF_Font* font = getCachedBrowserFont(fontPathPtr, fontSize);
    if (font) {
        int w = 0;
        int h = 0;
        if (TTF_SizeUTF8(font, text.c_str(), &w, &h) == 0 && w >= 0)
            return w;
    }

    const int approxCharW = std::max(10, (fontSize * 12) / 24);
    return static_cast<int>(text.size()) * approxCharW;
}

static std::vector<std::string> splitUtf8Codepoints(const std::string& str) {
    std::vector<std::string> chars;
    size_t i = 0;
    while (i < str.size()) {
        const unsigned char c = static_cast<unsigned char>(str[i]);
        size_t len = 1;
        if ((c & 0xE0) == 0xC0) {
            len = 2;
        } else if ((c & 0xF0) == 0xE0) {
            len = 3;
        } else if ((c & 0xF8) == 0xF0) {
            len = 4;
        }
        if (i + len > str.size())
            len = 1;
        chars.push_back(str.substr(i, len));
        i += len;
    }
    return chars;
}

static std::string joinUtf8Slice(const std::vector<std::string>& chars, size_t start, size_t count) {
    std::string out;
    const size_t end = std::min(chars.size(), start + count);
    for (size_t i = start; i < end; ++i)
        out += chars[i];
    return out;
}

static std::vector<std::string> wrapSubtitleLines(const std::string& text,
                                                  int maxWidth,
                                                  const char* fontPathPtr,
                                                  int fontSize) {
    std::vector<std::string> lines;
    if (text.empty()) {
        lines.emplace_back();
        return lines;
    }

    const int safeMaxW = std::max(40, maxWidth);
    const std::vector<std::string> chars = splitUtf8Codepoints(text);
    std::string currentLine;
    int lastBreakPosInLine = -1;
    int lastBreakCharCount = 0;

    for (size_t i = 0; i < chars.size(); ++i) {
        const std::string& ch = chars[i];
        if (ch == "\n") {
            lines.push_back(currentLine);
            currentLine.clear();
            lastBreakPosInLine = -1;
            lastBreakCharCount = 0;
            continue;
        }

        std::string candidate = currentLine + ch;
        if (measureBrowserTextWidth(candidate, fontPathPtr, fontSize) <= safeMaxW) {
            currentLine = std::move(candidate);
            if (ch == " " || ch == "/" || ch == "\\" || ch == "-") {
                lastBreakPosInLine = static_cast<int>(currentLine.size());
                lastBreakCharCount = splitUtf8Codepoints(currentLine).size();
            }
            continue;
        }

        if (lastBreakPosInLine > 0 && lastBreakCharCount > 0) {
            const std::string linePart = currentLine.substr(0, static_cast<size_t>(lastBreakPosInLine));
            lines.push_back(linePart);
            const std::vector<std::string> lineChars = splitUtf8Codepoints(currentLine);
            currentLine = joinUtf8Slice(lineChars, static_cast<size_t>(lastBreakCharCount),
                                        lineChars.size() - static_cast<size_t>(lastBreakCharCount)) + ch;
            while (!currentLine.empty() && currentLine.front() == ' ')
                currentLine.erase(currentLine.begin());
            lastBreakPosInLine = -1;
            lastBreakCharCount = 0;
        } else {
            if (!currentLine.empty())
                lines.push_back(currentLine);
            currentLine = ch;
            lastBreakPosInLine = -1;
            lastBreakCharCount = 0;
        }
    }

    if (!currentLine.empty() || lines.empty())
        lines.push_back(currentLine);

    return lines;
}

static int computeSubtitleShiftY(const std::string& subtitle,
                                   int sizePreset,
                                   const char* fontPathPtr);

static std::string fitNameToPixelWidth(const std::string& rawName,
                                       int nameX,
                                       int maxRightX,
                                       const char* fontPathPtr,
                                       int fontSize) {
    const std::vector<std::string> chars = splitUtf8Codepoints(rawName);
    if (chars.empty())
        return rawName;

    const int availableW = std::max(24, maxRightX - nameX);
    const std::string fullPrefixed = "  " + rawName;
    if (measureBrowserTextWidth(fullPrefixed, fontPathPtr, fontSize) <= availableW)
        return fullPrefixed;

    size_t low = 0;
    size_t high = chars.size();
    while (low < high) {
        const size_t mid = low + (high - low + 1) / 2;
        const std::string candidate = "  " + joinUtf8Slice(chars, 0, mid) + "...";
        if (measureBrowserTextWidth(candidate, fontPathPtr, fontSize) <= availableW)
            low = mid;
        else
            high = mid - 1;
    }

    return "  " + joinUtf8Slice(chars, 0, low) + "...";
}

static std::string formatScrolledFileName(const std::string& name,
                                          int nameX,
                                          int maxRightX,
                                          const char* fontPathPtr,
                                          int fontSize,
                                          bool activeScroll,
                                          Uint32 focusStartTick) {
    const std::vector<std::string> chars = splitUtf8Codepoints(name);
    if (chars.empty())
        return name;

    const int availableW = std::max(24, maxRightX - nameX);
    const std::string fullPrefixed = "  " + name;
    if (measureBrowserTextWidth(fullPrefixed, fontPathPtr, fontSize) <= availableW)
        return fullPrefixed;

    if (!activeScroll)
        return fitNameToPixelWidth(name, nameX, maxRightX, fontPathPtr, fontSize);

    size_t maxOffset = chars.size() > 1 ? (chars.size() - 1) : 0;
    for (size_t candidate = 1; candidate < chars.size(); ++candidate) {
        const std::string tail = "  " + joinUtf8Slice(chars, candidate, chars.size() - candidate);
        if (measureBrowserTextWidth(tail, fontPathPtr, fontSize) <= availableW) {
            maxOffset = candidate;
            break;
        }
    }
    if (maxOffset > 200)
        maxOffset = 200;

    constexpr Uint32 kInitialPauseMs = 900;
    constexpr Uint32 kStepMs = 170;
    constexpr Uint32 kEndPauseMs = 2000;

    const Uint32 scrollDurationMs = static_cast<Uint32>(maxOffset) * kStepMs;
    const Uint32 totalCycleMs = kInitialPauseMs + scrollDurationMs + kEndPauseMs;
    const Uint32 elapsed = (SDL_GetTicks() - focusStartTick) % totalCycleMs;

    size_t offset = 0;
    if (elapsed >= kInitialPauseMs && elapsed < kInitialPauseMs + scrollDurationMs)
        offset = static_cast<size_t>((elapsed - kInitialPauseMs) / kStepMs);
    else if (elapsed >= kInitialPauseMs + scrollDurationMs)
        offset = maxOffset;

    return "  " + joinUtf8Slice(chars, offset, chars.size() - offset);
}

static std::string shortenFileName(const std::string& name, size_t maxChars) {
    const std::vector<std::string> chars = splitUtf8Codepoints(name);
    if (chars.size() <= maxChars)
        return name;
    if (maxChars <= 3)
        return joinUtf8Slice(chars, 0, maxChars);
    return joinUtf8Slice(chars, 0, maxChars - 3) + "...";
}

static std::string fitBrowserTextToWidth(const std::string& text,
                                         int maxW,
                                         const char* fontPathPtr,
                                         int fontSize) {
    if (text.empty())
        return text;

    const int availableW = std::max(24, maxW);
    if (measureBrowserTextWidth(text, fontPathPtr, fontSize) <= availableW)
        return text;

    const std::vector<std::string> chars = splitUtf8Codepoints(text);
    if (chars.empty())
        return text;

    size_t low = 0;
    size_t high = chars.size();
    while (low < high) {
        const size_t mid = low + (high - low + 1) / 2;
        const std::string candidate = joinUtf8Slice(chars, 0, mid) + "...";
        if (measureBrowserTextWidth(candidate, fontPathPtr, fontSize) <= availableW)
            low = mid;
        else
            high = mid - 1;
    }

    return joinUtf8Slice(chars, 0, low) + "...";
}

static std::string formatBrowserSizeText(const std::string& rawSize) {
    size_t end = rawSize.find_last_not_of(" \t\r\n");
    if (end == std::string::npos || end < 1)
        return rawSize;

    const std::string trimmed = rawSize.substr(0, end + 1);
    if (trimmed.size() < 2)
        return rawSize;

    const char last1 = static_cast<char>(std::toupper(static_cast<unsigned char>(trimmed[trimmed.size() - 1])));
    const char last2 = static_cast<char>(std::toupper(static_cast<unsigned char>(trimmed[trimmed.size() - 2])));
    if (last2 != 'K' || last1 != 'B')
        return rawSize;

    std::string numPart = trimmed.substr(0, trimmed.size() - 2);
    for (char& c : numPart) {
        if (c == ',')
            c = '.';
    }

    char* parseEnd = nullptr;
    const double kbVal = std::strtod(numPart.c_str(), &parseEnd);
    if (parseEnd == numPart.c_str())
        return rawSize;

    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.1f MB", kbVal / 1024.0);
    std::string formatted(buf);
    for (char& c : formatted) {
        if (c == '.')
            c = ',';
    }
    return formatted;
}

static int selectPresetFontSize(int preset, int smallSize, int mediumSize, int largeSize) {
    switch (preset) {
        case InterfaceFontSizeSmall: return smallSize;
        case InterfaceFontSizeLarge:  return largeSize;
        case InterfaceFontSizeMedium:
        default: return mediumSize;
    }
}

static int browserSectionTitleFontSize(int preset) {
    return selectPresetFontSize(preset, 40, 44, 48);
}

static int sambaAddPlusFontSize(int preset) {
    return selectPresetFontSize(preset, 34, 36, 38);
}

static int deleteModalTitleFontSize(int preset) {
    return selectPresetFontSize(preset, 26, 28, 30);
}

static int browserTableRowFontSize(int preset) {
    return selectPresetFontSize(preset, 24, 26, 28);
}

static int sourceCardTitleFontSize(int preset) {
    return selectPresetFontSize(preset, 28, 32, 36);
}

static int deleteModalActionFontSize(int preset) {
    return selectPresetFontSize(preset, 22, 24, 26);
}

static int browserStatusFontSize(int preset) {
    return selectPresetFontSize(preset, 22, 24, 26);
}

static int browserSubtitleFontSize(int preset) {
    return selectPresetFontSize(preset, 20, 22, 24);
}

static int computeSubtitleShiftY(const std::string& subtitle,
                                   int sizePreset,
                                   const char* fontPathPtr) {
    const int subtitleFontSize = browserSubtitleFontSize(sizePreset);
    const std::vector<std::string> lines = wrapSubtitleLines(
        subtitle, kBrowserSubtitleMaxRightX - kBrowserSubtitleX, fontPathPtr, subtitleFontSize
    );
    const int extraLines = std::max(0, static_cast<int>(lines.size()) - 1);
    const int lineStep = subtitleFontSize + 4;
    return extraLines * lineStep;
}

static int browserTableHeaderFontSize(int preset) {
    return selectPresetFontSize(preset, 20, 22, 24);
}

static int sambaServerNameFontSize(int preset) {
    return selectPresetFontSize(preset, 22, 26, 30);
}

static int browserHelpFontSize(int preset) {
    return selectPresetFontSize(preset, 16, 18, 20);
}

static int browserPreviewErrorFontSize(int preset) {
    return selectPresetFontSize(preset, 14, 16, 18);
}

static int sourceCardSubFontSize(int preset) {
    return selectPresetFontSize(preset, 16, 18, 20);
}

static int sambaCardBodyFontSize(int preset) {
    return selectPresetFontSize(preset, 16, 20, 24);
}

static int browserGuideFontSize(int preset) {
    return selectPresetFontSize(preset, 14, 18, 22);
}

static size_t sambaServerNameMaxChars(int preset) {
    switch (preset) {
        case InterfaceFontSizeSmall: return 22;
        case InterfaceFontSizeLarge: return 15;
        default: return 19;
    }
}

static int defaultSelectedIndexForList(const std::vector<FileBrowserItem>& list) {
    return (!list.empty() && list[0].isParentLink && list.size() > 1) ? 1 : 0;
}

static int maxSambaGridScrollOffset(size_t itemCount) {
    if (itemCount <= 6)
        return 0;
    const int totalRows = static_cast<int>((itemCount + 2) / 3);
    return std::max(0, (totalRows - 2) * 3);
}

static int sambaGridScrollForSelection(int selIndex, int currentOffset, size_t itemCount) {
    const int maxOffset = maxSambaGridScrollOffset(itemCount);
    if (itemCount == 0 || maxOffset == 0)
        return 0;

    int alignedOffset = std::clamp((currentOffset / 3) * 3, 0, maxOffset);
    if (selIndex < alignedOffset)
        alignedOffset = (selIndex / 3) * 3;
    else if (selIndex >= alignedOffset + 6)
        alignedOffset = ((selIndex / 3) - 1) * 3;
    return std::clamp(alignedOffset, 0, maxOffset);
}

static void drawFolderIcon(SDL_Renderer* renderer, int x, int y) {
    if (!renderer)
        return;

    const XPlayerThemePalette& theme = xPlayerPalette(xPlayerCurrentTheme());
    SDL_SetRenderDrawColor(renderer, theme.accentBlue.r, theme.accentBlue.g,
                           theme.accentBlue.b, 255);
    SDL_Rect tab = { x + 3, y + 1, 14, 8 };
    SDL_RenderFillRect(renderer, &tab);

    SDL_SetRenderDrawColor(renderer, theme.frameBlue.r, theme.frameBlue.g,
                           theme.frameBlue.b, 255);
    SDL_Rect body = { x, y + 7, 29, 18 };
    SDL_RenderFillRect(renderer, &body);

    SDL_SetRenderDrawColor(renderer, theme.accentBlue.r, theme.accentBlue.g,
                           theme.accentBlue.b, 255);
    SDL_RenderDrawRect(renderer, &body);
}

static void drawFilledCircle(SDL_Renderer* renderer, int cx, int cy, int radius) {
    if (!renderer || radius <= 0)
        return;

    for (int dy = -radius; dy <= radius; ++dy) {
        const int span = static_cast<int>(
            std::floor(std::sqrt(static_cast<double>(radius * radius - dy * dy))));
        SDL_Rect line = { cx - span, cy + dy, span * 2 + 1, 1 };
        SDL_RenderFillRect(renderer, &line);
    }
}

static void drawCircleOutline(SDL_Renderer* renderer, int cx, int cy, int radius, int thickness) {
    if (!renderer || radius <= 0)
        return;

    for (int t = 0; t < thickness; ++t) {
        const int r = std::max(1, radius - t);
        int x = r;
        int y = 0;
        int err = 1 - r;
        while (x >= y) {
            SDL_Point pts[8] = {
                {cx + x, cy + y}, {cx + y, cy + x},
                {cx - y, cy + x}, {cx - x, cy + y},
                {cx - x, cy - y}, {cx - y, cy - x},
                {cx + y, cy - x}, {cx + x, cy - y}
            };
            SDL_RenderDrawPoints(renderer, pts, 8);
            ++y;
            if (err < 0)
                err += 2 * y + 1;
            else {
                --x;
                err += 2 * (y - x) + 1;
            }
        }
    }
}

static void drawArrowUpDown(SDL_Renderer* renderer, int x, int midY, int size, const SDL_Color& color) {
    if (!renderer)
        return;

    const int headH = std::max(3, size / 3);
    const int topY = midY - size / 2;
    const int botY = midY + size / 2;

    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_RenderDrawLine(renderer, x, topY, x, botY);
    SDL_RenderDrawLine(renderer, x - 1, topY, x - 1, botY);

    for (int i = 0; i < headH; ++i) {
        SDL_RenderDrawLine(renderer, x - i, topY + i, x + i, topY + i);
    }
    for (int i = 0; i < headH; ++i) {
        SDL_RenderDrawLine(renderer, x - i, botY - i, x + i, botY - i);
    }
}

static void drawArrowRight(SDL_Renderer* renderer, int x, int midY, int size, const SDL_Color& color) {
    if (!renderer)
        return;

    const int headW = std::max(3, size / 3);
    const int startX = x;
    const int endX = x + size;

    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_RenderDrawLine(renderer, startX, midY, endX, midY);
    SDL_RenderDrawLine(renderer, startX, midY - 1, endX, midY - 1);

    for (int i = 0; i < headW; ++i) {
        SDL_RenderDrawLine(renderer, endX - i, midY - i, endX - i, midY + i);
    }
}

static void drawBrowserSidebarGuide(SDL_Renderer* renderer,
                                    int originX,
                                    int originY,
                                    int guideFontSize,
                                    const char* fontPathPtr,
                                    const XPlayerThemePalette& theme,
                                    const SDL_Color& textColor,
                                    const SDL_Color& hintText) {
    if (!renderer)
        return;

    const int armLen = std::clamp(guideFontSize - 1, 10, 22);
    const int armThick = std::clamp(guideFontSize / 2 + 1, 6, 12);
    const int dpadCenterX = originX + armLen;
    const int dpadCenterY = originY - std::max(22, armLen + guideFontSize + 8);

    const SDL_Rect vertArm = {
        dpadCenterX - armThick / 2, dpadCenterY - armLen, armThick, armLen * 2
    };
    const SDL_Rect horizArm = {
        dpadCenterX - armLen, dpadCenterY - armThick / 2, armLen * 2, armThick
    };

    SDL_SetRenderDrawColor(renderer, 36, 48, 72, 255);
    SDL_RenderFillRect(renderer, &vertArm);
    SDL_RenderFillRect(renderer, &horizArm);

    SDL_SetRenderDrawColor(renderer, theme.accentBlue.r, theme.accentBlue.g,
                           theme.accentBlue.b, 255);
    SDL_RenderDrawRect(renderer, &vertArm);
    SDL_SetRenderDrawColor(renderer, theme.accentRed.r, theme.accentRed.g,
                           theme.accentRed.b, 255);
    SDL_RenderDrawRect(renderer, &horizArm);

    const int arrowSize = std::clamp(guideFontSize - 1, 10, 22);
    const int dpadHintX = dpadCenterX + armLen + 7;
    const int lineGap = std::max(18, guideFontSize + 5);
    const int topRowY = dpadCenterY - lineGap;
    const int botRowY = dpadCenterY;

    drawArrowUpDown(renderer, dpadHintX + arrowSize / 2,
                    topRowY + guideFontSize / 2, arrowSize, theme.accentBlue);
    drawUITextStyled(renderer, ": SOURCE", fontPathPtr,
                     dpadHintX + arrowSize + 5, topRowY, guideFontSize,
                     hintText, false, UITextAlign::Left, -1);

    drawArrowRight(renderer, dpadHintX,
                   botRowY + guideFontSize / 2, arrowSize, theme.accentRed);
    drawUITextStyled(renderer, ": CONTENT", fontPathPtr,
                     dpadHintX + arrowSize + 5, botRowY, guideFontSize,
                     hintText, false, UITextAlign::Left, -1);

    const int btnRadius = std::clamp(guideFontSize / 2 + 2, 8, 13);
    const int btnGap = std::max(btnRadius * 2 + 5, guideFontSize + 8);
    const int btnCenterX = dpadCenterX;
    const int btnACenterY = originY;
    const int btnBCenterY = originY + btnGap;
    const int labelX = btnCenterX + btnRadius + 7;

    SDL_SetRenderDrawColor(renderer, 20, 28, 44, 255);
    drawFilledCircle(renderer, btnCenterX, btnACenterY, btnRadius);
    SDL_SetRenderDrawColor(renderer, theme.accentBlue.r,
                           theme.accentBlue.g, theme.accentBlue.b, 255);
    drawCircleOutline(renderer, btnCenterX, btnACenterY, btnRadius, 2);

    const int letterSize = std::max(9, btnRadius + 1);
    drawUITextStyled(renderer, "A", fontPathPtr,
                     btnCenterX - letterSize / 3,
                     btnACenterY - letterSize / 2 - 1,
                     letterSize, theme.accentBlue, true,
                     UITextAlign::Left, -1);
    drawUITextStyled(renderer, "OPEN", fontPathPtr,
                     labelX, btnACenterY - guideFontSize / 2 - 1,
                     guideFontSize, textColor, true,
                     UITextAlign::Left, -1);

    SDL_SetRenderDrawColor(renderer, 20, 28, 44, 255);
    drawFilledCircle(renderer, btnCenterX, btnBCenterY, btnRadius);
    SDL_SetRenderDrawColor(renderer, theme.accentRed.r,
                           theme.accentRed.g, theme.accentRed.b, 255);
    drawCircleOutline(renderer, btnCenterX, btnBCenterY, btnRadius, 2);

    drawUITextStyled(renderer, "B", fontPathPtr,
                     btnCenterX - letterSize / 3,
                     btnBCenterY - letterSize / 2 - 1,
                     letterSize, theme.accentRed, true,
                     UITextAlign::Left, -1);
    drawUITextStyled(renderer, "BACK", fontPathPtr,
                     labelX, btnBCenterY - guideFontSize / 2 - 1,
                     guideFontSize, textColor, true,
                     UITextAlign::Left, -1);
}

static void drawBrowserTableHeader(SDL_Renderer* renderer,
                                   const char* detailHeader,
                                   bool gridPage,
                                   int sizePreset,
                                   int shiftY,
                                   const XPlayerThemePalette& theme,
                                   const char* previewMessage,
                                   const char* fontPathPtr) {
    const int headerY = (gridPage ? 204 : 196) + shiftY;
    const int headerFontSize = browserTableHeaderFontSize(sizePreset);
    const int previewFontSize = browserPreviewErrorFontSize(sizePreset);

    if (gridPage) {
        drawUIText(renderer, "SAVED SERVERS", kBrowserSubtitleX, headerY,
                   headerFontSize, theme.accentBlue, true);
        return;
    }

    const bool usbDevicesPage = std::string(detailHeader) == "FS";
    const int effectiveHeaderY = usbDevicesPage ? headerY - 2 : headerY;
    const char* nameHeader = usbDevicesPage ? "DEVICE" : "NAME";

    drawUIText(renderer, nameHeader, kBrowserTableCols.nameX, effectiveHeaderY,
               headerFontSize, theme.accentBlue, true);

    drawUITextStyled(renderer, "SIZE", fontPathPtr,
                     kBrowserTableCols.sizeColEndX, effectiveHeaderY, headerFontSize,
                     theme.accentBlue, true, UITextAlign::Right,
                     kBrowserTableCols.sizeColEndX);

    drawUITextStyled(renderer, detailHeader, fontPathPtr,
                     kBrowserTableCols.detailColEndX, effectiveHeaderY, headerFontSize,
                     theme.accentBlue, true, UITextAlign::Right,
                     kBrowserTableCols.detailColEndX);

    const int headerRuleY = effectiveHeaderY + headerFontSize + 6;
    const SDL_Rect headerRule = {
        kBrowserTableCols.nameX,
        headerRuleY,
        kBrowserTableCols.detailColEndX - kBrowserTableCols.nameX,
        2
    };
    SDL_SetRenderDrawColor(renderer, theme.accentBlue.r, theme.accentBlue.g,
                           theme.accentBlue.b, 255);
    SDL_RenderFillRect(renderer, &headerRule);

    if (!usbDevicesPage && previewMessage && previewMessage[0] != '\0') {
        drawUIText(renderer, previewMessage, 599, headerY, previewFontSize,
                   {255, 145, 120, 255}, false);
    }
}

static void drawBrowserTableRow(SDL_Renderer* renderer,
                                const SDL_Rect& rowRect,
                                int currentY,
                                int sizePreset,
                                const FileBrowserItem& item,
                                bool isSelected,
                                bool sourcePanelFocused,
                                Uint32 focusStartTick,
                                bool truncateDuration,
                                const XPlayerThemePalette& theme,
                                const char* fontPathPtr) {
    if (isSelected)
        drawXPlayerGradientRect(renderer, rowRect, theme.darkBlue, theme.darkRed);
    else {
        SDL_SetRenderDrawColor(renderer, 30, 40, 60, 255);
        SDL_RenderFillRect(renderer, &rowRect);
    }

    if (isSelected && !sourcePanelFocused)
        drawXPlayerActiveFrame(renderer, rowRect);

    SDL_Color textColor = isSelected
        ? SDL_Color{245, 248, 255, 255}
        : SDL_Color{255, 255, 255, 255};

    const int rowFontSize = browserTableRowFontSize(sizePreset);
    const int textY = currentY + std::max(8, (rowRect.h - rowFontSize) / 2 - 2);
    const int folderIconY = currentY + std::max(10, (rowRect.h - 25) / 2);

    const std::string sizeText = formatBrowserSizeText(item.sizeStr);
    const int sizeRightX = kBrowserTableCols.sizeColEndX;
    const int sizeRealW = measureBrowserTextWidth(sizeText, fontPathPtr, rowFontSize);
    const int sizeActualLeftX = sizeRightX - sizeRealW;

    const int clipLeft = kBrowserTableCols.folderIconX;
    const int clipRight = std::max(clipLeft + 48, sizeActualLeftX - 14);

    int nameX = kBrowserTableCols.nameX;
    if (item.isDirectory) {
        drawFolderIcon(renderer, kBrowserTableCols.folderIconX, folderIconY);
        nameX = kBrowserTableCols.folderTextX;
    }

    const bool enableNameScroll = isSelected && !sourcePanelFocused && !item.isParentLink;
    const std::string displayName = item.isParentLink
        ? "  .. Level Up"
        : formatScrolledFileName(item.name, nameX, clipRight, fontPathPtr,
                                 rowFontSize, enableNameScroll, focusStartTick);

    SDL_Rect nameClipRect = {
        clipLeft, rowRect.y + 2,
        std::max(1, clipRight - clipLeft), std::max(1, rowRect.h - 4)
    };
    SDL_RenderSetClipRect(renderer, &nameClipRect);
    drawUITextStyled(renderer, displayName.c_str(), fontPathPtr,
                     nameX, textY, rowFontSize,
                     textColor, false, UITextAlign::Left, -1);
    SDL_RenderSetClipRect(renderer, nullptr);

    drawUITextStyled(renderer, sizeText.c_str(), fontPathPtr,
                     sizeRightX, textY, rowFontSize,
                     textColor, false, UITextAlign::Right, sizeRightX);

    const std::string durationText = truncateDuration
        ? shortenFileName(item.durationStr, 11)
        : item.durationStr;
    drawUITextStyled(renderer, durationText.c_str(), fontPathPtr,
                     kBrowserTableCols.detailColEndX, textY, rowFontSize,
                     textColor, false, UITextAlign::Right,
                     kBrowserTableCols.detailColEndX);
}

static void drawBrowserExplanationPanel(SDL_Renderer* renderer,
                                        const std::vector<std::string>& lines,
                                        int centerX,
                                        int topY,
                                        int fontSize,
                                        int lineStep,
                                        const char* fontPathPtr,
                                        const SDL_Color& textColor) {
    if (lines.empty())
        return;

    int widestLine = 0;
    for (const std::string& line : lines) {
        widestLine = std::max(
            widestLine, measureBrowserTextWidth(line, fontPathPtr, fontSize));
    }

    const int bandW = std::clamp(
        widestLine + kBrowserExplanationPadX * 2, 1, kBrowserPanelW - 40);
    const int bandH = static_cast<int>(lines.size()) * lineStep + 2;
    const SDL_Rect band = {centerX - bandW / 2, topY - 2, bandW, bandH};

    SDL_BlendMode prevBlend = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(renderer, &prevBlend);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 24, 32, 48, 210);
    SDL_RenderFillRect(renderer, &band);
    SDL_SetRenderDrawBlendMode(renderer, prevBlend);

    SDL_Rect prevClip = {};
    const SDL_bool hadClip = SDL_RenderIsClipEnabled(renderer);
    SDL_RenderGetClipRect(renderer, &prevClip);
    SDL_RenderSetClipRect(renderer, &band);
    for (size_t idx = 0; idx < lines.size(); ++idx) {
        drawUITextStyled(renderer, lines[idx].c_str(), fontPathPtr,
                         centerX, topY + static_cast<int>(idx) * lineStep,
                         fontSize, textColor, false,
                         UITextAlign::CenterAtX, -1);
    }
    if (hadClip)
        SDL_RenderSetClipRect(renderer, &prevClip);
    else
        SDL_RenderSetClipRect(renderer, nullptr);
}

static void drawGeneralBrowserFrame(SDL_Renderer* renderer,
                                    const SDL_Rect& sourcePanelRect,
                                    const SDL_Rect& localSourceRect,
                                    const SDL_Rect& networkSourceRect,
                                    const SDL_Rect& usbSourceRect,
                                    bool sourcePanelFocused,
                                    bool sourceExitFocused,
                                    int selectedSource,
                                    bool gridPage,
                                    int sizePreset,
                                    int shiftY,
                                    const char* browserTitle,
                                    const std::string& browserSubtitle,
                                    const char* browserHelp,
                                    const char* previewMessage,
                                    const char* detailHeader) {
    drawXPlayerBackdrop(renderer, 1280, 720);
    const XPlayerThemePalette& theme = xPlayerPalette(xPlayerCurrentTheme());
    const int guideFontSize = browserGuideFontSize(sizePreset);
    const std::string& activeFontPath = getActiveUIFont();
    const char* fontPathPtr = activeFontPath.empty() ? nullptr : activeFontPath.c_str();

    const int sectionTitleFontSize = browserSectionTitleFontSize(sizePreset);
    const int sourceCardTitleSize = sourceCardTitleFontSize(sizePreset);
    const int sourceCardSubSize = sourceCardSubFontSize(sizePreset);
    const int subtitleFontSize = browserSubtitleFontSize(sizePreset);
    const int helpFontSize = browserHelpFontSize(sizePreset);

    drawInterfacePanelFill(renderer, sourcePanelRect, 24, 31, 47);
    if (sourcePanelFocused)
        drawXPlayerActiveFrame(renderer, sourcePanelRect);
    else
        drawXPlayerBrowserFrame(renderer, sourcePanelRect);

    drawUIText(renderer, "SOURCES", 34, 107, sectionTitleFontSize, theme.accentBlue, true);

    const bool highlightSources = !sourceExitFocused;
    auto drawSourceCard = [&](const SDL_Rect& rect,
                              const char* title,
                              const char* subtitle,
                              bool selected,
                              bool enabled) {
        if (highlightSources && selected && enabled)
            drawXPlayerGradientRect(renderer, rect, theme.darkBlue, theme.darkRed);
        else {
            SDL_SetRenderDrawColor(renderer, 30, 40, 60, 255);
            SDL_RenderFillRect(renderer, &rect);
        }

        if (highlightSources && selected) {
            const SDL_Color sourceBorder = sourcePanelFocused
                ? theme.accentBlue : theme.frameBlue;
            const int borderThickness = 4;
            SDL_SetRenderDrawColor(renderer, sourceBorder.r,
                                   sourceBorder.g, sourceBorder.b, 255);
            for (int b = 0; b < borderThickness; ++b) {
                if (rect.w - b * 2 <= 0 || rect.h - b * 2 <= 0)
                    break;
                SDL_Rect borderRect = { rect.x + b, rect.y + b,
                                        rect.w - b * 2, rect.h - b * 2 };
                SDL_RenderDrawRect(renderer, &borderRect);
            }
        }

        SDL_Color titleColor = enabled
            ? ((highlightSources && selected) ? SDL_Color{245, 248, 255, 255}
                                              : SDL_Color{235, 240, 248, 255})
            : SDL_Color{125, 135, 150, 255};
        SDL_Color subColor = enabled
            ? SDL_Color{175, 185, 200, 255}
            : SDL_Color{105, 115, 130, 255};

        int titleSize = sourceCardTitleSize;
        while (titleSize > 16 &&
               measureBrowserTextWidth(title, fontPathPtr, titleSize) > rect.w - 22)
            --titleSize;

        drawUITextStyled(renderer, title, fontPathPtr, rect.x + 11, rect.y + 15,
                         titleSize, titleColor, true, UITextAlign::Left, -1);
        drawUITextStyled(renderer, subtitle, fontPathPtr, rect.x + 11, rect.y + 54,
                         sourceCardSubSize, subColor, false, UITextAlign::Left, -1);
    };

    drawSourceCard(localSourceRect, "Local", "SD card",
                   selectedSource == 0, true);
    drawSourceCard(networkSourceRect, "Network", "SMB servers",
                   selectedSource == 1, true);
    drawSourceCard(usbSourceRect, "USB", "USB drives",
                   selectedSource == 2, true);

    const SDL_Rect exitRect = getBrowserSidebarExitRect(sourcePanelRect, sizePreset);
    const int guideOriginY = std::min(622 - (guideFontSize - 11), exitRect.y - 16) + 20;
    drawBrowserSidebarGuide(renderer, 51, guideOriginY, guideFontSize,
                            fontPathPtr, theme,
                            {235, 240, 248, 255}, {175, 190, 210, 255});

    const bool exitButtonActive = sourcePanelFocused && sourceExitFocused;
	drawBrowserSidebarExitButton(renderer, exitRect, exitButtonActive);

    SDL_Rect browserPanel = {
        kBrowserPanelX, kBrowserPanelY, kBrowserPanelW, kBrowserPanelH
    };
    drawInterfacePanelFill(renderer, browserPanel, 20, 27, 42);
    if (!sourcePanelFocused)
        drawXPlayerActiveFrame(renderer, browserPanel);
    else
        drawXPlayerBrowserFrame(renderer, browserPanel);
    drawXPlayerBrowserFrame(renderer, {8, 8, 1264, 704}, 5);
    const int headerFontSize = interfaceFontSizeForPreset(sizePreset, 50, 54, 58);
    drawUITextStyled(renderer, "FILE BROWSER", fontPathPtr, 48, 18, headerFontSize,
                     theme.accentBlue, true, UITextAlign::Left, -1);

    drawUITextStyled(renderer, browserTitle, fontPathPtr, kBrowserSubtitleX, 107, sectionTitleFontSize,
                     theme.accentBlue, true, UITextAlign::Left, -1);

    const std::vector<std::string> subtitleLines = wrapSubtitleLines(
        browserSubtitle, kBrowserSubtitleMaxRightX - kBrowserSubtitleX,
        fontPathPtr, subtitleFontSize
    );
    const int subtitleLineStep = subtitleFontSize + 4;
    for (size_t idx = 0; idx < subtitleLines.size(); ++idx) {
        drawUITextStyled(renderer, subtitleLines[idx].c_str(), fontPathPtr, kBrowserSubtitleX,
                         kBrowserSubtitleStartY + static_cast<int>(idx) * subtitleLineStep,
                         subtitleFontSize, {150, 160, 180, 255}, false, UITextAlign::Left, -1);
    }

    const SDL_Color explanationColor = {235, 240, 248, 255};

    const std::vector<std::string> helpLines = {
        browserHelp ? browserHelp : ""
    };
    drawBrowserExplanationPanel(renderer, helpLines,
                                kBrowserSubtitleCenterX, 665,
                                helpFontSize, helpFontSize + 4,
                                fontPathPtr, explanationColor);

    drawBrowserTableHeader(renderer, detailHeader, gridPage,
                           sizePreset, shiftY, theme, previewMessage, fontPathPtr);
}

static void drawDeleteServerModal(SDL_Renderer* renderer,
                                  const std::string& serverName,
                                  int sizePreset,
                                  const XPlayerThemePalette& theme) {
    if (!renderer)
        return;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 6, 10, 18, 175);
    const SDL_Rect backdrop = { 0, 0, 1280, 720 };
    SDL_RenderFillRect(renderer, &backdrop);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);

    drawXPlayerGradientRect(renderer, kDeleteModalRect,
                            {26, 34, 52, 255}, {44, 24, 34, 255});
    drawXPlayerActiveFrame(renderer, kDeleteModalRect);

    const SDL_Rect topBar = {
        kDeleteModalRect.x + 14, kDeleteModalRect.y + 12,
        kDeleteModalRect.w - 28, 7
    };
    drawXPlayerGradientRect(renderer, topBar, theme.accentBlue, theme.accentRed);

    const int titleSize = deleteModalTitleFontSize(sizePreset);
    const int actionSize = deleteModalActionFontSize(sizePreset);

    const std::string line1 = "DELETE '" + shortenFileName(serverName, 24) + "'?";
    const std::string line2 = "A: CONFIRM - B: CANCEL";

    const int centerX = kDeleteModalRect.x + kDeleteModalRect.w / 2;
    drawUITextCenteredAt(renderer, line1.c_str(), centerX,
                         kDeleteModalRect.y + 66, titleSize,
                         {248, 250, 255, 255}, true);
    drawUITextCenteredAt(renderer, line2.c_str(), centerX,
                         kDeleteModalRect.y + 126, actionSize,
                         theme.accentBlue, true);
}

static void drawSambaStatusBanner(SDL_Renderer* renderer,
                                  const std::string& message,
                                  int centerX,
                                  int textY,
                                  int maxW,
                                  int fontSize,
                                  const XPlayerThemePalette& theme,
                                  const char* fontPathPtr) {
    if (!renderer || message.empty())
        return;

    constexpr int kPadX = 18;
    constexpr int kFrameInset = 6;
    constexpr int kPadY = 8;

    const int availableTextW =
        std::max(40, maxW - (kPadX + kFrameInset) * 2);
    const std::string shown =
        fitBrowserTextToWidth(message, availableTextW, fontPathPtr, fontSize);
    const int textW = measureBrowserTextWidth(shown, fontPathPtr, fontSize);
    const int bannerW = std::min(
        maxW, std::max(200, textW + (kPadX + kFrameInset) * 2));
    const int bannerH = fontSize + kPadY * 2;
    const SDL_Rect bannerRect = {
        centerX - bannerW / 2, textY - kPadY, bannerW, bannerH
    };

    drawXPlayerGradientRect(renderer, bannerRect,
                            theme.darkRed, theme.backgroundRed);
    drawXPlayerActiveFrame(renderer, bannerRect);

    const SDL_Rect textClip = {
        bannerRect.x + kFrameInset,
        bannerRect.y + kFrameInset - 1,
        bannerRect.w - kFrameInset * 2,
        bannerRect.h - (kFrameInset * 2 - 2)
    };
    SDL_RenderSetClipRect(renderer, &textClip);
    drawUITextCenteredAt(renderer, shown.c_str(), centerX, textY,
                         fontSize, {255, 210, 195, 255}, true);
    SDL_RenderSetClipRect(renderer, nullptr);
}

} // namespace

BrowserView::BrowserView(SDL_Renderer* renderer, PadState& pad, std::string& outPath)
    : renderer_(renderer), pad_(pad), outPath_(outPath) {
}

DirectoryProvider& BrowserView::provider() {
    if (selectedSource_ == SOURCE_SAMBA)
        return sambaProvider_;
    if (selectedSource_ == SOURCE_USB)
        return usbProvider_;
    return localProvider_;
}

const DirectoryProvider& BrowserView::provider() const {
    if (selectedSource_ == SOURCE_SAMBA)
        return sambaProvider_;
    if (selectedSource_ == SOURCE_USB)
        return usbProvider_;
    return localProvider_;
}

bool BrowserView::isGrid() const {
    return provider().isGrid();
}

bool BrowserView::hasDeleteModal() const {
    return selectedSource_ == SOURCE_SAMBA && provider().hasPendingDelete();
}

std::string BrowserView::viewKey() const {
    return std::to_string(selectedSource_) + "|" + provider().stateKey();
}

void BrowserView::resetSelection() {
    selectedIndex_ = isGrid() ? 0 : defaultSelectedIndexForList(items_);
    scrollOffset_ = 0;
}

void BrowserView::refreshItems(bool force) {
    DirectoryProvider& p = provider();
    const bool previewPage = p.level() == DirectoryProvider::Level::Servers ||
                             p.level() == DirectoryProvider::Level::Devices;
    const std::string key = viewKey();
    const Uint32 now = SDL_GetTicks();

    const bool hadError =
        (!previewMessage_.empty() && previewMessage_.rfind("No ", 0) != 0) ||
        !actionError_.empty();
    const bool holdActive = hadError && (now - statusMessageTime_ < 1500);

    bool needRefresh = force || key != viewKeyValue_;
    if (previewPage) {
        if (previewCacheSource_ != selectedSource_ || now - previewCacheTime_ >= 1000)
            needRefresh = true;
        if (!needRefresh) {
            items_ = previewCacheItems_;
            if (!holdActive)
                previewMessage_ = previewCacheMessage_;
            return;
        }
    }
    if (!needRefresh)
        return;

    const bool keyChanged = key != viewKeyValue_;
    std::string error;
    p.refresh(items_, error);

    const std::string newAction =
        p.supportsServerActions() ? p.actionError() : std::string();
    const bool hasNewError =
        (!error.empty() && error.rfind("No ", 0) != 0) || !newAction.empty();
    const bool holdError = holdActive && !hasNewError && !keyChanged;

    if (!holdError) {
        previewMessage_ = error;
        actionError_ = newAction;
        if (hasNewError)
            statusMessageTime_ = now;
    }
    viewKeyValue_ = key;

    if (previewPage) {
        previewCacheItems_ = items_;
        previewCacheMessage_ = previewMessage_;
        previewCacheSource_ = selectedSource_;
        previewCacheTime_ = now;
    }

    if (keyChanged || items_.empty())
        resetSelection();
    else if (selectedIndex_ >= static_cast<int>(items_.size()))
        selectedIndex_ = static_cast<int>(items_.size()) - 1;
}

bool BrowserView::checkCurrentDrive() {
    std::string error;
    if (provider().checkConnection(items_, error))
        return true;

    previewMessage_ = error;
    if (!error.empty() && error.rfind("No ", 0) != 0)
        statusMessageTime_ = SDL_GetTicks();
    viewKeyValue_ = viewKey();
    resetSelection();
    return false;
}

void BrowserView::focusItemByPath(const std::string& path) {
    for (size_t i = 0; i < items_.size(); ++i) {
        if (items_[i].fullPath != path)
            continue;
        selectedIndex_ = static_cast<int>(i);
        const int visible = 7;
        if (selectedIndex_ < scrollOffset_)
            scrollOffset_ = selectedIndex_;
        else if (selectedIndex_ >= scrollOffset_ + visible)
            scrollOffset_ = selectedIndex_ - visible + 1;
        return;
    }
}

void BrowserView::changeSource(int nextSource) {
    gSourceExitFocused = false;
    if (nextSource == selectedSource_)
        return;

    if (selectedSource_ == SOURCE_SD)
        localProvider_.onLeave();
    else if (selectedSource_ == SOURCE_SAMBA)
        sambaProvider_.onLeave();
    else
        usbProvider_.onLeave();

    selectedSource_ = nextSource;
    provider().onEnter();
    actionError_.clear();
    previewCacheSource_ = -1;
    viewKeyValue_.clear();
    refreshItems(true);
}

bool BrowserView::activateSelection() {
    if (sourcePanelFocused_ && gSourceExitFocused) {
        gSourceExitFocused = false;
        requestExit(false);
        return false;
    }
    if (sourcePanelFocused_) {
        gSourceExitFocused = false;
        sourcePanelFocused_ = false;
        if (isGrid())
            resetSelection();
        return false;
    }
    if (selectedIndex_ < 0 || selectedIndex_ >= static_cast<int>(items_.size()))
        return false;

    DirectoryProvider& p = provider();
    const FileBrowserItem item = items_[static_cast<size_t>(selectedIndex_)];
    std::string error;
    std::vector<FileBrowserItem> nextItems;
    const DirectoryProvider::EnterResult result = p.enter(item, nextItems, error);

    if (result == DirectoryProvider::EnterResult::Navigated) {
        items_ = nextItems;
        previewMessage_ = error;
        actionError_ = p.supportsServerActions() ? p.actionError() : std::string();
        viewKeyValue_ = viewKey();
        resetSelection();
        return false;
    }

    if (result == DirectoryProvider::EnterResult::Handled) {
        actionError_ = p.supportsServerActions() ? p.actionError() : std::string();
        previewMessage_ = actionError_;
        if (!actionError_.empty() && actionError_.rfind("No ", 0) != 0)
            statusMessageTime_ = SDL_GetTicks();
        refreshItems(true);
        return false;
    }

    if (result == DirectoryProvider::EnterResult::Failed) {
        previewMessage_ = error;
        if (selectedSource_ == SOURCE_SD) {
            playbackError_ = error;
            playbackErrorSince_ = SDL_GetTicks();
        }
        if (selectedSource_ == SOURCE_SAMBA &&
            p.level() == DirectoryProvider::Level::Servers) {
            actionError_ = error;
        }
        if (!error.empty() && error.rfind("No ", 0) != 0)
            statusMessageTime_ = SDL_GetTicks();
        return false;
    }

    std::string commitError;
    std::string outPath;
    if (!p.commitSelection(item, outPath, commitError)) {
        previewMessage_ = commitError;
        actionError_ = commitError;
        return false;
    }

    outPath_ = outPath;
    BrowserSession& session = browserSession();
    session.playbackQueue.clear();
    session.playbackQueueIndex = 0;
    size_t selectedQueueIndex = 0;
    bool selectedPathInQueue = false;
    for (const FileBrowserItem& candidate : items_) {
        if (candidate.isDirectory || candidate.isParentLink ||
            !browser_common::isVideoFile(candidate.name)) {
            continue;
        }

        std::string candidatePath;
        if (!p.playbackPath(candidate, candidatePath))
            continue;

        if (candidatePath == outPath) {
            selectedQueueIndex = session.playbackQueue.size();
            selectedPathInQueue = true;
        }
        session.playbackQueue.push_back(std::move(candidatePath));
    }
    if (selectedPathInQueue) {
        session.playbackQueueIndex = selectedQueueIndex;
    } else {
        session.playbackQueue.clear();
    }

    selectionMade_ = true;
    cleanupBrowserMeasureFonts();
    return true;
}

void BrowserView::goBack() {
    if (sourcePanelFocused_) {
        gSourceExitFocused = false;
        requestExit(false);
        return;
    }

    DirectoryProvider& p = provider();
    std::string error;
    std::vector<FileBrowserItem> nextItems;
    const DirectoryProvider::BackResult result = p.goBack(nextItems, error);

    if (result == DirectoryProvider::BackResult::FocusSources) {
        sourcePanelFocused_ = true;
        gSourceExitFocused = false;
        lastNetworkTapTime_ = 0;
        lastUsbTapTime_ = 0;
        return;
    }

    if (result == DirectoryProvider::BackResult::Failed) {
        previewMessage_ = error;
        if (!error.empty() && error.rfind("No ", 0) != 0)
            statusMessageTime_ = SDL_GetTicks();
        return;
    }

    items_ = nextItems;
    previewMessage_ = error;
    viewKeyValue_ = viewKey();
    resetSelection();
}

void BrowserView::requestExit(bool result) {
    exitResult_ = result;
    shouldExit_ = true;
}

bool BrowserView::exit(bool result) {
    gSourceExitFocused = false;
    sambaProvider_.onLeave();
    usbProvider_.onLeave();

    BrowserSession& session = browserSession();
    session.hasLastSource = false;
    session.lastSource = SOURCE_SD;
    clearLocalSavedPath();
    cleanupBrowserMeasureFonts();
    return result;
}

void BrowserView::handlePad() {
    padUpdate(&pad_);
    const u64 buttons = padGetButtons(&pad_);
    const u64 buttonsDown = buttons & ~previousButtons_;
    previousButtons_ = buttons;

    if (hasDeleteModal()) {
        if (buttonsDown & HidNpadButton_A) {
            sambaProvider_.confirmDelete();
            refreshItems(true);
        } else if (buttonsDown & HidNpadButton_B) {
            sambaProvider_.cancelDelete();
        }
        return;
    }

    const bool grid = isGrid();
    const int maxVisible = grid ? kSambaServerDrawSlots : 7;

    if ((buttonsDown & HidNpadButton_Y) && !sourcePanelFocused_ &&
        selectedSource_ == SOURCE_SAMBA &&
        sambaProvider_.supportsServerActions() &&
        sambaProvider_.isServerItem(selectedIndex_)) {
        sambaProvider_.editItem(selectedIndex_);
        actionError_ = sambaProvider_.actionError();
        previewMessage_ = actionError_;
        refreshItems(true);
    }

    if ((buttonsDown & HidNpadButton_X) && !sourcePanelFocused_ &&
        selectedSource_ == SOURCE_SAMBA &&
        sambaProvider_.supportsServerActions() &&
        sambaProvider_.isServerItem(selectedIndex_)) {
        sambaProvider_.requestDelete(selectedIndex_);
        return;
    }

    if (buttonsDown & HidNpadButton_Plus) {
        requestExit(false);
        return;
    }

    if (buttonsDown & HidNpadButton_A) {
        if (activateSelection())
            return;
    }

    bool focusLeft = (buttonsDown & (HidNpadButton_Left | HidNpadButton_StickLLeft | HidNpadButton_StickRLeft)) != 0;
    bool focusRight = (buttonsDown & (HidNpadButton_Right | HidNpadButton_StickLRight | HidNpadButton_StickRRight)) != 0;

    const HidAnalogStickState focusStick = padGetStickPos(&pad_, 0);
    const HidAnalogStickState rightStick = padGetStickPos(&pad_, 1);
    if (!focusStickEngaged_) {
        if (focusStick.x < -16000 || rightStick.x < -16000) {
            focusLeft = true;
            focusStickEngaged_ = true;
        } else if (focusStick.x > 16000 || rightStick.x > 16000) {
            focusRight = true;
            focusStickEngaged_ = true;
        }
    }
    if (focusStick.x > -8000 && focusStick.x < 8000 &&
        rightStick.x > -8000 && rightStick.x < 8000)
        focusStickEngaged_ = false;

    if (focusLeft && sourcePanelFocused_ && gSourceExitFocused) {
        gSourceExitFocused = false;
        requestExit(false);
        return;
    }

    if (focusLeft && sourcePanelFocused_) {
        gSourceExitFocused = false;
        requestExit(false);
        return;
    }

    if (grid && !sourcePanelFocused_ && !items_.empty()) {
        if (focusLeft && selectedIndex_ % 3 > 0) {
            --selectedIndex_;
            focusLeft = false;
        }
        if (focusRight) {
            if (selectedIndex_ % 3 < 2 && selectedIndex_ + 1 < static_cast<int>(items_.size()))
                ++selectedIndex_;
            focusRight = false;
        }
    }

    if (focusLeft) {
        gSourceExitFocused = false;
        sourcePanelFocused_ = true;
    }
    if (focusRight) {
        gSourceExitFocused = false;
        const bool wasFocusedOnSources = sourcePanelFocused_;
        sourcePanelFocused_ = false;
        if (wasFocusedOnSources && grid)
            resetSelection();
    }

    if (buttonsDown & HidNpadButton_B) {
        goBack();
        return;
    }

    if ((buttonsDown & HidNpadButton_Down) || (buttonsDown & HidNpadButton_StickLDown)) {
        if (sourcePanelFocused_) {
            if (gSourceExitFocused) {
                gSourceExitFocused = false;
                changeSource(0);
            } else if (selectedSource_ < 2) {
                changeSource(selectedSource_ + 1);
            } else {
                gSourceExitFocused = true;
            }
        } else if (!items_.empty()) {
            if (grid) {
                const int nextRow = selectedIndex_ + 3;
                selectedIndex_ = nextRow < static_cast<int>(items_.size())
                    ? nextRow : selectedIndex_ % 3;
            } else {
                selectedIndex_ = (selectedIndex_ + 1) % static_cast<int>(items_.size());
            }
            if (grid)
                scrollOffset_ = sambaGridScrollForSelection(selectedIndex_, scrollOffset_, items_.size());
            else if (selectedIndex_ < scrollOffset_)
                scrollOffset_ = selectedIndex_;
            else if (selectedIndex_ >= scrollOffset_ + maxVisible)
                scrollOffset_ = selectedIndex_ - maxVisible + 1;
        }
    }

    if ((buttonsDown & HidNpadButton_Up) || (buttonsDown & HidNpadButton_StickLUp)) {
        if (sourcePanelFocused_) {
            if (gSourceExitFocused) {
                gSourceExitFocused = false;
                changeSource(2);
            } else {
                changeSource((selectedSource_ + 2) % 3);
            }
        } else if (!items_.empty()) {
            if (grid) {
                if (selectedIndex_ >= 3)
                    selectedIndex_ -= 3;
                else {
                    const int lastRow = ((static_cast<int>(items_.size()) - 1) / 3) * 3;
                    selectedIndex_ = std::min(lastRow + selectedIndex_,
                                              static_cast<int>(items_.size()) - 1);
                }
            } else {
                selectedIndex_ = (selectedIndex_ - 1 + static_cast<int>(items_.size())) %
                                 static_cast<int>(items_.size());
            }
            if (grid)
                scrollOffset_ = sambaGridScrollForSelection(selectedIndex_, scrollOffset_, items_.size());
            else if (selectedIndex_ < scrollOffset_)
                scrollOffset_ = selectedIndex_;
            else if (selectedIndex_ >= scrollOffset_ + maxVisible)
                scrollOffset_ = selectedIndex_ - maxVisible + 1;
        }
    }

    if (buttonsDown & HidNpadButton_R) {
        if (!items_.empty()) {
            selectedIndex_ = std::min(static_cast<int>(items_.size()) - 1,
                                      selectedIndex_ + maxVisible);
            if (grid)
                scrollOffset_ = sambaGridScrollForSelection(selectedIndex_, scrollOffset_, items_.size());
            else if (selectedIndex_ >= scrollOffset_ + maxVisible)
                scrollOffset_ = selectedIndex_ - maxVisible + 1;
        }
    }

    if (buttonsDown & HidNpadButton_L) {
        selectedIndex_ = std::max(0, selectedIndex_ - maxVisible);
        if (grid)
            scrollOffset_ = sambaGridScrollForSelection(selectedIndex_, scrollOffset_, items_.size());
        else if (selectedIndex_ < scrollOffset_)
            scrollOffset_ = selectedIndex_;
    }
}

void BrowserView::handleTouch(SDL_Event& event) {
    if (event.type == SDL_QUIT) {
        SDL_PushEvent(&event);
        requestExit(false);
        return;
    }

    const int interfaceFontPreset = getActiveInterfaceFontSizePreset();
    const SDL_Rect sidebarExitRect = getBrowserSidebarExitRect(sourcePanelRect, interfaceFontPreset);
    const std::string& activeFontPath = getActiveUIFont();
    const char* fontPathPtr = activeFontPath.empty() ? nullptr : activeFontPath.c_str();
    const int shiftY = computeSubtitleShiftY(provider().subtitle(), interfaceFontPreset, fontPathPtr);
    const bool grid = isGrid();
    const BrowserListLayout listLayout = makeBrowserListLayout(grid, shiftY, interfaceFontPreset);
    const int maxVisible = listLayout.visibleItems;
    const int itemHeight = listLayout.itemHeight;
    const int listStartY = listLayout.listStartY;
    const int btnX = listLayout.btnX;
    const int btnWidth = listLayout.btnWidth;
    const SDL_Rect gridClipRect = listLayout.gridClipRect;

    if (hasDeleteModal()) {
        if (event.type == SDL_FINGERUP || event.type == SDL_MOUSEBUTTONUP) {
            SDL_GetRendererOutputSize(renderer_, &renderW_, &renderH_);
            const float upX = event.type == SDL_FINGERUP
                ? event.tfinger.x * 1280.0f
                : static_cast<float>(event.button.x) * (1280.0f / static_cast<float>(renderW_));
            const float upY = event.type == SDL_FINGERUP
                ? event.tfinger.y * 720.0f
                : static_cast<float>(event.button.y) * (720.0f / static_cast<float>(renderH_));
            if (upX >= kDeleteModalRect.x &&
                upX <= kDeleteModalRect.x + kDeleteModalRect.w &&
                upY >= kDeleteModalRect.y &&
                upY <= kDeleteModalRect.y + kDeleteModalRect.h) {
                if (upY < kDeleteModalRect.y + kDeleteModalRect.h / 2)
                    sambaProvider_.confirmDelete();
                else
                    sambaProvider_.cancelDelete();
            }
        }
        return;
    }

    if (event.type == SDL_FINGERDOWN || event.type == SDL_MOUSEBUTTONDOWN) {
        SDL_GetRendererOutputSize(renderer_, &renderW_, &renderH_);
        if (event.type == SDL_FINGERDOWN) {
            touchStartX_ = event.tfinger.x * 1280.0f;
            touchStartY_ = event.tfinger.y * 720.0f;
        } else {
            touchStartX_ = static_cast<float>(event.button.x) * (1280.0f / static_cast<float>(renderW_));
            touchStartY_ = static_cast<float>(event.button.y) * (720.0f / static_cast<float>(renderH_));
        }
        touchDownTime_ = SDL_GetTicks();
        scrollOffsetAtTouch_ = scrollOffset_;
        isTrackingTouch_ = true;
        touchMoved_ = false;
        return;
    }

    if (event.type == SDL_FINGERMOTION || event.type == SDL_MOUSEMOTION) {
        if (!isTrackingTouch_)
            return;
        const float currentY = event.type == SDL_FINGERMOTION
            ? event.tfinger.y * 720.0f
            : static_cast<float>(event.motion.y) * (720.0f / static_cast<float>(renderH_));

        if (std::abs(currentY - touchStartY_) > 10.0f)
            touchMoved_ = true;

        if (touchMoved_) {
            const float deltaY = currentY - touchStartY_;
            const int deltaItems = grid
                ? static_cast<int>(-deltaY / static_cast<float>(itemHeight)) * 3
                : static_cast<int>(-deltaY / static_cast<float>(itemHeight));

            int newOffset = scrollOffsetAtTouch_ + deltaItems;
            const int maxScroll = grid
                ? maxSambaGridScrollOffset(items_.size())
                : std::max(0, static_cast<int>(items_.size()) - maxVisible);
            newOffset = std::max(0, std::min(maxScroll, newOffset));
            scrollOffset_ = newOffset;
            if (!items_.empty())
                selectedIndex_ = std::min(newOffset, static_cast<int>(items_.size()) - 1);
        }
        return;
    }

    if (event.type != SDL_FINGERUP && event.type != SDL_MOUSEBUTTONUP)
        return;
    if (!isTrackingTouch_)
        return;

    const Uint32 elapsed = SDL_GetTicks() - touchDownTime_;
    if (!touchMoved_ && elapsed < 350) {
        if (pointInBrowserRect(touchStartX_, touchStartY_, sidebarExitRect)) {
            isTrackingTouch_ = false;
            gSourceExitFocused = false;
            requestExit(false);
            return;
        }

        if (touchStartX_ >= localSourceRect.x &&
            touchStartX_ < localSourceRect.x + localSourceRect.w &&
            touchStartY_ >= localSourceRect.y &&
            touchStartY_ < localSourceRect.y + localSourceRect.h) {
            lastNetworkTapTime_ = 0;
            lastUsbTapTime_ = 0;
            gSourceExitFocused = false;
            changeSource(SOURCE_SD);
            sourcePanelFocused_ = true;
            const Uint32 now = SDL_GetTicks();
            if (lastLocalTapTime_ != 0 && now - lastLocalTapTime_ <= 400) {
                sourcePanelFocused_ = false;
                lastLocalTapTime_ = 0;
            } else {
                lastLocalTapTime_ = now;
            }
            previewCacheSource_ = -1;
            viewKeyValue_.clear();
        } else if (touchStartX_ >= networkSourceRect.x &&
                   touchStartX_ < networkSourceRect.x + networkSourceRect.w &&
                   touchStartY_ >= networkSourceRect.y &&
                   touchStartY_ < networkSourceRect.y + networkSourceRect.h) {
            lastUsbTapTime_ = 0;
            gSourceExitFocused = false;
            changeSource(SOURCE_SAMBA);
            sourcePanelFocused_ = true;
            lastLocalTapTime_ = 0;
            const Uint32 now = SDL_GetTicks();
            if (lastNetworkTapTime_ != 0 && now - lastNetworkTapTime_ <= 400) {
                lastNetworkTapTime_ = 0;
                sourcePanelFocused_ = false;
            } else {
                lastNetworkTapTime_ = now;
            }
            previewCacheSource_ = -1;
            viewKeyValue_.clear();
        } else if (touchStartX_ >= usbSourceRect.x &&
                   touchStartX_ < usbSourceRect.x + usbSourceRect.w &&
                   touchStartY_ >= usbSourceRect.y &&
                   touchStartY_ < usbSourceRect.y + usbSourceRect.h) {
            lastNetworkTapTime_ = 0;
            gSourceExitFocused = false;
            changeSource(SOURCE_USB);
            sourcePanelFocused_ = true;
            lastLocalTapTime_ = 0;
            const Uint32 now = SDL_GetTicks();
            if (lastUsbTapTime_ != 0 && now - lastUsbTapTime_ <= 400) {
                lastUsbTapTime_ = 0;
                sourcePanelFocused_ = false;
            } else {
                lastUsbTapTime_ = now;
            }
            previewCacheSource_ = -1;
            viewKeyValue_.clear();
        }

        for (int i = 0; i < maxVisible; ++i) {
            const int fileIdx = scrollOffset_ + i;
            if (fileIdx >= static_cast<int>(items_.size()))
                break;

            const int cardColumn = i % 3;
            const int cardRow = i / 3;
            const SDL_Rect itemCard = grid
                ? SDL_Rect{ btnX + cardColumn * sambaCardColStep(interfaceFontPreset),
                            listStartY + cardRow * itemHeight,
                            sambaCardW(interfaceFontPreset), sambaCardH(interfaceFontPreset) }
                : SDL_Rect{ btnX, listStartY + i * itemHeight,
                            btnWidth, itemHeight - 6 };

            SDL_Rect hitRect = itemCard;
            if (grid) {
                SDL_Rect clipped = {};
                if (!SDL_IntersectRect(&itemCard, &gridClipRect, &clipped))
                    continue;
                hitRect = clipped;
            }

            if (touchStartX_ < hitRect.x || touchStartX_ > hitRect.x + hitRect.w ||
                touchStartY_ < hitRect.y || touchStartY_ > hitRect.y + hitRect.h) {
                continue;
            }

            const bool hasServerCard = grid && sambaProvider_.isServerItem(fileIdx);
            const bool deleteButtonTouched = hasServerCard &&
                touchStartX_ >= itemCard.x + 12 &&
                touchStartX_ <= itemCard.x + 76 &&
                touchStartY_ >= itemCard.y + itemCard.h - 31 &&
                touchStartY_ <= itemCard.y + itemCard.h - 8;
            const bool editButtonTouched = hasServerCard &&
                touchStartX_ >= itemCard.x + itemCard.w - 82 &&
                touchStartY_ >= itemCard.y + itemCard.h - 31 &&
                touchStartY_ <= itemCard.y + itemCard.h - 8;

            if (deleteButtonTouched) {
                selectedIndex_ = fileIdx;
                gSourceExitFocused = false;
                sourcePanelFocused_ = false;
                sambaProvider_.requestDelete(fileIdx);
                break;
            }
            if (editButtonTouched) {
                selectedIndex_ = fileIdx;
                gSourceExitFocused = false;
                sourcePanelFocused_ = false;
                sambaProvider_.editItem(fileIdx);
                actionError_ = sambaProvider_.actionError();
                previewMessage_ = actionError_;
                refreshItems(true);
                break;
            }

            gSourceExitFocused = false;
            sourcePanelFocused_ = false;
            if (fileIdx == selectedIndex_) {
                if (activateSelection())
                    return;
            } else {
                selectedIndex_ = fileIdx;
                if (grid)
                    scrollOffset_ = sambaGridScrollForSelection(selectedIndex_, scrollOffset_, items_.size());
            }
            break;
        }
    } else {
        lastNetworkTapTime_ = 0;
        lastLocalTapTime_ = 0;
    }

    isTrackingTouch_ = false;
}

void BrowserView::draw() {
    const XPlayerThemePalette& theme = xPlayerPalette(xPlayerCurrentTheme());
    const int interfaceFontPreset = getActiveInterfaceFontSizePreset();
    const int serverNameSize = sambaServerNameFontSize(interfaceFontPreset);
    const size_t serverNameChars = sambaServerNameMaxChars(interfaceFontPreset);
    const int cardBodyFontSize = sambaCardBodyFontSize(interfaceFontPreset);
    const int statusFontSize = browserStatusFontSize(interfaceFontPreset);
    const int addPlusSize = sambaAddPlusFontSize(interfaceFontPreset);

    const DirectoryProvider& p = provider();
    const bool grid = isGrid();
    const bool showingUsbDevices =
        selectedSource_ == SOURCE_USB && p.level() == DirectoryProvider::Level::Devices;
    const char* detailHeader = showingUsbDevices ? "FS" : "TIME";

    const std::string& activeFontPath = getActiveUIFont();
    const char* fontPathPtr = activeFontPath.empty() ? nullptr : activeFontPath.c_str();
    std::string currentSubtitle = p.subtitle();
    const bool isSambaServers =
        selectedSource_ == SOURCE_SAMBA && p.level() == DirectoryProvider::Level::Servers;
    if (!isSambaServers && !showingUsbDevices) {
        const char slashChar = (selectedSource_ == SOURCE_SAMBA) ? '\\' : '/';
        currentSubtitle = ensureTrailingSlash(std::move(currentSubtitle), slashChar);
    }
    const int shiftY = computeSubtitleShiftY(currentSubtitle, interfaceFontPreset, fontPathPtr);


    const char* headerPreviewMessage = selectedSource_ == SOURCE_SAMBA
        ? nullptr
        : previewMessage_.c_str();

    drawGeneralBrowserFrame(renderer_, sourcePanelRect, localSourceRect,
                            networkSourceRect, usbSourceRect,
                            sourcePanelFocused_, gSourceExitFocused,
                            selectedSource_, grid, interfaceFontPreset,
                            shiftY, p.title(), currentSubtitle, p.help(),
                            headerPreviewMessage, detailHeader);

    const BrowserListLayout listLayout = makeBrowserListLayout(grid, shiftY, interfaceFontPreset);
    const int visibleItems = listLayout.visibleItems;
    const int drawItemHeight = listLayout.itemHeight;
    const int drawListStartY = listLayout.listStartY;
    const int btnX = listLayout.btnX;
    const int btnWidth = listLayout.btnWidth;
    const SDL_Rect gridClipRect = listLayout.gridClipRect;

    if (grid)
        SDL_RenderSetClipRect(renderer_, &gridClipRect);

    for (int i = 0; i < visibleItems; ++i) {
        const int fileIdx = scrollOffset_ + i;
        if (fileIdx >= static_cast<int>(items_.size()))
            break;

        const int currentY = drawListStartY + i * drawItemHeight;
        SDL_Rect itemRect = { btnX, currentY, btnWidth, drawItemHeight - 6 };

        if (grid) {
            const bool selected = fileIdx == selectedIndex_;
            const bool addServer = sambaProvider_.isAddItem(items_[static_cast<size_t>(fileIdx)]);
            const int cardColumn = i % 3;
            const int cardRow = i / 3;
            const SDL_Rect card = { btnX + cardColumn * sambaCardColStep(interfaceFontPreset),
                                    drawListStartY + cardRow * drawItemHeight,
                                    sambaCardW(interfaceFontPreset), sambaCardH(interfaceFontPreset) };
            if (selected)
                drawXPlayerGradientRect(renderer_, card, theme.darkBlue, theme.darkRed);
            else {
                SDL_SetRenderDrawColor(renderer_, 16, 23, 38, 255);
                SDL_RenderFillRect(renderer_, &card);
            }
            if (selected && !sourcePanelFocused_)
                drawXPlayerActiveFrame(renderer_, card);
            else
                drawXPlayerBrowserFrame(renderer_, card);

            const SDL_Rect previewBand = { card.x + 12, card.y + 10, card.w - 24, 8 };
            drawXPlayerGradientRect(renderer_, previewBand,
                                    theme.accentBlue, theme.accentRed);

            if (addServer) {
                drawUIText(renderer_, "+", card.x + 16, card.y + 33, addPlusSize,
                           theme.accentBlue, true);
                drawUIText(renderer_, "Add Server", card.x + 58, card.y + 40,
                           serverNameSize,
                           selected ? SDL_Color{245, 248, 255, 255}
                                    : SDL_Color{235, 240, 248, 255}, true);
                drawUIText(renderer_, "New SMB connection", card.x + 14,
                           card.y + 87, cardBodyFontSize,
                           {175, 185, 200, 255}, false);
            } else {
                const FileBrowserItem& server = items_[static_cast<size_t>(fileIdx)];
                const std::string serverTitle = shortenFileName(server.name, serverNameChars);
                drawUIText(renderer_, serverTitle.c_str(), card.x + 14, card.y + 29,
                           serverNameSize,
                           selected ? SDL_Color{245, 248, 255, 255}
                                    : SDL_Color{235, 240, 248, 255}, true);
                const std::string address = shortenFileName(server.fullPath, 22);
                drawUIText(renderer_, address.c_str(), card.x + 14, card.y + 68,
                           cardBodyFontSize, {155, 170, 190, 255}, false);
            }
            continue;
        }

        drawBrowserTableRow(renderer_, itemRect, currentY, interfaceFontPreset,
                            items_[static_cast<size_t>(fileIdx)], fileIdx == selectedIndex_,
                            sourcePanelFocused_, focusStartTick_, p.truncateDuration(),
                            theme, fontPathPtr);
    }

    if (grid)
        SDL_RenderSetClipRect(renderer_, nullptr);

    const bool sambaHasMessage = selectedSource_ == SOURCE_SAMBA &&
        (!actionError_.empty() || !previewMessage_.empty());

    if (!sambaHasMessage && items_.empty() && !previewMessage_.empty() &&
        !showingUsbDevices) {
        SDL_Rect statusRect = { btnX, drawListStartY, btnWidth, drawItemHeight - 6 };
        drawXPlayerGradientRect(renderer_, statusRect, theme.darkBlue, theme.darkRed);
        if (!sourcePanelFocused_)
            drawXPlayerActiveFrame(renderer_, statusRect);
        const bool informational = previewMessage_.rfind("No ", 0) == 0;
        const SDL_Color statusColor = informational
            ? SDL_Color{195, 225, 255, 255}
            : SDL_Color{255, 125, 100, 255};
        drawUIText(renderer_, previewMessage_.c_str(), kBrowserTableCols.nameX,
                   drawListStartY + 15, statusFontSize, statusColor, true);
    } else if (items_.empty() && !showingUsbDevices) {
        drawUIText(renderer_, "(Empty folder)", kBrowserTableCols.nameX,
                   drawListStartY + 15, statusFontSize, {180, 190, 205, 255}, false);
    }

    if (!playbackError_.empty() && SDL_GetTicks() - playbackErrorSince_ < 3500) {
        drawSambaStatusBanner(renderer_, playbackError_, btnX + btnWidth / 2,
                              581 + shiftY, btnWidth, statusFontSize, theme, fontPathPtr);
    } else if (sambaHasMessage) {
        const std::string& sambaMessage =
            !actionError_.empty() ? actionError_ : previewMessage_;
        drawSambaStatusBanner(renderer_, sambaMessage,
                              btnX + btnWidth / 2, 581 + shiftY, btnWidth,
                              statusFontSize, theme, fontPathPtr);
    } else if (showingUsbDevices && !previewMessage_.empty()) {
        drawUITextCenteredAt(renderer_, previewMessage_.c_str(),
                             btnX + btnWidth / 2, 581 + shiftY, statusFontSize,
                             {255, 125, 100, 255}, true);
    }

    if (hasDeleteModal()) {
        drawDeleteServerModal(renderer_, sambaProvider_.pendingDeleteName(),
                              interfaceFontPreset, theme);
    }

    SDL_RenderPresent(renderer_);
    SDL_Delay(16);
}

bool BrowserView::run() {
    BrowserSession& session = browserSession();
    const bool returningFromPlayer = session.hasLastSource;
    const int initialSource = returningFromPlayer ? session.lastSource : SOURCE_SD;
    session.hasLastSource = false;
    selectedSource_ = initialSource;
    provider().onEnter();

    // Al volver del reproductor el foco debe estar en la lista de archivos,
    // no en la columna de fuentes.
    sourcePanelFocused_ = !returningFromPlayer;

    if (returningFromPlayer) {
        std::string restoreError;
        std::vector<FileBrowserItem> restoredItems;
        bool restored = false;

        if (initialSource == SOURCE_SD)
            restored = localProvider_.restore(restoredItems, restoreError);
        else if (initialSource == SOURCE_SAMBA)
            restored = sambaProvider_.restore(restoredItems, restoreError);
        else
            restored = usbProvider_.restore(restoredItems, restoreError);

        if (!restored && !restoreError.empty() && session.playbackError.empty())
            session.playbackError = restoreError;
        if (restored) {
            items_ = restoredItems;
            previewMessage_.clear();
            viewKeyValue_ = viewKey();
            resetSelection();
            focusItemByPath(provider().restoredSelection());
            lastFocusedItemKey_.clear();
            focusStartTick_ = SDL_GetTicks();
        }
    }

    padUpdate(&pad_);
    while ((padGetButtons(&pad_) & (HidNpadButton_A | HidNpadButton_B | HidNpadButton_Plus)) &&
           appletMainLoop()) {
        padUpdate(&pad_);
        SDL_Delay(16);
    }

    padUpdate(&pad_);
    previousButtons_ = padGetButtons(&pad_);
    SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
    focusStartTick_ = SDL_GetTicks();

    refreshItems(viewKeyValue_.empty());
    playbackError_.swap(session.playbackError);
    playbackErrorSince_ = SDL_GetTicks();

    while (appletMainLoop()) {
        refreshInterfaceConfigIfFileChanged();
        checkCurrentDrive();
        refreshItems(false);

        if (items_.empty()) {
            selectedIndex_ = 0;
            scrollOffset_ = 0;
        } else {
            if (selectedIndex_ >= static_cast<int>(items_.size()))
                selectedIndex_ = static_cast<int>(items_.size()) - 1;
            if (selectedIndex_ < 0)
                selectedIndex_ = 0;

            const bool grid = isGrid();
            if (grid)
                scrollOffset_ = sambaGridScrollForSelection(selectedIndex_, scrollOffset_, items_.size());
            else if (selectedIndex_ < scrollOffset_)
                scrollOffset_ = selectedIndex_;
            else if (selectedIndex_ >= scrollOffset_ + (grid ? kSambaServerDrawSlots : 7))
                scrollOffset_ = selectedIndex_ - (grid ? kSambaServerDrawSlots : 7) + 1;
        }

        handlePad();
        if (selectionMade_)
            return true;
        if (shouldExit_)
            break;

        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            handleTouch(event);
            if (selectionMade_)
                return true;
            if (shouldExit_)
                break;
        }
        if (shouldExit_)
            break;

        refreshItems(false);

        std::string currentFocusedItemKey;
        if (!sourcePanelFocused_ && !items_.empty() &&
            selectedIndex_ >= 0 && selectedIndex_ < static_cast<int>(items_.size())) {
            currentFocusedItemKey = std::to_string(selectedSource_) + ":" +
                                    std::to_string(selectedIndex_) + ":" +
                                    items_[static_cast<size_t>(selectedIndex_)].fullPath + ":" +
                                    items_[static_cast<size_t>(selectedIndex_)].name;
        }
        if (currentFocusedItemKey != lastFocusedItemKey_) {
            lastFocusedItemKey_ = currentFocusedItemKey;
            focusStartTick_ = SDL_GetTicks();
        }

        draw();

        // Present the directory first. Probe one visible file at a time after navigation settles.
        // The probe is intentionally throttled so navigation and rendering remain responsive.
        if (!isTrackingTouch_ && !hasDeleteModal() && SDL_GetTicks() - focusStartTick_ >= 300) {
            const int end = std::min(scrollOffset_ + 7, static_cast<int>(items_.size()));
            for (int i = scrollOffset_; i < end; ++i) {
                auto& item = items_[static_cast<size_t>(i)];
                if (!item.durationPending)
                    continue;
                const Uint32 probeStart = SDL_GetTicks();
                item.durationPending = false;
                provider().resolveDuration(item);
                const Uint32 probeElapsed = SDL_GetTicks() - probeStart;
                if (probeElapsed > 0)
                    SDL_Delay(std::min<Uint32>(probeElapsed, 20));
                break;
            }
        }
    }

    return exit(exitResult_);
}