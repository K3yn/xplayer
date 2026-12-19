#ifndef XPLAYER_INTERFACE_CONFIG_H
#define XPLAYER_INTERFACE_CONFIG_H

#include <string>
#include <vector>

enum InterfaceFontSizePreset {
    InterfaceFontSizeSmall = 0,
    InterfaceFontSizeMedium,
    InterfaceFontSizeLarge,
    InterfaceFontSizeCount
};

struct InterfaceFontEntry {
    std::string displayName;
    std::string romfsPath;
};

void applySavedInterfaceConfigOnStartup();
int getSavedInterfaceFontSizePreset();
int getActiveInterfaceFontSizePreset();
void setActiveInterfaceFontSizePreset(int preset);

int interfaceFontSizeForPreset(int preset, int smallSize, int mediumSize, int largeSize);
int scaledInterfaceFontSize(int baseSize, int preset);
int scaledInterfaceFontSize(int baseSize, int preset, int minSize, int maxSize);

const std::vector<InterfaceFontEntry>& interfaceAvailableFonts();
bool writeInterfaceConfig(int sizePreset, const std::string& fontPath);

#endif
