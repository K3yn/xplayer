#include <switch.h>
#include <SDL2/SDL.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "Config/ConfigView.h"
#include "Config/InterfaceConfig.h"
#include "Config/InterfaceConfigView.h"
#include "Config/SettingsContentClip.h"
#include "Config/SettingsTouchScroll.h"
#include "Config/PlaybackConfigView.h"
#include "Config/AudioConfigView.h"
#include "Config/SubtitlesConfigView.h"
#include "DebugSupport.h"
#include "UIFonts.h"
#include "XPlayerStyle.h"
#include "XPlayerUIDraw.h"
#include "UI/Icons/XPlayerIcons.h"

namespace {

constexpr int kSectionTitleX = 288;

constexpr int kConfigSidebarX = 16;
constexpr int kConfigSidebarY = 94;
constexpr int kConfigSidebarW = 243;
constexpr int kConfigSidebarH = 610;
constexpr int kConfigSidebarExitMargin = 20;

constexpr int kContentRectX = 261;
constexpr int kContentRectY = 94;
constexpr int kContentRectW = 1003;
constexpr int kContentRectH = 610;

SettingsTouchScroll::State gSettingsContentScrollState;

bool pointInConfigRect(float x, float y, const SDL_Rect& rect) {
    return x >= static_cast<float>(rect.x) &&
           x <= static_cast<float>(rect.x + rect.w) &&
           y >= static_cast<float>(rect.y) &&
           y <= static_cast<float>(rect.y + rect.h);
}

SDL_Rect getSidebarExitButtonRect(int sizePreset) {
    const int side = interfaceFontSizeForPreset(sizePreset, 42, 44, 46);

    return {
        kConfigSidebarX + kConfigSidebarW - side - kConfigSidebarExitMargin,
        kConfigSidebarY + kConfigSidebarH - side - kConfigSidebarExitMargin,
        side,
        side
    };
}

void drawSidebarExitButton(SDL_Renderer* renderer,
                           const SDL_Rect& rect,
                           bool focused,
                           const SDL_Color& color) {
    (void)color;
    if (!renderer || rect.w <= 0 || rect.h <= 0) {
        return;
    }

    SDL_SetRenderDrawColor(renderer, 16, 23, 38, 255);
    SDL_RenderFillRect(renderer, &rect);

    if (focused) {
        drawXPlayerActiveFrame(renderer, rect);
    } else {
        drawXPlayerBrowserFrame(renderer, rect, 2);
    }

    constexpr int kInnerMargin = 4;
    const SDL_Rect iconRect = {
        rect.x + kInnerMargin,
        rect.y + kInnerMargin,
        rect.w - kInnerMargin * 2,
        rect.h - kInnerMargin * 2
    };

    drawXPlayerExitIcon(renderer, iconRect, focused);
}

void drawFilledCircle(SDL_Renderer* renderer, int cx, int cy, int radius) {
    if (!renderer || radius <= 0) {
        return;
    }
    for (int dy = -radius; dy <= radius; ++dy) {
        const int span = static_cast<int>(
            std::floor(std::sqrt(static_cast<double>(radius * radius - dy * dy))));
        SDL_Rect line = {cx - span, cy + dy, span * 2 + 1, 1};
        SDL_RenderFillRect(renderer, &line);
    }
}

void drawCircleOutline(SDL_Renderer* renderer, int cx, int cy, int radius, int thickness) {
    if (!renderer || radius <= 0) {
        return;
    }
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
            if (err < 0) {
                err += 2 * y + 1;
            } else {
                --x;
                err += 2 * (y - x) + 1;
            }
        }
    }
}

