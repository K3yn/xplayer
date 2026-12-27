#ifndef XPLAYER_INTERFACE_CONFIG_H
#define XPLAYER_INTERFACE_CONFIG_H

#include <string>
#include <vector>
#include <SDL2/SDL.h>

enum InterfaceFontSizePreset {
    InterfaceFontSizeSmall = 0,
    InterfaceFontSizeMedium,
    InterfaceFontSizeLarge,
    InterfaceFontSizeCount
};

struct InterfaceFontEntry {
    std::string displayName; // family name
    std::string regularPath;
    std::string boldPath;
};

void applySavedInterfaceConfigOnStartup();
bool refreshInterfaceConfigIfFileChanged();
int getSavedInterfaceFontSizePreset();
int getActiveInterfaceFontSizePreset();
void setActiveInterfaceFontSizePreset(int preset);
bool getSavedInterfaceFontBold();
bool getActiveInterfaceFontBold();
void setActiveInterfaceFontBold(bool bold);
enum InterfacePanelOpacity {
    InterfacePanelOpacitySolid = 0,
    InterfacePanelOpacityTransparent,
    InterfacePanelOpacityCount
};

int getSavedInterfacePanelOpacity();
int getInterfacePanelOpacity();
void setInterfacePanelOpacity(int mode);
void drawInterfacePanelFill(SDL_Renderer* renderer, const SDL_Rect& rect, Uint8 r, Uint8 g, Uint8 b);

int interfaceFontSizeForPreset(int preset, int smallSize, int mediumSize, int largeSize);
int scaledInterfaceFontSize(int baseSize, int preset);
int scaledInterfaceFontSize(int baseSize, int preset, int minSize, int maxSize);

const std::vector<InterfaceFontEntry>& interfaceAvailableFonts();
void syncActiveBoldFontFromActiveFont();
bool writeInterfaceConfig(int sizePreset, const std::string& fontPath, bool fontBold, int panelOpacity);

#endif
