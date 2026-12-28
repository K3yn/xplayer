#include <chrono>
#include "LocalFileBrowser.h"
#include "FileBrowser/BrowserCommon.h"
#include "FileBrowser/BrowserSession.h"
#include "RomfsIO.h"

#include <dirent.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdint>
#include <sys/stat.h>

extern "C" {
#include <libavformat/avformat.h>
}

namespace {

static std::string getVideoDuration(const std::string& path) {
    FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) {
        return "--:--";
    }

    AVFormatContext* format = avformat_alloc_context();
    if (!format) {
        std::fclose(file);
        return "--:--";
    }

    const int ioBufferSize = 32768;
    uint8_t* ioBuffer = static_cast<uint8_t*>(av_malloc(ioBufferSize));
    if (!ioBuffer) {
        avformat_free_context(format);
        std::fclose(file);
        return "--:--";
    }

    AVIOContext* io = avio_alloc_context(
        ioBuffer,
        ioBufferSize,
        0,
        file,
        readRomfs,
        nullptr,
        seekRomfs
    );

    if (!io) {
        av_free(ioBuffer);
        avformat_free_context(format);
        std::fclose(file);
        return "--:--";
    }

    format->pb = io;
    format->flags |= AVFMT_FLAG_CUSTOM_IO;

    auto probeStart = std::chrono::steady_clock::now();
    format->interrupt_callback.callback = [](void* opaque) -> int {
        const auto& start = *static_cast<const std::chrono::steady_clock::time_point*>(opaque);
        return std::chrono::steady_clock::now() - start > std::chrono::seconds(2);
    };
    format->interrupt_callback.opaque = &probeStart;

    AVDictionary* options = nullptr;
    av_dict_set(&options, "analyzeduration", "2000000", 0);
    av_dict_set(&options, "probesize", "500000", 0);

    const int openRet = avformat_open_input(&format, nullptr, nullptr, &options);
    av_dict_free(&options);

    int infoRet = openRet;
    if (openRet >= 0 && format) {
        infoRet = avformat_find_stream_info(format, nullptr);
    }

    int64_t durationUs = AV_NOPTS_VALUE;
    if (infoRet >= 0 && format) {
        if (format->duration != AV_NOPTS_VALUE && format->duration > 0) {
            durationUs = format->duration;
        } else {
            for (unsigned int i = 0; i < format->nb_streams; ++i) {
                AVStream* stream = format->streams[i];
                if (stream && stream->duration != AV_NOPTS_VALUE && stream->duration > 0) {
                    const int64_t streamDurationUs = av_rescale_q(
                        stream->duration,
                        stream->time_base,
                        AVRational{1, AV_TIME_BASE}
                    );
                    if (streamDurationUs > 0 && (durationUs == AV_NOPTS_VALUE || streamDurationUs > durationUs)) {
                        durationUs = streamDurationUs;
                    }
                }
            }
        }
    }

    if (format)
        avformat_close_input(&format);

    avio_context_free(&io);
    std::fclose(file);

    if (durationUs == AV_NOPTS_VALUE || durationUs <= 0)
        return "--:--";

    const int64_t totalSeconds = durationUs / AV_TIME_BASE;
    const int hours = static_cast<int>(totalSeconds / 3600);
    const int minutes = static_cast<int>((totalSeconds % 3600) / 60);
    const int seconds = static_cast<int>(totalSeconds % 60);

    char buffer[32];
    if (hours > 0)
        std::snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d", hours, minutes, seconds);
    else
        std::snprintf(buffer, sizeof(buffer), "%02d:%02d", minutes, seconds);

    return buffer;
}

static std::string getParentPath(const std::string& path) {
    std::string p = path;
    if (!p.empty() && p.back() == '/') {
        p.pop_back();
    }
    size_t lastSlash = p.find_last_of('/');
    if (lastSlash == std::string::npos || lastSlash < 4) {
        return "sdmc:/";
    }
    return p.substr(0, lastSlash + 1);
}

} // namespace

std::string getLocalStartPath() {
    std::string rootPath = browserSession().local.path;
    if (rootPath.empty())
        rootPath = "sdmc:/media";

    if (rootPath.length() > 6 && rootPath.back() == '/')
        rootPath.pop_back();

    DIR* testDir = opendir(rootPath.c_str());
    if (!testDir) {
        rootPath = "sdmc:/media";
        DIR* testDir2 = opendir(rootPath.c_str());
        if (!testDir2) {
            rootPath = "sdmc:/";
        } else {
            closedir(testDir2);
        }
    } else {
        closedir(testDir);
    }

    return rootPath;
}

