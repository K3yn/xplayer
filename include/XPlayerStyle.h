#ifndef XPLAYER_STYLE_H
#define XPLAYER_STYLE_H

#include <SDL2/SDL.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <vector>

enum XPlayerThemeId {
    XPlayerThemeNSClassic = 0,
    XPlayerThemeAuroraNight = 1,
    XPlayerThemeEmeraldSunset = 2,
    XPlayerThemeObsidianGold = 3,
    XPlayerThemeArcticIce = 4,
    XPlayerThemeCyberpunkMagenta = 5,
    XPlayerThemeMonochrome = 6,
    XPlayerThemeRadioactive = 7,
    XPlayerThemePaperInk = 8,
    XPlayerThemeCount = 9
};

struct XPlayerThemePalette {
    SDL_Color accentBlue;
    SDL_Color accentRed;
    SDL_Color darkBlue;
    SDL_Color darkRed;
    SDL_Color frameBlue;
    SDL_Color frameRed;
    SDL_Color backgroundBlue;
    SDL_Color backgroundMid;
    SDL_Color backgroundRed;
};

inline const XPlayerThemePalette& xPlayerPalette(int theme) {
    static const XPlayerThemePalette palettes[] = {
        {{10, 185, 230, 255}, {255, 60, 40, 255},
         {6, 72, 96, 255}, {110, 26, 20, 255},
         {10, 128, 165, 255}, {180, 44, 32, 255},
         {6, 36, 50, 255}, {10, 14, 22, 255}, {50, 16, 14, 255}},
        {{55, 226, 218, 255}, {185, 91, 255, 255},
         {13, 79, 91, 255}, {76, 35, 108, 255},
         {25, 144, 151, 255}, {120, 61, 166, 255},
         {8, 43, 58, 255}, {10, 16, 34, 255}, {40, 16, 58, 255}},
        {{92, 231, 125, 255}, {255, 174, 76, 255},
         {20, 86, 54, 255}, {112, 63, 24, 255},
         {52, 150, 79, 255}, {183, 111, 42, 255},
         {9, 48, 35, 255}, {12, 20, 24, 255}, {48, 30, 13, 255}},
        {{255, 204, 76, 255}, {239, 103, 55, 255},
         {91, 64, 22, 255}, {91, 37, 27, 255},
         {171, 126, 45, 255}, {166, 68, 43, 255},
         {40, 32, 20, 255}, {17, 16, 17, 255}, {48, 23, 18, 255}},
        {{104, 210, 255, 255}, {220, 244, 255, 255},
         {24, 76, 111, 255}, {74, 103, 124, 255},
         {51, 137, 182, 255}, {132, 170, 190, 255},
         {9, 36, 57, 255}, {9, 17, 27, 255}, {31, 43, 54, 255}},
        {{151, 89, 255, 255}, {255, 73, 190, 255},
         {58, 34, 111, 255}, {111, 29, 82, 255},
         {102, 57, 181, 255}, {176, 49, 129, 255},
         {31, 18, 55, 255}, {12, 14, 30, 255}, {48, 15, 41, 255}},
        {{238, 241, 245, 255}, {132, 145, 161, 255},
         {66, 73, 84, 255}, {42, 47, 56, 255},
         {190, 198, 208, 255}, {113, 123, 137, 255},
         {44, 49, 58, 255}, {17, 19, 23, 255}, {35, 37, 42, 255}},
        {{207, 255, 0, 255}, {0, 255, 157, 255},
         {67, 94, 18, 255}, {16, 86, 62, 255},
         {147, 191, 24, 255}, {22, 185, 122, 255},
         {27, 44, 12, 255}, {8, 20, 15, 255}, {9, 44, 36, 255}},
        {{246, 232, 204, 255}, {157, 89, 72, 255},
         {82, 59, 43, 255}, {61, 38, 38, 255},
         {193, 156, 111, 255}, {139, 70, 62, 255},
         {48, 35, 29, 255}, {16, 15, 14, 255}, {50, 25, 26, 255}}
    };
    const int safeTheme = std::max(0, std::min(theme, XPlayerThemeCount - 1));
    return palettes[safeTheme];
}

