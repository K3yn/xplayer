#include <chrono>
#include "FileBrowser/UsbBrowser.h"
#include "FileBrowser/BrowserCommon.h"
#include "FileBrowser/BrowserSession.h"
#include "LocalFileBrowser.h"
#include "InterfaceConfig.h"
#include "RomfsIO.h"

#include <usbhsfs.h>

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

extern "C" {
#include <libavformat/avformat.h>
}

std::string usbParentPath(const std::string& path, const std::string& rootPath);

namespace {

static std::map<std::string, std::string> gUsbDurationCache;

static std::string getUsbVideoDuration(const std::string& path) {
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
                    if (streamDurationUs > 0 &&
                        (durationUs == AV_NOPTS_VALUE || streamDurationUs > durationUs)) {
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

static bool ensureUsbFsInitialized() {
    if (browserSession().usbFsInitialized)
        return true;
    if (R_FAILED(usbHsFsInitialize(0)))
        return false;
    browserSession().usbFsInitialized = true;
    return true;
}

static std::vector<UsbHsFsDevice> listMountedDevices() {
    std::vector<UsbHsFsDevice> devices;

    const u32 count = usbHsFsGetMountedDeviceCount();
    if (count == 0)
        return devices;

    devices.resize(count);
    const u32 written = usbHsFsListMountedDevices(devices.data(), count);
    devices.resize(written);

    std::sort(devices.begin(), devices.end(),
              [](const UsbHsFsDevice& a, const UsbHsFsDevice& b) {
                  return browser_common::lowercase(a.name) <
                         browser_common::lowercase(b.name);
              });

    return devices;
}

static std::string deviceTitle(const UsbHsFsDevice& device) {
    std::string product = device.product_name;
    if (product.empty())
        product = device.manufacturer;
    if (product.empty())
        product = "USB DRIVE";

    const int preset = getSavedInterfaceFontSizePreset();
    if (preset == InterfaceFontSizeLarge && product.size() > 18) {
        product = product.substr(0, 15) + "...";
    }

    return std::string(device.name) + "  -  " + product;
}

static bool loadUsbDirectory(const std::string& path,
                             const std::string& rootPath,
                             std::vector<FileBrowserItem>& items,
                             std::string& error) {
    items.clear();

    if (path != rootPath)
        items.push_back({"..", usbParentPath(path, rootPath), "<DIR>", "", true, true});

    DIR* dir = opendir(path.c_str());
    if (!dir) {
        error = "Unable to open USB folder";
        return false;
    }

    struct dirent* entry = nullptr;
    while ((entry = readdir(dir)) != nullptr) {
        if (entry->d_name[0] == '\0')
            continue;

        const std::string name(entry->d_name);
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
            items.push_back({name, fullPath + "/", "<DIR>", "", true, false});
            continue;
        }

        if (!browser_common::isVideoFile(name))
            continue;

        const uint64_t fileSize = static_cast<uint64_t>(fileInfo.st_size);
        const std::string sizeStr = browser_common::formatSize(fileSize);
        const auto cached = gUsbDurationCache.find(fullPath);
        const bool pending = cached == gUsbDurationCache.end();

        FileBrowserItem videoItem{
            name,
            fullPath,
            sizeStr,
            pending ? "--:--" : cached->second,
            false,
            false
        };
        videoItem.fileSize = fileSize;
        videoItem.durationPending = pending;
        items.push_back(std::move(videoItem));
    }

    closedir(dir);
    browser_common::sortItems(items);
    return true;
}

} // namespace

bool isUsbPathConnected(const std::string& path) {
    if (path.rfind("ums", 0) != 0)
        return true;

    if (!browserSession().usbFsInitialized)
        return false;

    UsbHsFsDevice device{};
    return usbHsFsGetDeviceByPath(path.c_str(), &device);
}

void notifyUsbDriveDisconnected() {
    BrowserSession& session = browserSession();
    session.usbDisconnectedNotice = true;
    session.usb.valid = false;
    session.lastSource = 2;
    session.hasLastSource = true;
}

bool usbConsumeDisconnectedNotice() {
    BrowserSession& session = browserSession();
    const bool hadNotice = session.usbDisconnectedNotice;
    session.usbDisconnectedNotice = false;
    return hadNotice;
}

std::string usbRootPathFor(const std::string& mountName) {
    if (mountName.empty())
        return "/";
    if (mountName.back() == '/')
        return mountName;
    return mountName + "/";
}

std::string usbParentPath(const std::string& path, const std::string& rootPath) {
    std::string trimmed = path;
    while (trimmed.size() > rootPath.size() && trimmed.back() == '/')
        trimmed.pop_back();

    if (trimmed == rootPath || trimmed.size() <= rootPath.size())
        return rootPath;

    const size_t slash = trimmed.find_last_of('/');
    if (slash == std::string::npos)
        return rootPath;

    std::string parent = trimmed.substr(0, slash + 1);
    if (parent.size() < rootPath.size())
        return rootPath;
    return parent;
}

bool usbListMountedMounts(std::vector<std::string>& outMounts, std::string& outError) {
    outMounts.clear();
    outError.clear();
    if (!ensureUsbFsInitialized()) {
        outError = "USB service is unavailable";
        return false;
    }
    const std::vector<UsbHsFsDevice> devices = listMountedDevices();
    outMounts.reserve(devices.size());
    for (const auto& device : devices) {
        outMounts.push_back(device.name);
    }
    return true;
}

bool usbListDirectory(const std::string& path,
                      const std::string& rootPath,
                      std::vector<FileBrowserItem>& outItems,
                      std::string& outError) {
    return loadUsbDirectory(path, rootPath, outItems, outError);
}

void usbRememberVideo(const std::string& mountName,
                      const std::string& dirPath,
                      const std::string& filePath) {
    UsbResumeInfo& resume = browserSession().usb;
    resume.valid = true;
    resume.mountName = mountName;
    resume.path = dirPath;
    resume.filePath = filePath;
}

bool loadUsbDevicePreviewItems(std::vector<FileBrowserItem>& items,
                               std::string& error) {
    items.clear();
    error.clear();

    if (!ensureUsbFsInitialized()) {
        error = "USB service is unavailable";
        return false;
    }

    const std::vector<UsbHsFsDevice> devices = listMountedDevices();
    for (const UsbHsFsDevice& device : devices) {
        items.push_back({deviceTitle(device), device.name,
                         browser_common::formatSize(device.capacity),
                         LIBUSBHSFS_FS_TYPE_STR(device.fs_type),
                         false, false});
    }

    if (items.empty())
        error = "No USB drives detected";
    return true;
}

UsbDirectoryProvider::UsbDirectoryProvider() = default;

std::string UsbDirectoryProvider::subtitle() const {
    if (level_ == Level::Devices)
        return "USB drives - select one, press A to browse";
    return currentMount_ + "  -  " + currentPath_;
}

const char* UsbDirectoryProvider::help() const {
    if (level_ == Level::Devices)
        return "A / Double tap: Open drive    B: Sources";
    return "A / Double tap: Open / Play    B: Parent / Drives    Drag: Scroll";
}

bool UsbDirectoryProvider::openDevice(const std::string& mountName,
                                      std::vector<FileBrowserItem>& out,
                                      std::string& error) {
    const std::string root = usbRootPathFor(mountName);
    if (!usbListDirectory(root, root, out, error))
        return false;

    currentMount_ = mountName;
    rootPath_ = root;
    currentPath_ = root;
    level_ = Level::Files;
    notice_.clear();
    return true;
}

bool UsbDirectoryProvider::refresh(std::vector<FileBrowserItem>& out,
                                   std::string& error) {
    error.clear();

    if (level_ == Level::Devices) {
        bool ok = loadUsbDevicePreviewItems(out, error);
        mounts_.clear();
        for (const FileBrowserItem& item : out)
            mounts_.push_back(item.fullPath);
        if (!notice_.empty())
            error = notice_;
        return ok;
    }

    return usbListDirectory(currentPath_, rootPath_, out, error);
}

DirectoryProvider::EnterResult UsbDirectoryProvider::enter(
    const FileBrowserItem& item,
    std::vector<FileBrowserItem>& out,
    std::string& error
) {
    error.clear();

    if (level_ == Level::Devices) {
        if (std::find(mounts_.begin(), mounts_.end(), item.fullPath) == mounts_.end()) {
            error = "USB drive is no longer available";
            return EnterResult::Failed;
        }
        if (!openDevice(item.fullPath, out, error))
            return EnterResult::Failed;
        return EnterResult::Navigated;
    }

    if (item.isDirectory) {
        if (!usbListDirectory(item.fullPath, rootPath_, out, error))
            return EnterResult::Failed;
        currentPath_ = item.fullPath;
        return EnterResult::Navigated;
    }

    return EnterResult::Selected;
}

DirectoryProvider::BackResult UsbDirectoryProvider::goBack(
    std::vector<FileBrowserItem>& out,
    std::string& error
) {
    error.clear();

    if (level_ == Level::Devices)
        return BackResult::FocusSources;

    if (currentPath_ != rootPath_) {
        const std::string parent = usbParentPath(currentPath_, rootPath_);
        if (!usbListDirectory(parent, rootPath_, out, error))
            return BackResult::Failed;
        currentPath_ = parent;
        return BackResult::Navigated;
    }

    level_ = Level::Devices;
    currentMount_.clear();
    rootPath_.clear();
    currentPath_.clear();
    out.clear();
    return BackResult::Navigated;
}

void UsbDirectoryProvider::onEnter() {
    if (usbConsumeDisconnectedNotice()) {
        notice_ = "USB drive disconnected";
        level_ = Level::Devices;
        currentMount_.clear();
        rootPath_.clear();
        currentPath_.clear();
    }
}

bool UsbDirectoryProvider::checkConnection(std::vector<FileBrowserItem>& out,
                                           std::string& error) {
    if (level_ != Level::Files || currentMount_.empty())
        return true;

    std::vector<std::string> mounted;
    std::string mountsError;
    usbListMountedMounts(mounted, mountsError);
    if (std::find(mounted.begin(), mounted.end(), currentMount_) != mounted.end())
        return true;

    notice_ = "USB drive disconnected";
    level_ = Level::Devices;
    currentMount_.clear();
    rootPath_.clear();
    currentPath_.clear();
    out.clear();
    refresh(out, error);
    return false;
}

bool UsbDirectoryProvider::commitSelection(const FileBrowserItem& item,
                                           std::string& outPath,
                                           std::string& error) {
    error.clear();
    outPath = item.fullPath;
    usbRememberVideo(currentMount_, currentPath_, item.fullPath);
    browserSession().lastSource = 2;
    browserSession().hasLastSource = true;
    return true;
}

bool UsbDirectoryProvider::playbackPath(const FileBrowserItem& item,
                                        std::string& outPath) const {
    outPath = item.fullPath;
    return !item.isDirectory && !outPath.empty();
}

bool UsbDirectoryProvider::restore(std::vector<FileBrowserItem>& out,
                                   std::string& error) {
    restoredSelection_.clear();
    UsbResumeInfo& resume = browserSession().usb;
    if (!resume.valid || resume.mountName.empty())
        return false;

    std::vector<FileBrowserItem> devices;
    if (loadUsbDevicePreviewItems(devices, error)) {
        for (const FileBrowserItem& item : devices)
            mounts_.push_back(item.fullPath);

        if (std::find(mounts_.begin(), mounts_.end(), resume.mountName) != mounts_.end() &&
            openDevice(resume.mountName, out, error)) {
            const std::string target = resume.path.empty() ? rootPath_ : resume.path;
            if (target != rootPath_ &&
                usbListDirectory(target, rootPath_, out, error)) {
                currentPath_ = target;
            }
            restoredSelection_ = resume.filePath;
        }
    }

    resume.valid = false;
    return !restoredSelection_.empty();
}

void UsbDirectoryProvider::resolveDuration(FileBrowserItem& item) {
    if (level_ != Level::Files || item.isDirectory || item.isParentLink || item.fullPath.empty())
        return;

    item.durationStr = getUsbVideoDuration(item.fullPath);
    if (gUsbDurationCache.size() >= 1024)
        gUsbDurationCache.clear();
    gUsbDurationCache[item.fullPath] = item.durationStr;
}

void shutdownUsbBrowser() {
    BrowserSession& session = browserSession();
    if (session.usbFsInitialized) {
        usbHsFsExit();
        session.usbFsInitialized = false;
    }
}