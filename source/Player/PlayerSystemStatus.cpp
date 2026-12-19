#include "Player/PlayerSystemStatus.h"

extern "C" {
#include <switch/services/psm.h>
#include <switch/services/nifm.h>
}

#include <algorithm>
#include <cstdio>
#include <ctime>

static bool gPlayerPsmAvailable = false;
static bool gPlayerNifmAvailable = false;
static Uint32 gLastBatteryStatusUpdate = 0;
static Uint32 gLastWifiStatusUpdate = 0;
static Uint32 gLastClockUpdate = 0;
static SystemStatusSnapshot gStatus = {};

bool initializeSystemStatusServices() {
    if (!gPlayerPsmAvailable)
        gPlayerPsmAvailable = R_SUCCEEDED(psmInitialize());
    if (!gPlayerNifmAvailable)
        gPlayerNifmAvailable = R_SUCCEEDED(nifmInitialize(NifmServiceType_User));
    gLastBatteryStatusUpdate = 0;
    gLastWifiStatusUpdate = 0;
    gLastClockUpdate = 0;
    return gPlayerPsmAvailable || gPlayerNifmAvailable;
}

void cleanupSystemStatusServices() {
    if (gPlayerPsmAvailable)
        psmExit();
    if (gPlayerNifmAvailable)
        nifmExit();
    gPlayerPsmAvailable = false;
    gPlayerNifmAvailable = false;
    gStatus = {};
}

SystemStatusSnapshot updateSystemStatus(Uint32 now) {
    if (gLastClockUpdate == 0 || now - gLastClockUpdate >= 1000) {
        const std::time_t timestamp = std::time(nullptr);
        std::tm localTime = {};
        if (localtime_r(&timestamp, &localTime)) {
            std::snprintf(gStatus.clockText, sizeof(gStatus.clockText), "%02d:%02d",
                          localTime.tm_hour, localTime.tm_min);
        }
        gLastClockUpdate = now;
    }

    if (gPlayerPsmAvailable &&
        (gLastBatteryStatusUpdate == 0 || now - gLastBatteryStatusUpdate >= 15000)) {
        u32 percentage = 0;
        if (R_SUCCEEDED(psmGetBatteryChargePercentage(&percentage)))
            gStatus.batteryPercent = static_cast<int>(std::min<u32>(percentage, 100));
        else
            gStatus.batteryPercent = -1;

        PsmChargerType chargerType = PsmChargerType_Unconnected;
        gStatus.batteryCharging = R_SUCCEEDED(psmGetChargerType(&chargerType)) &&
                                  chargerType != PsmChargerType_Unconnected;
        gLastBatteryStatusUpdate = now;
    }

    if (gPlayerNifmAvailable &&
        (gLastWifiStatusUpdate == 0 || now - gLastWifiStatusUpdate >= 5000)) {
        NifmInternetConnectionType connectionType = NifmInternetConnectionType_WiFi;
        NifmInternetConnectionStatus connectionStatus =
            NifmInternetConnectionStatus_ConnectingUnknown1;
        u32 strength = 0;
        if (R_SUCCEEDED(nifmGetInternetConnectionStatus(
                &connectionType, &strength, &connectionStatus)) &&
            connectionType == NifmInternetConnectionType_WiFi) {
            gStatus.wifiStrength = static_cast<int>(std::min<u32>(strength, 3));
        } else {
            gStatus.wifiStrength = -1;
        }
        gLastWifiStatusUpdate = now;
    }

    return gStatus;
}