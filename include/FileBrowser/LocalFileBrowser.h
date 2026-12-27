#pragma once

#include <string>
#include <vector>
#include <map>
#include <cstdint>

#include "FileBrowser/DirectoryProvider.h"
#include "FileBrowser/BrowserSession.h"

// Modulo especifico de almacenamiento local (tarjeta SD: sdmc:/).
std::string getLocalStartPath();
void saveLocalPath(const std::string& path);
void saveLocalResume(const std::string& dirPath, const std::string& filePath);
const std::string& getLocalResumeFile();
void clearLocalSavedPath();
bool loadLocalDirectoryItems(
    const std::string& path,
    std::vector<FileBrowserItem>& items,
    std::map<std::string, std::string>& durationCache
);

// Implementación del proveedor común para la tarjeta SD.
class LocalDirectoryProvider : public DirectoryProvider {
public:
    LocalDirectoryProvider();

    Level level() const override { return Level::Files; }
    const char* title() const override { return "LOCAL STORAGE"; }
    std::string subtitle() const override;
    const char* help() const override;
    const char* openMessage() const override { return "OPENING: "; }

    void resolveDuration(FileBrowserItem& item) override;
    bool refresh(std::vector<FileBrowserItem>& out, std::string& error) override;
    EnterResult enter(const FileBrowserItem& item,
                      std::vector<FileBrowserItem>& out,
                      std::string& error) override;
    BackResult goBack(std::vector<FileBrowserItem>& out,
                      std::string& error) override;

    bool commitSelection(const FileBrowserItem& item,
                         std::string& outPath,
                         std::string& error) override;
    bool playbackPath(const FileBrowserItem& item,
                      std::string& outPath) const override;
    bool restore(std::vector<FileBrowserItem>& out, std::string& error) override;
    std::string restoredSelection() const override { return restoredSelection_; }
    std::string stateKey() const override { return currentPath_; }

private:
    std::string currentPath_;
    std::map<std::string, std::string> durationCache_;
    std::string restoredSelection_;
};
