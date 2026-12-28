#ifndef XPLAYER_INTERFACE_CONFIG_VIEW_H
#define XPLAYER_INTERFACE_CONFIG_VIEW_H

#include <switch.h>
#include <SDL2/SDL.h>

struct InterfaceConfigViewState {
    int selectedTheme = 0;
    bool themeSaved = false;
    bool themeSaveAttempted = false;
    int lastThemeTap = -1;
    Uint32 lastThemeTapTime = 0;

    bool focusOnFontSection = false;
    bool fontDropdownOpen = false;
    bool focusOnFontBold = false;
    int selectedFont = 0;
    int activeFont = 0;
    int fontScrollOffset = 0;
    bool fontBold = true;
    bool fontSaved = false;
    bool fontSaveAttempted = false;

    bool focusOnFontSizeSection = false;
    int selectedFontSize = 1;
    int activeFontSize = 1;

    bool focusOnTransparentPanelsSection = false;
    int panelOpacity = 0;
    bool transparentPanelsSaved = false;
    bool transparentPanelsSaveAttempted = false;

    bool contentItemFocused = true;

    int contentScrollY = 0;
    bool contentTouchDragging = false;
    bool contentTouchMoved = false;
    bool contentDragTargetDropdown = false;

    bool fontTouchDragging = false;
    bool fontTouchMoved = false;
    float fontTouchAnchorY = 0.0f;
    bool hasActiveFinger = false;
    Sint64 activeFingerId = 0;
    float lastPointerY = 0.0f;
    float dragAccumY = 0.0f;
    float totalDragDist = 0.0f;
};

void initInterfaceConfigViewState(InterfaceConfigViewState& state);

void handleInterfaceConfigViewInput(InterfaceConfigViewState& state,
                                    bool focused,
                                    u64 buttonsDown,
                                    bool left,
                                    bool right,
                                    bool up,
                                    bool down,
                                    bool& sidebarFocused);

void handleInterfaceConfigViewTouch(InterfaceConfigViewState& state,
                                    float touchX,
                                    float touchY,
                                    bool& sidebarFocused);

void handleInterfaceConfigViewTouchEvent(InterfaceConfigViewState& state,
                                         const SDL_Event& event,
                                         int renderW,
                                         int renderH,
                                         bool& sidebarFocused);

void drawInterfaceConfigViewContent(SDL_Renderer* renderer,
                                    const InterfaceConfigViewState& state,
                                    bool focused,
                                    const SDL_Color& textColor,
                                    const SDL_Color& mutedColor);

void cleanupInterfaceConfigViewFontCache();

#endif
