#pragma once

#include <cstddef>
#include <string>
#include <vector>

struct SambaResumeInfo {
    bool valid = false;
    std::string serverName;
    std::string host;
    std::string shareName;
    std::string path;
    std::string filePath;
    std::size_t activeServerIndex = 0;
};

struct UsbResumeInfo {
    bool valid = false;
    std::string mountName;
    std::string path;
    std::string filePath;
};

struct LocalResumeInfo {
    std::string path;
    std::string filePath;
};

struct BrowserSession {
    // 0=SD, 1=SMB, 2=USB (mismo orden que FileBrowser).
    bool hasLastSource = false;
    int lastSource = 0;

    SambaResumeInfo samba;
    UsbResumeInfo usb;
    LocalResumeInfo local;

    std::vector<std::string> playbackQueue;
    std::size_t playbackQueueIndex = 0;

    std::string playbackError;
    bool usbDisconnectedNotice = false;
    bool usbFsInitialized = false;
};

BrowserSession& browserSession();
