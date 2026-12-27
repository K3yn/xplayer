#pragma once

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <string>

enum class UITextAlign {
    Left,
    CenterScreen,
    CenterAtX,
    Right
};

bool initUIFonts();
void cleanupUIFonts();

bool setActiveUIFont(const char* fontPath);
const std::string& getActiveUIFont();

bool setActiveBoldUIFont(const char* fontPath);
const std::string& getActiveBoldUIFont();

void drawUITextStyled(
    SDL_Renderer* renderer,
    const char* text,
    const char* fontPath,
    int x,
    int y,
    int size,
    SDL_Color color,
    bool bold,
    UITextAlign align = UITextAlign::Left,
    int referenceX = -1
);

void drawUIText(
    SDL_Renderer* renderer,
    const char* text,
    int x,
    int y,
    int size,
    SDL_Color color,
    bool bold = false
);

void drawUITextCentered(
    SDL_Renderer* renderer,
    const char* text,
    int y,
    int size,
    SDL_Color color,
    bool bold = false
);

void drawUITextCenteredAt(
    SDL_Renderer* renderer,
    const char* text,
    int centerX,
    int y,
    int size,
    SDL_Color color,
    bool bold = false
);

void drawUITextRightAligned(
    SDL_Renderer* renderer,
    const char* text,
    int rightX,
    int y,
    int size,
    SDL_Color color,
    bool bold = false
);