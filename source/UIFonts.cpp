#include "UIFonts.h"

#include <list>
#include <cstddef>
#include <functional>
#include <string>
#include <unordered_map>

namespace {

constexpr const char* kDefaultFontPath = "romfs:/resources/fonts/Roboto-Regular.ttf";
constexpr const char* kDefaultBoldFontPath = "romfs:/resources/fonts/Roboto-Bold.ttf";

struct FontCacheKey {
    std::string path;
    int size;
    bool bold;

    bool operator==(const FontCacheKey& other) const {
        return size == other.size && bold == other.bold && path == other.path;
    }
};

struct FontCacheKeyHash {
    std::size_t operator()(const FontCacheKey& key) const {
        const std::size_t h1 = std::hash<std::string>{}(key.path);
        const std::size_t h2 = std::hash<int>{}(key.size);
        const std::size_t h3 = std::hash<bool>{}(key.bold);
        return h1 ^ (h2 + 0x9e3779b9 + (h1 << 6) + (h1 >> 2)) ^
               (h3 + 0x9e3779b9 + (h2 << 6) + (h2 >> 2));
    }
};

std::string g_activeFontPath = kDefaultFontPath;
std::string g_activeBoldFontPath;
std::unordered_map<FontCacheKey, TTF_Font*, FontCacheKeyHash> g_fontCache;

struct CachedLabel {
    SDL_Renderer* renderer;
    TTF_Font* font;
    SDL_Color color;
    std::string text;
    SDL_Texture* texture;
    int w, h;
    size_t bytes;
};

std::list<CachedLabel> labels;
size_t labelBytes = 0;
constexpr size_t labelBudget = 1024 * 1024;

void discardOldestLabel() {
    labelBytes -= labels.back().bytes;
    SDL_DestroyTexture(labels.back().texture);
    labels.pop_back();
}


std::string resolveFontPath(const char* requestedPath, bool bold) {
    if (requestedPath && requestedPath[0] != '\0') {
        return std::string(requestedPath);
    }

    if (bold) {
        if (!g_activeBoldFontPath.empty())
            return g_activeBoldFontPath;
        return std::string(kDefaultBoldFontPath);
    }

    if (!g_activeFontPath.empty()) {
        return g_activeFontPath;
    }

    return std::string(kDefaultFontPath);
}

TTF_Font* openFontWithFallback(const std::string& path, int size) {
    TTF_Font* font = TTF_OpenFont(path.c_str(), size);
    if (font) {
        return font;
    }

    if (path != kDefaultFontPath) {
        font = TTF_OpenFont(kDefaultFontPath, size);
        if (font) {
            return font;
        }
    }

    return nullptr;
}

TTF_Font* getCachedFont(const char* requestedPath, int size, bool bold) {
    if (size <= 0) {
        return nullptr;
    }

    const std::string resolvedPath = resolveFontPath(requestedPath, bold);
    const FontCacheKey key{resolvedPath, size, bold};

    auto it = g_fontCache.find(key);
    if (it != g_fontCache.end()) {
        return it->second;
    }

    TTF_Font* font = openFontWithFallback(resolvedPath, size);
    if (!font) {
        return nullptr;
    }

    g_fontCache[key] = font;
    return font;
}

} // namespace

bool initUIFonts() {
    if (!TTF_WasInit()) {
        return false;
    }

    if (!getCachedFont(kDefaultFontPath, 24, false) ||
        !getCachedFont(kDefaultBoldFontPath, 24, true)) {
        cleanupUIFonts();
        return false;
    }

    return true;
}

void cleanupUIFonts() {
    while (!labels.empty())
        discardOldestLabel();
    for (auto& entry : g_fontCache) {
        if (entry.second) {
            TTF_CloseFont(entry.second);
        }
    }
    g_fontCache.clear();
}

bool setActiveUIFont(const char* fontPath) {
    const std::string targetPath =
        (fontPath && fontPath[0] != '\0') ? std::string(fontPath)
                                          : std::string(kDefaultFontPath);

    if (targetPath == g_activeFontPath) {
        return true;
    }

    TTF_Font* testFont = openFontWithFallback(targetPath, 20);
    if (!testFont) {
        return false;
    }
    TTF_CloseFont(testFont);

    cleanupUIFonts();
    g_activeFontPath = targetPath;
    return true;
}