inline const char* xPlayerUnifiedConfigPath() {
    return "sdmc:/switch/xplayer/configuration/xplayer.cfg";
}

inline const char* xPlayerLegacyAppearanceConfigPath() {
    return "sdmc:/switch/xplayer/configuration/apparence.cfg";
}

inline const char* xPlayerLegacyThemeConfigPath() {
    return "sdmc:/switch/xplayer/theme.cfg";
}

inline const char* xPlayerThemeName(int theme) {
    switch (theme) {
        case XPlayerThemeNSClassic: return "NS Style";
        case XPlayerThemeAuroraNight: return "Aurora Night";
        case XPlayerThemeEmeraldSunset: return "Emerald Gold";
        case XPlayerThemeObsidianGold: return "Obsidian Gold";
        case XPlayerThemeArcticIce: return "Arctic Ice";
        case XPlayerThemeCyberpunkMagenta: return "Neon Pink";
        case XPlayerThemeMonochrome: return "Monochrome";
        case XPlayerThemeRadioactive: return "Radioactive";
        case XPlayerThemePaperInk: return "Paper & Ink";
        default: return "NS Style";
    }
}

namespace xplayer_style_detail {

inline std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

inline std::string lower(const std::string& s) {
    std::string out = s;
    for (char& ch : out) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

inline const char* themeSlug(int theme) {
    switch (theme) {
        case XPlayerThemeNSClassic: return "ns classic style";
        case XPlayerThemeAuroraNight: return "aurora night";
        case XPlayerThemeEmeraldSunset: return "emerald sunset";
        case XPlayerThemeObsidianGold: return "obsidian gold";
        case XPlayerThemeArcticIce: return "arctic ice";
        case XPlayerThemeCyberpunkMagenta: return "neon pink";
        case XPlayerThemeMonochrome: return "monochrome";
        case XPlayerThemeRadioactive: return "radioactive";
        case XPlayerThemePaperInk: return "paper & ink";
        default: return "ns classic style";
    }
}

inline int parseThemeValue(const std::string& rawVal) {
    const std::string v = lower(trim(rawVal));
    if (v.empty()) {
        return -1;
    }
    if (v == "0" || v == "ns classic style" || v == "ns style" || v == "nsclassic") {
        return XPlayerThemeNSClassic;
    }
    if (v == "1" || v == "aurora night" || v == "auroranight") {
        return XPlayerThemeAuroraNight;
    }
    if (v == "2" || v == "emerald sunset" || v == "esmerald gold" || v == "emeraldsunset") {
        return XPlayerThemeEmeraldSunset;
    }
    if (v == "3" || v == "obsidian gold" || v == "obsidiangold") {
        return XPlayerThemeObsidianGold;
    }
    if (v == "4" || v == "arctic ice" || v == "arcticice") {
        return XPlayerThemeArcticIce;
    }
    if (v == "5" || v == "neon pink" || v == "cyberpunk magenta" || v == "cyberpunkmagenta") {
        return XPlayerThemeCyberpunkMagenta;
    }
    if (v == "6" || v == "monochrome") {
        return XPlayerThemeMonochrome;
    }
    if (v == "7" || v == "radioactive") {
        return XPlayerThemeRadioactive;
    }
    if (v == "8" || v == "paper & ink" || v == "paper and ink" ||
        v == "paperink" || v == "coral reef" || v == "coralreef") {
        return XPlayerThemePaperInk;
    }
    if (std::isdigit(static_cast<unsigned char>(v[0]))) {
        const int parsed = std::atoi(v.c_str());
        if (parsed >= 0 && parsed < XPlayerThemeCount) {
            return parsed;
        }
    }
    return -1;
}

inline bool readThemeFromFile(const char* path, int& outTheme) {
    FILE* file = std::fopen(path, "rb");
    if (!file) {
        return false;
    }
    char line[512] = {};
    bool found = false;
    std::string currentSection;
    while (std::fgets(line, sizeof(line), file)) {
        const std::string t = trim(line);
        if (t.empty() || t[0] == '#' || t[0] == ';') {
            continue;
        }
        if (t.size() >= 3 && t.front() == '[' && t.back() == ']') {
            currentSection = lower(trim(t.substr(1, t.size() - 2)));
            continue;
        }
        if (!currentSection.empty() && currentSection != "interface") {
            continue;
        }
        const size_t colon = t.find(':');
        if (colon != std::string::npos) {
            const std::string k = lower(trim(t.substr(0, colon)));
            const std::string val = trim(t.substr(colon + 1));
            if (k == "theme" || k == "appearance" || k == "apparence" || k == "tema") {
                const int parsed = parseThemeValue(val);
                if (parsed >= 0 && parsed < XPlayerThemeCount) {
                    outTheme = parsed;
                    found = true;
                }
            }
        } else if (!found) {
            const int parsed = parseThemeValue(t);
            if (parsed >= 0 && parsed < XPlayerThemeCount) {
                outTheme = parsed;
                found = true;
            }
        }
    }
    std::fclose(file);
    return found;
}

inline void ensureConfigDir() {
    mkdir("sdmc:/switch", 0777);
    mkdir("sdmc:/switch/xplayer", 0777);
    mkdir("sdmc:/switch/xplayer/configuration", 0777);
}

inline bool writeThemeIntoUnifiedConfig(int theme) {
    ensureConfigDir();
    const char* unifiedPath = xPlayerUnifiedConfigPath();
    std::vector<std::string> lines;

    FILE* existing = std::fopen(unifiedPath, "rb");
    if (existing) {
        char buf[512] = {};
        while (std::fgets(buf, sizeof(buf), existing)) {
            lines.emplace_back(buf);
        }
        std::fclose(existing);
    }

    std::string currentSection;
    int sectionStart = -1;
    int sectionEnd = static_cast<int>(lines.size());
    bool updatedExisting = false;

    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        const std::string t = trim(lines[i]);
        if (t.size() >= 3 && t.front() == '[' && t.back() == ']') {
            const std::string sec = lower(trim(t.substr(1, t.size() - 2)));
            if (sectionStart != -1 && sectionEnd == static_cast<int>(lines.size())) {
                sectionEnd = i;
            }
            currentSection = sec;
            if (currentSection == "interface" && sectionStart == -1) {
                sectionStart = i;
            }
            continue;
        }

        if (currentSection == "interface") {
            const size_t colon = t.find(':');
            if (colon != std::string::npos) {
                const std::string k = lower(trim(t.substr(0, colon)));
                if (k == "theme" || k == "appearance" || k == "apparence" || k == "tema") {
                    lines[i] = std::string("theme: ") + themeSlug(theme) + "\n";
                    updatedExisting = true;
                    break;
                }
            }
        }
    }

    if (!updatedExisting) {
        const std::string newLine = std::string("theme: ") + themeSlug(theme) + "\n";
        if (sectionStart == -1) {
            if (!lines.empty() && !lines.back().empty() && lines.back().back() != '\n') {
                lines.back().push_back('\n');
            }
            if (!lines.empty() && !trim(lines.back()).empty()) {
                lines.push_back("\n");
            }
            lines.push_back("[interface]\n");
            lines.push_back(newLine);
        } else {
            int insertPos = sectionEnd;
            while (insertPos > sectionStart + 1 && trim(lines[insertPos - 1]).empty()) {
                --insertPos;
            }
            lines.insert(lines.begin() + insertPos, newLine);
        }
    }

    const std::string tempPath = std::string(unifiedPath) + ".tmp";
    FILE* out = std::fopen(tempPath.c_str(), "wb");
    if (!out) {
        return false;
    }

    bool ok = true;
    for (const auto& l : lines) {
        if (std::fwrite(l.data(), 1, l.size(), out) != l.size()) {
            ok = false;
            break;
        }
    }
    if (std::fclose(out) != 0 || !ok) {
        std::remove(tempPath.c_str());
        return false;
    }

    std::remove(unifiedPath);
    if (std::rename(tempPath.c_str(), unifiedPath) != 0) {
        std::remove(tempPath.c_str());
        return false;
    }
    std::remove(xPlayerLegacyAppearanceConfigPath());
    std::remove(xPlayerLegacyThemeConfigPath());
    return true;
}

} // namespace xplayer_style_detail