void saveLocalPath(const std::string& path) {
    browserSession().local.path = path;
}

void saveLocalResume(const std::string& dirPath, const std::string& filePath) {
    BrowserSession& session = browserSession();
    session.local.path = dirPath;
    session.local.filePath = filePath;
}

const std::string& getLocalResumeFile() {
    return browserSession().local.filePath;
}

void clearLocalSavedPath() {
    BrowserSession& session = browserSession();
    session.local.path.clear();
    session.local.filePath.clear();
}

bool loadLocalDirectoryItems(
    const std::string& path,
    std::vector<FileBrowserItem>& items,
    std::map<std::string, std::string>& durationCache
) {
    items.clear();

    if (path != "sdmc:/")
        items.push_back({"..", getParentPath(path), "<DIR>", "", true, true});

    DIR* dir = opendir(path.c_str());
    if (!dir) {
        items.clear();
        return false;
    }

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        std::string name(entry->d_name);
        if (name == "." || name == "..")
            continue;

        std::string fullPath = path;
        if (!fullPath.empty() && fullPath.back() != '/')
            fullPath += "/";
        fullPath += name;

        struct stat fileInfo;
        if (stat(fullPath.c_str(), &fileInfo) != 0)
            continue;

        if (S_ISDIR(fileInfo.st_mode)) {
            items.push_back({name, fullPath, "<DIR>", "", true, false});
            continue;
        }

        if (!browser_common::isVideoFile(name))
            continue;

        const uint64_t fileSize = static_cast<uint64_t>(fileInfo.st_size);
        const std::string sizeStr = browser_common::formatSize(fileSize);

        const auto cached = durationCache.find(fullPath);
        if (cached != durationCache.end()) {
            items.push_back({name, fullPath, sizeStr, cached->second, false, false, fileSize, false});
        } else {
            // Duration is resolved on demand (Y) to keep browsing fast.
            items.push_back({name, fullPath, sizeStr, "--:--", false, false, fileSize, false});
        }
    }

    closedir(dir);
    browser_common::sortItems(items);
    return true;
}

void LocalDirectoryProvider::resolveDuration(FileBrowserItem& item) {
    item.durationStr = getVideoDuration(item.fullPath);
    durationCache_[item.fullPath] = item.durationStr;
}

LocalDirectoryProvider::LocalDirectoryProvider()
    : currentPath_(getLocalStartPath()) {
}

std::string LocalDirectoryProvider::subtitle() const {
    return "Path: " + currentPath_;
}

const char* LocalDirectoryProvider::help() const {
    return "A: Enter / Open    B: Parent / Sources    Drag: Scroll";
}

bool LocalDirectoryProvider::refresh(std::vector<FileBrowserItem>& out,
                                     std::string& error) {
    error.clear();
    if (!loadLocalDirectoryItems(currentPath_, out, durationCache_)) {
        error = "Cannot open SD folder";
        return false;
    }
    return true;
}

DirectoryProvider::EnterResult LocalDirectoryProvider::enter(
    const FileBrowserItem& item,
    std::vector<FileBrowserItem>& out,
    std::string& error
) {
    if (item.isDirectory) {
        const auto previous = currentPath_;
        currentPath_ = item.fullPath;
        if (!refresh(out, error)) {
            currentPath_ = previous;
            return EnterResult::Failed;
        }
        return EnterResult::Navigated;
    }
    return EnterResult::Selected;
}

DirectoryProvider::BackResult LocalDirectoryProvider::goBack(
    std::vector<FileBrowserItem>& out,
    std::string& error
) {
    if (currentPath_ != "sdmc:/") {
        const auto previous = currentPath_;
        currentPath_ = getParentPath(previous);
        if (!refresh(out, error)) {
            currentPath_ = previous;
            return BackResult::Failed;
        }
        saveLocalPath(currentPath_);
        return BackResult::Navigated;
    }
    return BackResult::FocusSources;
}

bool LocalDirectoryProvider::commitSelection(const FileBrowserItem& item,
                                             std::string& outPath,
                                             std::string& error) {
    error.clear();
    saveLocalResume(currentPath_, item.fullPath);
    browserSession().lastSource = 0;
    browserSession().hasLastSource = true;
    outPath = item.fullPath;
    return true;
}

bool LocalDirectoryProvider::playbackPath(const FileBrowserItem& item,
                                          std::string& outPath) const {
    outPath = item.fullPath;
    return !item.isDirectory && !outPath.empty();
}

bool LocalDirectoryProvider::restore(std::vector<FileBrowserItem>& out,
                                     std::string& error) {
    restoredSelection_ = getLocalResumeFile();
    return refresh(out, error) && !restoredSelection_.empty();
}