const std::string& getActiveUIFont() {
    return g_activeFontPath;
}

bool setActiveBoldUIFont(const char* fontPath) {
    if (!fontPath || fontPath[0] == '\0') {
        g_activeBoldFontPath.clear();
        return true;
    }

    TTF_Font* testFont = openFontWithFallback(std::string(fontPath), 20);
    if (!testFont) {
        return false;
    }
    TTF_CloseFont(testFont);

    g_activeBoldFontPath = std::string(fontPath);
    return true;
}

const std::string& getActiveBoldUIFont() {
    return g_activeBoldFontPath;
}

void drawUITextStyled(
    SDL_Renderer* renderer,
    const char* text,
    const char* fontPath,
    int x,
    int y,
    int size,
    SDL_Color color,
    bool bold,
    UITextAlign align,
    int referenceX
) {
    if (!renderer || !text || !text[0]) {
        return;
    }

    TTF_Font* font = getCachedFont(fontPath, size, bold);
    if (!font) {
        return;
    }

    SDL_Texture* texture = nullptr;
    int width = 0, height = 0;
    bool transient = false;
    for (auto it = labels.begin(); it != labels.end(); ++it) {
        if (it->renderer != renderer || it->font != font ||
            it->color.r != color.r || it->color.g != color.g ||
            it->color.b != color.b || it->color.a != color.a || it->text != text)
            continue;
        texture = it->texture;
        width = it->w;
        height = it->h;
        labels.splice(labels.begin(), labels, it);
        break;
    }
    if (!texture) {
        SDL_Surface* surface = TTF_RenderUTF8_Blended(font, text, color);
        if (!surface)
            return;
        width = surface->w;
        height = surface->h;
        texture = SDL_CreateTextureFromSurface(renderer, surface);
        SDL_FreeSurface(surface);
        if (!texture)
            return;
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        SDL_SetTextureColorMod(texture, 255, 255, 255);
        SDL_SetTextureAlphaMod(texture, 255);

        const size_t bytes = static_cast<size_t>(width) * height * 4;
        transient = bytes > labelBudget / 4;
        if (!transient) {
            while (labels.size() >= 64 || labelBytes + bytes > labelBudget)
                discardOldestLabel();
            labels.push_front({renderer, font, color, text, texture, width, height, bytes});
            labelBytes += bytes;
        }
    }

    int drawX = x;
    switch (align) {
        case UITextAlign::CenterScreen: {
            int outW = 1280;
            int outH = 720;
            SDL_GetRendererOutputSize(renderer, &outW, &outH);
            drawX = (outW - width) / 2;
            break;
        }
        case UITextAlign::CenterAtX: {
            const int cx = (referenceX >= 0) ? referenceX : x;
            drawX = cx - width / 2;
            break;
        }
        case UITextAlign::Right: {
            const int rx = (referenceX >= 0) ? referenceX : x;
            drawX = rx - width;
            break;
        }
        case UITextAlign::Left:
        default:
            drawX = x;
            break;
    }

    SDL_Rect dst{drawX, y, width, height};
    SDL_RenderCopy(renderer, texture, nullptr, &dst);
    if (transient)
        SDL_DestroyTexture(texture);
}

void drawUIText(
    SDL_Renderer* renderer,
    const char* text,
    int x,
    int y,
    int size,
    SDL_Color color,
    bool bold
) {
    drawUITextStyled(renderer, text, nullptr, x, y, size, color, bold, UITextAlign::Left);
}

void drawUITextCentered(
    SDL_Renderer* renderer,
    const char* text,
    int y,
    int size,
    SDL_Color color,
    bool bold
) {
    drawUITextStyled(renderer, text, nullptr, 0, y, size, color, bold, UITextAlign::CenterScreen);
}

void drawUITextCenteredAt(
    SDL_Renderer* renderer,
    const char* text,
    int centerX,
    int y,
    int size,
    SDL_Color color,
    bool bold
) {
    drawUITextStyled(renderer, text, nullptr, centerX, y, size, color, bold, UITextAlign::CenterAtX, centerX);
}

void drawUITextRightAligned(
    SDL_Renderer* renderer,
    const char* text,
    int rightX,
    int y,
    int size,
    SDL_Color color,
    bool bold
) {
    drawUITextStyled(renderer, text, nullptr, rightX, y, size, color, bold, UITextAlign::Right, rightX);
}