inline int& xPlayerThemeStorage() {
    static int theme = XPlayerThemeNSClassic;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        int parsed = XPlayerThemeNSClassic;
        if (xplayer_style_detail::readThemeFromFile(xPlayerUnifiedConfigPath(), parsed)) {
            theme = parsed;
        } else if (xplayer_style_detail::readThemeFromFile(xPlayerLegacyAppearanceConfigPath(), parsed)) {
            theme = parsed;
            xplayer_style_detail::writeThemeIntoUnifiedConfig(theme);
        } else if (xplayer_style_detail::readThemeFromFile(xPlayerLegacyThemeConfigPath(), parsed)) {
            theme = parsed;
            xplayer_style_detail::writeThemeIntoUnifiedConfig(theme);
        }
    }
    return theme;
}

inline void xPlayerReloadThemeFromConfig() {
    int parsed = XPlayerThemeNSClassic;
    if (xplayer_style_detail::readThemeFromFile(xPlayerUnifiedConfigPath(), parsed) ||
        xplayer_style_detail::readThemeFromFile(xPlayerLegacyAppearanceConfigPath(), parsed) ||
        xplayer_style_detail::readThemeFromFile(xPlayerLegacyThemeConfigPath(), parsed)) {
        if (parsed >= 0 && parsed < XPlayerThemeCount)
            xPlayerThemeStorage() = parsed;
    }
}

