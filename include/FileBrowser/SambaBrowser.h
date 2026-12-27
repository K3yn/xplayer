#pragma once

#include <string>
#include <vector>

#include <SDL2/SDL.h>
#include <switch.h>

#include "FileBrowser/DirectoryProvider.h"
#include "Network/SambaConnection.h"

class SambaConnection;

// Conexión SMB persistente utilizada por el navegador y por MPV.
SambaConnection* getSambaConnection();

// Implementación del proveedor común para SMB.
// Gestiona las tres páginas (servidores, recursos compartidos y archivos).
class SambaDirectoryProvider : public DirectoryProvider {
public:
    SambaDirectoryProvider();

    Level level() const override { return level_; }
    const char* title() const override { return "LOCAL NETWORK"; }
    std::string subtitle() const override;
    const char* help() const override;

    bool isGrid() const override { return level_ == Level::Servers; }
    bool truncateDuration() const override { return true; }

    void resolveDuration(FileBrowserItem& item) override;
    bool refresh(std::vector<FileBrowserItem>& out, std::string& error) override;
    EnterResult enter(const FileBrowserItem& item,
                      std::vector<FileBrowserItem>& out,
                      std::string& error) override;
    BackResult goBack(std::vector<FileBrowserItem>& out,
                      std::string& error) override;

    void onEnter() override;
    void onLeave() override;

    bool commitSelection(const FileBrowserItem& item,
                         std::string& outPath,
                         std::string& error) override;
    bool playbackPath(const FileBrowserItem& item,
                      std::string& outPath) const override;
    bool restore(std::vector<FileBrowserItem>& out, std::string& error) override;
    std::string restoredSelection() const override { return restoredSelection_; }
    std::string stateKey() const override {
        return std::to_string(static_cast<int>(level_)) + ":" + currentPath_;
    }

    bool supportsServerActions() const override { return level_ == Level::Servers; }
    bool isServerItem(int index) const override;
    bool isAddItem(const FileBrowserItem& item) const override;
    void addItem() override;
    void editItem(int index) override;
    void requestDelete(int index) override;
    void cancelDelete() override;
    bool hasPendingDelete() const override { return pendingDelete_ >= 0; }
    std::string pendingDeleteName() const override;
    bool confirmDelete() override;

    std::string actionError() const override { return actionError_; }
    void clearActionError() override { actionError_.clear(); }

private:
    bool ensureServersLoaded();
    std::vector<FileBrowserItem> buildServerRows();
    void buildShareRows();

    Level level_ = Level::Servers;
    std::vector<SambaShareInfo> shares_;
    std::vector<FileBrowserItem> shareRows_;
    std::vector<FileBrowserItem> dirItems_;
    std::string currentPath_ = "/";
    std::string actionError_;
    std::string restoredSelection_;
    int pendingDelete_ = -1;
    bool serversLoaded_ = false;
};
