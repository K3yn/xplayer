
#include "UIFonts.h"

#include <map>

static const char* FONT_REGULAR =
    "romfs:/resources/fonts/Roboto-Regular.ttf";

static const char* FONT_BOLD =
    "romfs:/resources/fonts/Roboto-Bold.ttf";

static std::map<int, TTF_Font*> regularFonts;
static std::map<int, TTF_Font*> boldFonts;

static TTF_Font* getFont(int size, bool bold)
{
    std::map<int, TTF_Font*>& fonts =
        bold ? boldFonts : regularFonts;

    auto it = fonts.find(size);

    if (it != fonts.end())
        return it->second;

    const char* path = bold ? FONT_BOLD : FONT_REGULAR;

    TTF_Font* font = TTF_OpenFont(path, size);

    if (!font)
        return nullptr;

    fonts[size] = font;

    return font;
}

bool initUIFonts()
{
    if (!TTF_WasInit())
        return false;

    // Comprobar que ambas fuentes pueden cargarse.
    if (!getFont(24, false) || !getFont(24, true))
    {
        cleanupUIFonts();
        return false;
    }

    return true;
}

void cleanupUIFonts()
{
    for (auto& font : regularFonts)
        TTF_CloseFont(font.second);

    for (auto& font : boldFonts)
        TTF_CloseFont(font.second);

    regularFonts.clear();
    boldFonts.clear();
}

static void renderUIText(
    SDL_Renderer* renderer,
    const char* text,
    int x,
    int y,
    int size,
    SDL_Color color,
    bool bold,
    bool centered
)
{
    if (!renderer || !text)
        return;

    TTF_Font* font = getFont(size, bold);

    if (!font)
        return;

    SDL_Surface* surface =
        TTF_RenderUTF8_Blended(font, text, color);

    if (!surface)
        return;

    if (centered)
    {
        int screenWidth;
        int screenHeight;

        if (SDL_GetRendererOutputSize(
                renderer, &screenWidth, &screenHeight) == 0)
        {
            x = (screenWidth - surface->w) / 2;
        }
        else
        {
            x = (1280 - surface->w) / 2;
        }
    }

    SDL_Texture* texture =
        SDL_CreateTextureFromSurface(renderer, surface);

    if (texture)
    {
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        SDL_SetTextureColorMod(texture, 255, 255, 255);
        SDL_SetTextureAlphaMod(texture, 255);

        SDL_Rect destination = {
            x, y, surface->w, surface->h
        };

        SDL_RenderCopy(renderer, texture, nullptr, &destination);

        SDL_DestroyTexture(texture);
    }

    SDL_FreeSurface(surface);
}

void drawUIText(
    SDL_Renderer* renderer,
    const char* text,
    int x,
    int y,
    int size,
    SDL_Color color,
    bool bold
)
{
    renderUIText(renderer, text, x, y, size, color, bold, false);
}

void drawUITextCentered(
    SDL_Renderer* renderer,
    const char* text,
    int y,
    int size,
    SDL_Color color,
    bool bold
)
{
    renderUIText(renderer, text, 0, y, size, color, bold, true);
}

// Dibuja el texto usando el borde derecho como coordenada de referencia.
void drawUITextRightAligned(
    SDL_Renderer* renderer,
    const char* text,
    int rightX,
    int y,
    int size,
    SDL_Color color,
    bool bold
)
{
    if (!renderer || !text || !text[0])
        return;

    TTF_Font* font = getFont(size, bold);
    if (!font)
        return;

    SDL_Surface* surface = TTF_RenderUTF8_Blended(font, text, color);
    if (!surface)
        return;

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);

    if (texture)
    {
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        SDL_SetTextureColorMod(texture, 255, 255, 255);
        SDL_SetTextureAlphaMod(texture, 255);

        SDL_Rect destination = {
            rightX - surface->w,
            y,
            surface->w,
            surface->h
        };
 
        SDL_RenderCopy(renderer, texture, nullptr, &destination);
        SDL_DestroyTexture(texture);
    }

    SDL_FreeSurface(surface);
}