bool refreshInterfaceConfigIfFileChanged();

inline void xPlayerMaybeReloadThemeFromConfig() {
    // Full periodic refresh (theme/font/size/opacity) when available.
    refreshInterfaceConfigIfFileChanged();
}

inline int xPlayerCurrentTheme() {
    xPlayerMaybeReloadThemeFromConfig();
    return xPlayerThemeStorage();
}

inline bool xPlayerSetTheme(int theme) {
    if (theme < 0 || theme >= XPlayerThemeCount)
        return false;
    xPlayerThemeStorage() = theme;
    return xplayer_style_detail::writeThemeIntoUnifiedConfig(theme);
}

inline void drawXPlayerGradientRect(SDL_Renderer* renderer,
                                    const SDL_Rect& rect,
                                    SDL_Color left,
                                    SDL_Color right,
                                    int maxSteps = 128) {
    if (!renderer || rect.w <= 0 || rect.h <= 0)
        return;

    const int steps = std::max(1, std::min(rect.w, maxSteps));
    for (int i = 0; i < steps; ++i) {
        const float t = steps == 1 ? 0.0f
                                  : static_cast<float>(i) / (steps - 1);
        const SDL_Color color = {
            static_cast<Uint8>(left.r + (right.r - left.r) * t),
            static_cast<Uint8>(left.g + (right.g - left.g) * t),
            static_cast<Uint8>(left.b + (right.b - left.b) * t),
            255
        };
        const int x0 = rect.x + (rect.w * i) / steps;
        const int x1 = rect.x + (rect.w * (i + 1)) / steps;
        SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
        SDL_Rect strip = {x0, rect.y, std::max(1, x1 - x0), rect.h};
        SDL_RenderFillRect(renderer, &strip);
    }
}

