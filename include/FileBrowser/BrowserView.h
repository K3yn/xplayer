#pragma once

#include <SDL2/SDL.h>
#include <switch.h>

#include <string>
#include <vector>

#include "FileBrowser/DirectoryProvider.h"
#include "FileBrowser/LocalFileBrowser.h"
#include "FileBrowser/SambaBrowser.h"
#include "FileBrowser/UsbBrowser.h"

// Vista compartida por las tres fuentes del navegador. Gestiona el bucle, los
// mandos, el tacto y el dibujo; todo lo referente a datos va a través de
// DirectoryProvider.
class BrowserView {
public:
    BrowserView(SDL_Renderer* renderer, PadState& pad, std::string& outPath);

    bool run();

private:
    enum Source {
        SOURCE_SD = 0,
        SOURCE_SAMBA = 1,
        SOURCE_USB = 2
    };

    DirectoryProvider& provider();
    const DirectoryProvider& provider() const;

    bool isGrid() const;
    bool hasDeleteModal() const;
    std::string viewKey() const;

    void refreshItems(bool force);
    void resetSelection();
    bool checkCurrentDrive();
    void changeSource(int nextSource);
    void focusItemByPath(const std::string& path);

    bool activateSelection();
    void goBack();
    void handlePad();
    void handleTouch(SDL_Event& event);
    void draw();
    void requestExit(bool result);
    bool exit(bool result);

    std::string playbackError_;
    Uint32 playbackErrorSince_ = 0;
    bool selectionMade_ = false;
    bool shouldExit_ = false;
    bool exitResult_ = false;

    SDL_Renderer* renderer_;
    PadState& pad_;
    std::string& outPath_;

    LocalDirectoryProvider localProvider_;
    SambaDirectoryProvider sambaProvider_;
    UsbDirectoryProvider usbProvider_;

    int selectedSource_ = SOURCE_SD;
    bool sourcePanelFocused_ = true;

    std::vector<FileBrowserItem> items_;
    int selectedIndex_ = 0;
    int scrollOffset_ = 0;
    std::string previewMessage_;
    std::string actionError_;
    std::string debugMessage_ = "Browser ready";
    std::string viewKeyValue_;
    std::string lastFocusedItemKey_;
    Uint32 focusStartTick_ = 0;

    std::vector<FileBrowserItem> previewCacheItems_;
    std::string previewCacheMessage_;
    int previewCacheSource_ = -1;
    Uint32 previewCacheTime_ = 0;
    Uint32 statusMessageTime_ = 0;

    u64 previousButtons_ = 0;

    int renderW_ = 1280;
    int renderH_ = 720;
    Uint32 touchDownTime_ = 0;
    float touchStartX_ = 0.0f;
    float touchStartY_ = 0.0f;
    int scrollOffsetAtTouch_ = 0;
    bool isTrackingTouch_ = false;
    bool touchMoved_ = false;
    Uint32 lastNetworkTapTime_ = 0;
    Uint32 lastUsbTapTime_ = 0;
    Uint32 lastLocalTapTime_ = 0;
    bool focusStickEngaged_ = false;
};