void drawArrowUpDown(SDL_Renderer* renderer, int x, int midY, int size, const SDL_Color& color) {
    if (!renderer) {
        return;
    }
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

void drawArrowRight(SDL_Renderer* renderer, int x, int midY, int size, const SDL_Color& color) {
    if (!renderer) {
        return;
    }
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

void drawScaledSidebarGuide(SDL_Renderer* renderer,
                            int originX,
                            int originY,
                            int guideFontSize,
                            const char* fontPathPtr,
                            const XPlayerThemePalette& theme,
                            const SDL_Color& textColor,
                            const SDL_Color& hintText) {
    if (!renderer) {
        return;
    }

    const int armLen = std::clamp(guideFontSize - 1, 10, 22);
    const int armThick = std::clamp(guideFontSize / 2 + 1, 6, 12);
    const int dpadCenterX = originX + armLen;
    const int dpadCenterY = originY - std::max(22, armLen + guideFontSize + 8);

    const SDL_Rect vertArm = {
        dpadCenterX - armThick / 2,
        dpadCenterY - armLen,
        armThick,
        armLen * 2
    };
    const SDL_Rect horizArm = {
        dpadCenterX - armLen,
        dpadCenterY - armThick / 2,
        armLen * 2,
        armThick
    };

    SDL_SetRenderDrawColor(renderer, 36, 48, 72, 255);
    SDL_RenderFillRect(renderer, &vertArm);
    SDL_RenderFillRect(renderer, &horizArm);

    SDL_SetRenderDrawColor(renderer, theme.accentBlue.r,
                           theme.accentBlue.g, theme.accentBlue.b, 255);
    SDL_RenderDrawRect(renderer, &vertArm);
    SDL_SetRenderDrawColor(renderer, theme.accentRed.r,
                           theme.accentRed.g, theme.accentRed.b, 255);
    SDL_RenderDrawRect(renderer, &horizArm);

    const int arrowSize = std::clamp(guideFontSize - 1, 10, 22);
    const int dpadHintX = dpadCenterX + armLen + 7;
    const int lineGap = std::max(18, guideFontSize + 5);
    const int topRowY = dpadCenterY - lineGap;
    const int botRowY = dpadCenterY;

    drawArrowUpDown(renderer, dpadHintX + arrowSize / 2,
                    topRowY + guideFontSize / 2, arrowSize, theme.accentBlue);
    drawUITextStyled(renderer, ": SECTION", fontPathPtr,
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

struct ConfigFontCacheEntry {
    std::string path;
    int size = 0;
    TTF_Font* font = nullptr;
};

static std::vector<ConfigFontCacheEntry> g_configFontCache;

static TTF_Font* getConfigCachedFont(const std::string& path, int fontSize) {
    if (path.empty() || fontSize <= 0) return nullptr;
    for (auto& e : g_configFontCache) {
        if (e.size == fontSize && e.path == path) return e.font;
    }
    TTF_Font* font = TTF_OpenFont(path.c_str(), fontSize);
    g_configFontCache.push_back({path, fontSize, font});
    return font;
}

int estimateHelpTextWidth(const char* text, const char* fontPathPtr, int fontSize) {
    if (!text || !text[0] || fontSize <= 0) {
        return 0;
    }
    const std::string resolved = (fontPathPtr && fontPathPtr[0] != '\0')
        ? std::string(fontPathPtr)
        : getActiveUIFont();
    if (!resolved.empty()) {
        TTF_Font* font = getConfigCachedFont(resolved, fontSize);
        if (font) {
            int w = 0;
            int h = 0;
            const int rc = TTF_SizeUTF8(font, text, &w, &h);
            if (rc == 0 && w >= 0) {
                return w;
            }
        }
    }
    int len = 0;
    while (text[len] != '\0') {
        ++len;
    }
    return len * std::max(8, (fontSize * 10) / 16);
}

} // namespace

void showConfig(SDL_Renderer* renderer, PadState& pad) {
    if (!renderer) {
        return;
    }

    padUpdate(&pad);
    u64 previousButtons = padGetButtons(&pad);

    SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);

    const std::vector<std::string> categories = {
        "Playback",
        "Audio",
        "Subtitles",
        "Interface"
    };

    int selectedCategory = 0;
    bool sidebarFocused = true;
    bool sidebarExitFocused = false;
    int renderW = 1280;
    int renderH = 720;

    InterfaceConfigViewState interfaceState;
    initInterfaceConfigViewState(interfaceState);

    const auto activeConfigFontSizePreset = []() {
        return getActiveInterfaceFontSizePreset();
    };

    const auto sidebarExitButtonRect = [&activeConfigFontSizePreset]() {
        return getSidebarExitButtonRect(activeConfigFontSizePreset());
    };

    constexpr int itemX = 31;
    constexpr int itemYStart = 165;
    constexpr int itemW = 212;
    constexpr int itemH = 56;
    constexpr int itemGap = 8;

    int lastTouchScrollCategory = -1;

    while (appletMainLoop()) {
        refreshInterfaceConfigIfFileChanged();
        if (lastTouchScrollCategory != selectedCategory) {
            SettingsTouchScroll::reset(gSettingsContentScrollState);
            lastTouchScrollCategory = selectedCategory;
        }
        padUpdate(&pad);
        const u64 buttons = padGetButtons(&pad);
        const u64 buttonsDown = buttons & ~previousButtons;
        previousButtons = buttons;

        if (buttonsDown & HidNpadButton_B) {
            if (sidebarFocused) {
                return;
            }
            if (selectedCategory == 0) {
                if (playbackConfigViewHandleBack()) {
                    sidebarFocused = true;
                    sidebarExitFocused = false;
                }
                continue;
            }
            if (selectedCategory == 1) {
                if (audioConfigViewHandleBack()) {
                    sidebarFocused = true;
                    sidebarExitFocused = false;
                }
                continue;
            }
            if (selectedCategory == 2) {
                if (subtitlesConfigViewHandleBack()) {
                    sidebarFocused = true;
                    sidebarExitFocused = false;
                }
                continue;
            }
            sidebarFocused = true;
            sidebarExitFocused = false;
            continue;
        }

        const bool left = (buttonsDown &
            (HidNpadButton_Left | HidNpadButton_StickLLeft)) != 0;
        const bool right = (buttonsDown &
            (HidNpadButton_Right | HidNpadButton_StickLRight)) != 0;
        const bool up = (buttonsDown &
            (HidNpadButton_Up | HidNpadButton_StickLUp)) != 0;
        const bool down = (buttonsDown &
            (HidNpadButton_Down | HidNpadButton_StickLDown)) != 0;

        if (sidebarFocused && sidebarExitFocused) {
            if (left || (buttonsDown & HidNpadButton_A)) {
                return;
            }
            if (up) {
                sidebarExitFocused = false;
                selectedCategory = static_cast<int>(categories.size()) - 1;
            } else if (down) {
                sidebarExitFocused = false;
                selectedCategory = 0;
            }
            continue;
        }

        if (sidebarFocused) {
            sidebarExitFocused = false;
            if (left) {
                return;
            }
            if (right) {
                sidebarFocused = false;
            }
            if (up) {
                selectedCategory = (selectedCategory +
                    static_cast<int>(categories.size()) - 1) %
                    static_cast<int>(categories.size());
            }
            if (down) {
                const int nextCategory = selectedCategory + 1;
                if (nextCategory >= static_cast<int>(categories.size())) {
                    sidebarExitFocused = true;
                } else {
                    selectedCategory = nextCategory;
                }
            }
            if ((buttonsDown & HidNpadButton_A) && !sidebarExitFocused) {
                sidebarFocused = false;
            }
        } else {
            sidebarExitFocused = false;
            const bool contentFocused = !sidebarFocused;
            switch (selectedCategory) {
                case 0:
                    handlePlaybackConfigViewInput(contentFocused, buttonsDown,
                                              left, right, up, down,
                                              sidebarFocused);
                    break;
                case 1:
                    handleAudioConfigViewInput(contentFocused, buttonsDown,
                                           left, right, up, down,
                                           sidebarFocused);
                    break;
                case 2:
                    handleSubtitlesConfigViewInput(contentFocused, buttonsDown,
                                               left, right, up, down,
                                               sidebarFocused);
                    break;
                case 3:
                    handleInterfaceConfigViewInput(interfaceState, contentFocused,
                                                 buttonsDown, left, right, up,
                                                 down, sidebarFocused);
                    break;
            }
        }

        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                SDL_PushEvent(&event);
                return;
            }

            const bool emulatedTouchMouse =
                (event.type == SDL_MOUSEBUTTONDOWN ||
                 event.type == SDL_MOUSEMOTION ||
                 event.type == SDL_MOUSEBUTTONUP) &&
                event.button.which == SDL_TOUCH_MOUSEID;
            if (emulatedTouchMouse) {
                continue;
            }

            if (event.type == SDL_MOUSEBUTTONDOWN ||
                event.type == SDL_FINGERDOWN ||
                event.type == SDL_MOUSEMOTION ||
                event.type == SDL_FINGERMOTION ||
                event.type == SDL_MOUSEBUTTONUP ||
                event.type == SDL_FINGERUP) {
                SDL_GetRendererOutputSize(renderer, &renderW, &renderH);

                const bool touchDown =
                    event.type == SDL_MOUSEBUTTONDOWN ||
                    event.type == SDL_FINGERDOWN;

                float touchX = 0.0f;
                float touchY = 0.0f;
                if (touchDown) {
                    if (event.type == SDL_FINGERDOWN) {
                        touchX = event.tfinger.x * renderW;
                        touchY = event.tfinger.y * renderH;
                    } else {
                        touchX = static_cast<float>(event.button.x);
                        touchY = static_cast<float>(event.button.y);
                    }
                }

                if (touchDown && pointInConfigRect(touchX, touchY,
                                                   sidebarExitButtonRect())) {
                    return;
                }

                if (selectedCategory == 3) {
                    handleInterfaceConfigViewTouchEvent(interfaceState, event,
                                                    renderW, renderH,
                                                    sidebarFocused);
                }

                // Playback, Audio y Subtitles: arrastre táctil igual que Interface.
                if (selectedCategory <= 2) {
                    const bool isDown =
                        event.type == SDL_FINGERDOWN ||
                        (event.type == SDL_MOUSEBUTTONDOWN &&
                         event.button.button == SDL_BUTTON_LEFT);
                    const bool isMotion =
                        event.type == SDL_FINGERMOTION ||
                        event.type == SDL_MOUSEMOTION;
                    const bool isUp =
                        event.type == SDL_FINGERUP ||
                        (event.type == SDL_MOUSEBUTTONUP &&
                         event.button.button == SDL_BUTTON_LEFT);

                    if (isDown) {
                        float x = 0.0f;
                        float y = 0.0f;
                        SettingsTouchScroll::begin(gSettingsContentScrollState,
                                                   event, renderW, renderH,
                                                   SettingsLayout::kContentClip,
                                                   x, y);
                    } else if (isMotion) {
                        int scrollY = 0;
                        int maxScrollY = 0;
                        switch (selectedCategory) {
                            case 0:
                                scrollY = playbackConfigViewScrollY();
                                maxScrollY = playbackConfigViewMaxScrollY();
                                break;
                            case 1:
                                scrollY = audioConfigViewScrollY();
                                maxScrollY = audioConfigViewMaxScrollY();
                                break;
                            case 2:
                                scrollY = subtitlesConfigViewScrollY();
                                maxScrollY = subtitlesConfigViewMaxScrollY();
                                break;
                        }
                        SettingsTouchScroll::move(gSettingsContentScrollState,
                                                  event, renderW, renderH,
                                                  scrollY, maxScrollY);
                        switch (selectedCategory) {
                            case 0:
                                playbackConfigViewSetScrollY(scrollY);
                                break;
                            case 1:
                                audioConfigViewSetScrollY(scrollY);
                                break;
                            case 2:
                                subtitlesConfigViewSetScrollY(scrollY);
                                break;
                        }
                    } else if (isUp) {
                        SettingsTouchScroll::end(gSettingsContentScrollState,
                                                 event);
                    }
                }

                if (touchDown) {
                    const bool inSidebarRect = pointInConfigRect(
                        touchX, touchY,
                        {kConfigSidebarX, kConfigSidebarY,
                         kConfigSidebarW, kConfigSidebarH});
                    const bool inContentRect =
                        touchX >= kContentRectX &&
                        touchX <= kContentRectX + kContentRectW &&
                        touchY >= kContentRectY &&
                        touchY <= kContentRectY + kContentRectH;

                    if (inSidebarRect) {
                        bool hitCategoryItem = false;
                        for (size_t i = 0; i < categories.size(); ++i) {
                            const int itemY =
                                itemYStart + static_cast<int>(i) *
                                (itemH + itemGap);

                            if (touchY >= itemY &&
                                touchY <= itemY + itemH) {
                                selectedCategory = static_cast<int>(i);
                                sidebarFocused = false;
                                sidebarExitFocused = false;
                                hitCategoryItem = true;
                                break;
                            }
                        }
                        if (!hitCategoryItem) {
                            sidebarFocused = true;
                            sidebarExitFocused = false;
                        }
                    } else if (inContentRect) {
                        sidebarFocused = false;
                        sidebarExitFocused = false;
                    }

                    switch (selectedCategory) {
                        case 0:
                            handlePlaybackConfigViewTouch(touchX, touchY,
                                                      sidebarFocused);
                            break;
                        case 1:
                            handleAudioConfigViewTouch(touchX, touchY,
                                                   sidebarFocused);
                            break;
                        case 2:
                            handleSubtitlesConfigViewTouch(touchX, touchY,
                                                       sidebarFocused);
                            break;
                        default:
                            break;
                    }
                }
            }
        }

        drawXPlayerBackdrop(renderer, 1280, 720);
        const XPlayerThemePalette& theme = xPlayerPalette(xPlayerCurrentTheme());

        const int activeSizePreset = activeConfigFontSizePreset();

        const int headerFontSize = interfaceFontSizeForPreset(activeSizePreset, 50, 54, 58);
        const int categoryFontSize = interfaceFontSizeForPreset(activeSizePreset, 32, 36, 40);
        const int sectionTitleFontSize = interfaceFontSizeForPreset(activeSizePreset, 48, 52, 56);
        const int guideFontSize = interfaceFontSizeForPreset(activeSizePreset, 16, 20, 24);
        const int helpFontSize = interfaceFontSizeForPreset(activeSizePreset, 20, 22, 24);

        const std::string& activeFontPath = getActiveUIFont();
        const char* fontPathPtr = activeFontPath.empty() ? nullptr : activeFontPath.c_str();

        const SDL_Color titleColor = theme.accentBlue;
        const SDL_Color textColor = {235, 240, 248, 255};
        const SDL_Color mutedColor = {155, 170, 190, 255};
        const SDL_Color accentColor = theme.accentBlue;
        drawUITextStyled(renderer, "SETTINGS", fontPathPtr, 48, 18, headerFontSize,
                         titleColor, true, UITextAlign::Left, -1);

        const SDL_Rect sidebarRect = {
            kConfigSidebarX, kConfigSidebarY, kConfigSidebarW, kConfigSidebarH
        };
        drawInterfacePanelFill(renderer, sidebarRect, 24, 32, 48);
        if (sidebarFocused) {
            drawXPlayerActiveFrame(renderer, sidebarRect);
        } else {
            drawXPlayerBrowserFrame(renderer, sidebarRect);
        }

        for (size_t i = 0; i < categories.size(); ++i) {
            const int itemY =
                itemYStart + static_cast<int>(i) * (itemH + itemGap);

            const SDL_Rect itemRect = {
                itemX,
                itemY,
                itemW,
                itemH
            };

            if (static_cast<int>(i) == selectedCategory) {
                drawXPlayerGradientRect(renderer, itemRect,
                                        theme.darkBlue, theme.darkRed);
            } else {
                SDL_SetRenderDrawColor(renderer, 30, 40, 60, 255);
                SDL_RenderFillRect(renderer, &itemRect);
            }

            if (static_cast<int>(i) == selectedCategory && sidebarFocused) {
                drawXPlayerActiveFrame(renderer, itemRect);
            } else if (static_cast<int>(i) == selectedCategory) {
                drawXPlayerBrowserFrame(renderer, itemRect);
            }

            const int categoryTextY =
                itemY + std::max(6, (itemH - categoryFontSize) / 2 - 2);
            drawUITextStyled(
                renderer,
                categories[i].c_str(),
                fontPathPtr,
                itemX + 12,
                categoryTextY,
                categoryFontSize,
                textColor,
                static_cast<int>(i) == selectedCategory,
                UITextAlign::Left,
                -1
            );
        }

        const SDL_Color hintText = {175, 190, 210, 255};
        const SDL_Rect exitRect = sidebarExitButtonRect();
        const int guideOriginY = std::min(622 - (guideFontSize - 11), exitRect.y - 16) + 24;
        drawScaledSidebarGuide(renderer, itemX, guideOriginY, guideFontSize,
                               fontPathPtr, theme, textColor, hintText);

        const bool exitButtonFocused = sidebarFocused && sidebarExitFocused;
        drawSidebarExitButton(renderer, exitRect,
                              exitButtonFocused,
                              exitButtonFocused ? textColor : mutedColor);

        const SDL_Rect contentRect = {
            kContentRectX, kContentRectY, kContentRectW, kContentRectH
        };
        drawInterfacePanelFill(renderer, contentRect, 24, 32, 48);
        if (sidebarFocused) {
            drawXPlayerBrowserFrame(renderer, contentRect);
        } else {
            drawXPlayerActiveFrame(renderer, contentRect);
        }

        const SDL_Rect sectionTitleClip = {
            kSectionTitleX,
            108,
            std::max(1, (kContentRectX + kContentRectW - 24) - kSectionTitleX),
            std::max(1, 172 - 108)
        };
        SDL_Rect prevClip = {};
        const SDL_bool hadClip = SDL_RenderIsClipEnabled(renderer);
        SDL_RenderGetClipRect(renderer, &prevClip);
        SDL_RenderSetClipRect(renderer, &sectionTitleClip);

        drawUITextStyled(
            renderer,
            categories[selectedCategory].c_str(),
            fontPathPtr,
            kSectionTitleX,
            113,
            sectionTitleFontSize,
            accentColor,
            true,
            UITextAlign::Left,
            -1
        );

        if (hadClip) {
            SDL_RenderSetClipRect(renderer, &prevClip);
        } else {
            SDL_RenderSetClipRect(renderer, nullptr);
        }

        const SDL_Rect headingRule = {
            kSectionTitleX,
            SettingsLayout::kHeadingRuleY,
            (kContentRectX + kContentRectW - 40) - kSectionTitleX,
            SettingsLayout::kHeadingRuleH
        };
        drawXPlayerGradientRect(renderer, headingRule,
                                theme.accentBlue, theme.accentRed);

        const char* contentHelp = sidebarFocused
            ? ""
            : "Up/Down: Navigate   -   Left/B: Sidebar";
        const int helpCenterX = kContentRectX + kContentRectW / 2;
        const int helpTextY = 665;
        const int helpTextW = estimateHelpTextWidth(contentHelp, fontPathPtr, helpFontSize);
        const int bandPadX = 20;
        const int maxBandW = std::max(1, kContentRectW - 24);
        const int bandW = (helpTextW > 0)
            ? std::clamp(helpTextW + bandPadX * 2, 1, maxBandW)
            : 1;
        const int bandTopY = helpTextY - 2;
        const int bandH = std::max(1, helpFontSize + 6);

        const SDL_Rect helpClip = {
            helpCenterX - bandW / 2,
            bandTopY,
            bandW,
            bandH
        };

        const int scrollClipTop = SettingsLayout::kContentClipTop;
        const SDL_Rect scrollBodyClip = {
            SettingsLayout::kContentClip.x,
            scrollClipTop,
            SettingsLayout::kContentClip.w,
            std::max(1, SettingsLayout::kContentClipBottom - scrollClipTop)
        };

        SDL_RenderGetClipRect(renderer, &prevClip);
        SDL_RenderSetClipRect(renderer, &scrollBodyClip);

        const bool contentFocused = !sidebarFocused;
        switch (selectedCategory) {
            case 0:
                drawPlaybackConfigViewContent(renderer, contentFocused,
                                          textColor, mutedColor);
                break;
            case 1:
                drawAudioConfigViewContent(renderer, contentFocused,
                                       textColor, mutedColor);
                break;
            case 2:
                drawSubtitlesConfigViewContent(renderer, contentFocused,
                                           textColor, mutedColor);
                break;
            case 3:
                drawInterfaceConfigViewContent(renderer, interfaceState,
                                           contentFocused, textColor,
                                           mutedColor);
                break;
        }

        if (hadClip) {
            SDL_RenderSetClipRect(renderer, &prevClip);
        } else {
            SDL_RenderSetClipRect(renderer, nullptr);
        }

        SDL_RenderGetClipRect(renderer, &prevClip);
        SDL_RenderSetClipRect(renderer, &helpClip);
        if (helpTextW > 0) {
            SDL_BlendMode prevBlend = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(renderer, &prevBlend);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, 24, 32, 48, 210);
            SDL_RenderFillRect(renderer, &helpClip);
            SDL_SetRenderDrawBlendMode(renderer, prevBlend);
        }
        drawUITextStyled(renderer, contentHelp, fontPathPtr, helpCenterX, helpTextY,
                         helpFontSize, {235, 240, 248, 255}, false, UITextAlign::CenterAtX,
                         helpCenterX);
        if (hadClip) {
            SDL_RenderSetClipRect(renderer, &prevClip);
        } else {
            SDL_RenderSetClipRect(renderer, nullptr);
        }

        drawXPlayerBrowserFrame(renderer, {8, 8, 1264, 704}, 5);

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }
}
void cleanupConfigViewFontCache() {
    for (auto& e : g_configFontCache) {
        if (e.font) TTF_CloseFont(e.font);
    }
    g_configFontCache.clear();
}