inline void drawXPlayerBackdrop(SDL_Renderer* renderer, int width, int height) {
    if (!renderer || width <= 0 || height <= 0)
        return;

    const XPlayerThemePalette& palette = xPlayerPalette(xPlayerCurrentTheme());
    constexpr int steps = 96;
    for (int i = 0; i < steps; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) / steps;
        SDL_Color color;
        const SDL_Color& from = t < 0.52f ? palette.backgroundBlue
                                          : palette.backgroundMid;
        const SDL_Color& to = t < 0.52f ? palette.backgroundMid
                                        : palette.backgroundRed;
        const float blend = t < 0.52f ? t / 0.52f : (t - 0.52f) / 0.48f;
        color = {
            static_cast<Uint8>(from.r + (to.r - from.r) * blend),
            static_cast<Uint8>(from.g + (to.g - from.g) * blend),
            static_cast<Uint8>(from.b + (to.b - from.b) * blend),
            255
        };
        SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
        const int x0 = (width * i) / steps;
        const int x1 = (width * (i + 1)) / steps;
        SDL_Rect strip = {x0, 0, std::max(1, x1 - x0), height};
        SDL_RenderFillRect(renderer, &strip);
    }
}

inline void drawXPlayerBrowserFrame(SDL_Renderer* renderer,
                                    const SDL_Rect& rect,
                                    int thickness = 3) {
    if (!renderer || rect.w <= 0 || rect.h <= 0 || thickness <= 0)
        return;

    const SDL_Rect top = {rect.x, rect.y, rect.w, thickness};
    const SDL_Rect bottom = {rect.x, rect.y + rect.h - thickness,
                             rect.w, thickness};
    const XPlayerThemePalette& palette = xPlayerPalette(xPlayerCurrentTheme());
    const SDL_Color frameBlue = palette.frameBlue;
    const SDL_Color frameRed = palette.frameRed;
    drawXPlayerGradientRect(renderer, top, frameBlue, frameRed);
    drawXPlayerGradientRect(renderer, bottom, frameBlue, frameRed);

    SDL_SetRenderDrawColor(renderer, frameBlue.r, frameBlue.g, frameBlue.b, 255);
    SDL_Rect left = {rect.x, rect.y + thickness, thickness,
                     std::max(0, rect.h - thickness * 2)};
    SDL_RenderFillRect(renderer, &left);

    SDL_SetRenderDrawColor(renderer, frameRed.r, frameRed.g, frameRed.b, 255);
    SDL_Rect right = {rect.x + rect.w - thickness, rect.y + thickness,
                      thickness, std::max(0, rect.h - thickness * 2)};
    SDL_RenderFillRect(renderer, &right);
}

inline void drawXPlayerActiveFrame(SDL_Renderer* renderer,
                                   const SDL_Rect& rect) {
    if (!renderer || rect.w <= 0 || rect.h <= 0)
        return;
    const XPlayerThemePalette& palette = xPlayerPalette(xPlayerCurrentTheme());
    const SDL_Rect top = {rect.x, rect.y, rect.w, 5};
    const SDL_Rect bottom = {rect.x, rect.y + rect.h - 5, rect.w, 5};
    drawXPlayerGradientRect(renderer, top, palette.accentBlue, palette.accentRed);
    drawXPlayerGradientRect(renderer, bottom, palette.accentBlue, palette.accentRed);
    SDL_SetRenderDrawColor(renderer, palette.accentBlue.r,
                           palette.accentBlue.g, palette.accentBlue.b, 255);
    SDL_Rect left = {rect.x, rect.y + 5, 5, std::max(0, rect.h - 10)};
    SDL_RenderFillRect(renderer, &left);
    SDL_SetRenderDrawColor(renderer, palette.accentRed.r,
                           palette.accentRed.g, palette.accentRed.b, 255);
    SDL_Rect right = {rect.x + rect.w - 5, rect.y + 5, 5,
                      std::max(0, rect.h - 10)};
    SDL_RenderFillRect(renderer, &right);
}

#endif