#pragma once

#include <SDL2/SDL.h>

struct SystemStatusSnapshot {
    int batteryPercent = -1;
    bool batteryCharging = false;
    int wifiStrength = -1;
    char clockText[8] = {};
};

bool initializeSystemStatusServices();
void cleanupSystemStatusServices();
SystemStatusSnapshot updateSystemStatus(Uint32 now);