#pragma once

#include <cstdint>
#include <string>

// Datos neutrales que utiliza la interfaz general del navegador.
struct FileBrowserItem {
    std::string name;
    std::string fullPath;
    std::string sizeStr;
    std::string durationStr;
    bool isDirectory;
    bool isParentLink;
    uint64_t fileSize = 0;
    bool durationPending = false;
};
