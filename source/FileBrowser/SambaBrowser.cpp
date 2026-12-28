#include <chrono>
#include "FileBrowser/SambaBrowser.h"
#include "FileBrowser/BrowserCommon.h"
#include "FileBrowser/BrowserSession.h"
#include "Network/SambaConfig.h"
#include "Network/SambaConnection.h"
#include "LocalFileBrowser.h"

#include <smb2/smb2.h>
#include <smb2/libsmb2.h>

#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cstdio>
#include <fcntl.h>
#include <map>
#include <string>
#include <vector>

extern "C" {
#include <libavformat/avformat.h>
}

std::string sambaParentPath(const std::string& path);

namespace {

static SambaConnection gSambaConnection;

static std::string toSharePath(const std::string& path);

// Duraciones ya leidas en esta sesion. Evita volver a abrir el mismo vídeo
// remoto cada vez que se refresca el listado.
static std::map<std::string, std::string> gSambaDurationCache;

struct SmbProbeFile {
    struct smb2_context* context = nullptr;
    struct smb2fh* file = nullptr;
    int64_t size = 0;
};

static int smbProbeRead(void* opaque, uint8_t* buffer, int bufferSize) {
    SmbProbeFile* probe = static_cast<SmbProbeFile*>(opaque);

    if (!probe || !probe->context || !probe->file || !buffer || bufferSize <= 0)
        return AVERROR(EIO);

    const uint32_t chunk = static_cast<uint32_t>(bufferSize);
    const int result = smb2_read(
        probe->context,
        probe->file,
        buffer,
        chunk
    );

    if (result > 0)
        return result;
    if (result == 0)
        return AVERROR_EOF;

    return AVERROR(EIO);
}

static int64_t smbProbeSeek(void* opaque, int64_t offset, int whence) {
    SmbProbeFile* probe = static_cast<SmbProbeFile*>(opaque);

    if (!probe || !probe->context || !probe->file)
        return AVERROR(EIO);

    whence &= ~AVSEEK_FORCE;

    if (whence == AVSEEK_SIZE)
        return probe->size;

    uint64_t currentOffset = 0;
    const int64_t result = smb2_lseek(
        probe->context,
        probe->file,
        offset,
        whence,
        &currentOffset
    );

    if (result < 0)
        return AVERROR(EIO);

    return static_cast<int64_t>(currentOffset);
}

static std::string formatSmbDuration(int64_t durationUs) {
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

static std::string readSmbVideoDuration(const std::string& sharePath,
                                        uint64_t fileSize) {
    struct smb2_context* context = gSambaConnection.getContext();
    if (!context || sharePath.empty())
        return "--:--";

    struct smb2fh* file = smb2_open(context, sharePath.c_str(), O_RDONLY);
    if (!file)
        return "--:--";

    SmbProbeFile probe;
    probe.context = context;
    probe.file = file;
    probe.size = static_cast<int64_t>(fileSize);

    const int ioBufferSize = 32768;
    uint8_t* ioBuffer = static_cast<uint8_t*>(av_malloc(ioBufferSize));
    if (!ioBuffer) {
        smb2_close(context, file);
        return "--:--";
    }

    AVIOContext* io = avio_alloc_context(
        ioBuffer,
        ioBufferSize,
        0,
        &probe,
        smbProbeRead,
        nullptr,
        smbProbeSeek
    );

    if (!io) {
        av_free(ioBuffer);
        smb2_close(context, file);
        return "--:--";
    }

    AVFormatContext* format = avformat_alloc_context();
    if (!format) {
        avio_context_free(&io);
        smb2_close(context, file);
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

    const int openResult = avformat_open_input(
        &format,
        nullptr,
        nullptr,
        &options
    );
    av_dict_free(&options);

    int infoResult = openResult;
    if (openResult >= 0 && format)
        infoResult = avformat_find_stream_info(format, nullptr);

    int64_t durationUs = AV_NOPTS_VALUE;
    if (infoResult >= 0 && format) {
        if (format->duration != AV_NOPTS_VALUE && format->duration > 0) {
            durationUs = format->duration;
        } else {
            for (unsigned int i = 0; i < format->nb_streams; ++i) {
                AVStream* stream = format->streams[i];
                if (!stream || stream->duration == AV_NOPTS_VALUE || stream->duration <= 0)
                    continue;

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

    if (format)
        avformat_close_input(&format);

    avio_context_free(&io);
    smb2_close(context, file);

    return formatSmbDuration(durationUs);
}

static std::string smbDurationCacheKey(const std::string& path,
                                       const std::string& name,
                                       uint64_t fileSize) {
    const SambaActiveServer* server = gSambaConnection.getActiveServer();
    std::string key;
    if (server) {
        key += server->name + "|" + server->username + "|" + server->domain + "|";
        key += server->host;
        key += "|";
        key += server->share;
        key += "|";
    }
    key += path;
    key += "|";
    key += name;
    key += "|";
    key += std::to_string(fileSize);
    return key;
}

static std::string getSmbVideoDuration(const std::string& path,
                                       const std::string& name,
                                       uint64_t fileSize) {
    const std::string key = smbDurationCacheKey(path, name, fileSize);
    const auto cached = gSambaDurationCache.find(key);
    if (cached != gSambaDurationCache.end())
        return cached->second;

    const std::string filePath = browser_common::joinPath(path, name);
    std::string duration = readSmbVideoDuration(toSharePath(filePath), fileSize);
    if (gSambaDurationCache.size() >= 1024)
        gSambaDurationCache.clear();
    gSambaDurationCache[key] = duration;
    return duration;
}

static std::string toSharePath(const std::string& path) {
    if (path.empty() || path == "/")
        return "";
    if (path.front() == '/')
        return path.substr(1);
    return path;
}

static bool loadRemoteDirectory(const std::string& path,
                                std::vector<FileBrowserItem>& items,
                                std::string& error) {
    items.clear();

    struct smb2_context* context = gSambaConnection.getContext();
    if (!context) {
        error = "SMB connection is not active";
        return false;
    }

    if (path != "/")
        items.push_back({"..", sambaParentPath(path), "<DIR>", "", true, true});

    const std::string sharePath = toSharePath(path);
    struct smb2dir* dir = smb2_opendir(context, sharePath.c_str());
    if (!dir) {
        const char* smbError = smb2_get_error(context);
        error = smbError ? smbError : "Unable to open remote directory";
        return false;
    }

    struct smb2dirent* entry = nullptr;
    while ((entry = smb2_readdir(context, dir)) != nullptr) {
        if (!entry->name)
            continue;
        const std::string name(entry->name);
        if (name == "." || name == "..")
            continue;

        if (entry->st.smb2_type == SMB2_TYPE_DIRECTORY) {
            items.push_back({name, browser_common::joinPath(path, name), "<DIR>", "", true, false});
        } else if (entry->st.smb2_type == SMB2_TYPE_FILE && browser_common::isVideoFile(name)) {
            const uint64_t fileSize = static_cast<uint64_t>(entry->st.smb2_size);
            const auto cached = gSambaDurationCache.find(smbDurationCacheKey(path, name, fileSize));
            const bool cachedOk = (cached != gSambaDurationCache.end());
            items.push_back({name, browser_common::joinPath(path, name),
                             browser_common::formatSize(fileSize),
                             cachedOk ? cached->second : "--:--", false, false, fileSize, false});
        }
    }

    smb2_closedir(context, dir);
    browser_common::sortItems(items);
    return true;
}

static bool reloadShares(std::vector<SambaShareInfo>& shares, std::string& error) {
    shares.clear();
    if (!gSambaConnection.enumerateShares(shares, error))
        return false;
    std::sort(shares.begin(), shares.end(), [](const SambaShareInfo& a, const SambaShareInfo& b) {
        const std::string an = browser_common::lowercase(a.name);
        const std::string bn = browser_common::lowercase(b.name);
        return an == bn ? a.name < b.name : an < bn;
    });
    return true;
}

} // namespace

SambaConnection* getSambaConnection() {
    return &gSambaConnection;
}

std::string sambaParentPath(const std::string& path) {
    if (path.empty() || path == "/")
        return "/";
    const size_t slash = path.find_last_of('/');
    if (slash == std::string::npos || slash == 0)
        return "/";
    return path.substr(0, slash);
}

std::string sambaDisplayUncPath(const SambaActiveServer& server, const std::string& path) {
    std::string result = server.host;
    if (!server.domain.empty())
        result += "\\" + server.domain;
    if (!server.share.empty())
        result += "\\" + server.share;

    std::string relativePath = path;
    while (!relativePath.empty() && relativePath.front() == '/')
        relativePath.erase(relativePath.begin());
    std::replace(relativePath.begin(), relativePath.end(), '/', '\\');

    if (!relativePath.empty())
        result += "\\" + relativePath;
    return result;
}

std::string sambaMakeUri(const SambaActiveServer& server, const std::string& path) {
    std::string uri = "smb://" + server.host + "/" + server.share;
    if (!path.empty() && path != "/") {
        if (path.front() != '/')
            uri += "/";
        uri += path;
    }
    return uri;
}

void sambaRememberVideo(const SambaActiveServer& server,
                        const std::string& dirPath,
                        const std::string& filePath) {
    SambaResumeInfo& resume = browserSession().samba;
    resume.valid = true;
    resume.serverName = server.name;
    resume.host = server.host;
    resume.shareName = server.share;
    resume.path = dirPath.empty() ? "/" : dirPath;
    resume.filePath = filePath;
}

bool sambaConnectAndListShares(size_t serverIndex,
                               std::vector<SambaShareInfo>& outShares,
                               std::vector<FileBrowserItem>& outShareRows,
                               std::string& outError) {
    outShares.clear();
    outShareRows.clear();
    outError.clear();

    const auto& servers = gSambaConnection.getServers();
    if (serverIndex >= servers.size()) {
        outError = "Invalid SMB server index";
        return false;
    }

    gSambaConnection.disconnect();
    if (!gSambaConnection.connectServer(serverIndex, outError)) {
        return false;
    }

    if (!reloadShares(outShares, outError)) {
        if (outError.empty())
            outError = "Unable to enumerate SMB shares";
        gSambaConnection.disconnect();
        return false;
    }

    browserSession().samba.activeServerIndex = serverIndex;
    outShareRows.reserve(outShares.size());
    for (const auto& share : outShares) {
        outShareRows.push_back({share.name, "", "<DIR>", "", true, false});
    }
    return true;
}

bool sambaConnectShareAndListRoot(const std::string& shareName,
                                  std::vector<FileBrowserItem>& outItems,
                                  std::string& outError) {
    outItems.clear();
    outError.clear();
    if (!gSambaConnection.connectShare(shareName, outError)) {
        return false;
    }
    return loadRemoteDirectory("/", outItems, outError);
}

bool sambaListDirectory(const std::string& path,
                        std::vector<FileBrowserItem>& outItems,
                        std::string& outError) {
    return loadRemoteDirectory(path, outItems, outError);
}

bool sambaBackToSharesFromFiles(std::vector<SambaShareInfo>& outShares,
                                std::vector<FileBrowserItem>& outShareRows,
                                std::string& outError) {
    outShares.clear();
    outShareRows.clear();
    outError.clear();

    gSambaConnection.disconnect();
    if (gSambaConnection.connectServer(browserSession().samba.activeServerIndex, outError) &&
        reloadShares(outShares, outError)) {
        outShareRows.reserve(outShares.size());
        for (const auto& share : outShares) {
            outShareRows.push_back({share.name, "", "<DIR>", "", true, false});
        }
        return true;
    }

    if (outError.empty())
        outError = "Unable to reconnect to SMB server";
    gSambaConnection.disconnect();
    return false;
}

void sambaDisconnect() {
    gSambaConnection.disconnect();
}

static const char* kAddSambaServerPath = "xplayer://add-samba-server";

SambaDirectoryProvider::SambaDirectoryProvider() = default;

bool SambaDirectoryProvider::ensureServersLoaded() {
    if (serversLoaded_)
        return true;
    std::string error;
    const bool ok = getSambaConnection()->loadServers(error);
    serversLoaded_ = ok;
    if (!ok)
        actionError_ = error;
    return ok;
}

std::vector<FileBrowserItem> SambaDirectoryProvider::buildServerRows() {
    std::vector<FileBrowserItem> rows;
    for (const SambaServerConfig& server : getSambaConnection()->getServers()) {
        const std::string displayName = server.name.empty() ? server.host : server.name;
        rows.push_back({displayName, server.host, "", server.username, false, false});
    }
    rows.push_back({"ADD SERVER", kAddSambaServerPath, "", "", false, false});
    return rows;
}

void SambaDirectoryProvider::buildShareRows() {
    shareRows_.clear();
    shareRows_.reserve(shares_.size());
    for (const SambaShareInfo& share : shares_)
        shareRows_.push_back({share.name, "", "<DIR>", "", true, false});
}

std::string SambaDirectoryProvider::subtitle() const {
    const SambaActiveServer* active = getSambaConnection()->getActiveServer();
    if (level_ == Level::Servers)
        return "SMB servers - select or add a new server";
    if (level_ == Level::Shares)
        return active ? sambaDisplayUncPath(*active, "") : "Shared folders";
    if (active)
        return sambaDisplayUncPath(*active, currentPath_);
    return "Share: " + currentPath_;
}

const char* SambaDirectoryProvider::help() const {
    if (level_ == Level::Servers)
        return "A: Connect/Add    Y: Edit    X: Delete server";
    if (level_ == Level::Shares)
        return "A / Double tap: Open share    B: Servers    Drag: Scroll";
    return "A / Double tap: Open / Play    B: Parent / Shares    Drag: Scroll";
}

void SambaDirectoryProvider::resolveDuration(FileBrowserItem& item) {
    item.durationStr = getSmbVideoDuration(currentPath_, item.name, item.fileSize);
}

bool SambaDirectoryProvider::refresh(std::vector<FileBrowserItem>& out,
                                     std::string& error) {
    error.clear();

    if (level_ == Level::Servers) {
        ensureServersLoaded();
        out = buildServerRows();
        error = actionError_;
        return true;
    }

    if (level_ == Level::Shares) {
        out = shareRows_;
        return true;
    }

    return sambaListDirectory(currentPath_, out, error);
}

DirectoryProvider::EnterResult SambaDirectoryProvider::enter(
    const FileBrowserItem& item,
    std::vector<FileBrowserItem>& out,
    std::string& error
) {
    error.clear();

    if (level_ == Level::Servers) {
        if (isAddItem(item)) {
            addItem();
            return EnterResult::Handled;
        }

        const auto& servers = getSambaConnection()->getServers();
        const size_t serverIndex = getSambaConnection()->findServer(item.name, item.fullPath);
        if (serverIndex >= servers.size()) {
            error = "Invalid SMB server";
            return EnterResult::Failed;
        }

        if (!sambaConnectAndListShares(serverIndex, shares_, shareRows_, error))
            return EnterResult::Failed;

        level_ = Level::Shares;
        currentPath_ = "/";
        out = shareRows_;
        return EnterResult::Navigated;
    }

    if (level_ == Level::Shares) {
        size_t shareIndex = shares_.size();
        for (size_t i = 0; i < shares_.size(); ++i) {
            if (shares_[i].name == item.name) {
                shareIndex = i;
                break;
            }
        }
        if (shareIndex >= shares_.size()) {
            error = "Invalid SMB share";
            return EnterResult::Failed;
        }

        if (!sambaConnectShareAndListRoot(shares_[shareIndex].name, out, error))
            return EnterResult::Failed;

        level_ = Level::Files;
        currentPath_ = "/";
        return EnterResult::Navigated;
    }

    if (item.isDirectory) {
        if (!sambaListDirectory(item.fullPath, out, error))
            return EnterResult::Failed;
        currentPath_ = item.fullPath;
        return EnterResult::Navigated;
    }

    return EnterResult::Selected;
}

DirectoryProvider::BackResult SambaDirectoryProvider::goBack(
    std::vector<FileBrowserItem>& out,
    std::string& error
) {
    error.clear();

    if (level_ == Level::Servers)
        return BackResult::FocusSources;

    if (level_ == Level::Shares) {
        sambaDisconnect();
        level_ = Level::Servers;
        currentPath_ = "/";
        out = buildServerRows();
        return BackResult::Navigated;
    }

    if (currentPath_ != "/") {
        const std::string parent = sambaParentPath(currentPath_);
        if (!sambaListDirectory(parent, out, error))
            return BackResult::Failed;
        currentPath_ = parent;
        return BackResult::Navigated;
    }

    if (sambaBackToSharesFromFiles(shares_, shareRows_, error)) {
        level_ = Level::Shares;
    } else {
        level_ = Level::Servers;
        out = buildServerRows();
    }
    currentPath_ = "/";
    if (level_ == Level::Shares)
        out = shareRows_;
    return BackResult::Navigated;
}

void SambaDirectoryProvider::onEnter() {
    actionError_.clear();
}

void SambaDirectoryProvider::onLeave() {
    sambaDisconnect();
    level_ = Level::Servers;
    currentPath_ = "/";
    pendingDelete_ = -1;
    actionError_.clear();
}

bool SambaDirectoryProvider::commitSelection(const FileBrowserItem& item,
                                             std::string& outPath,
                                             std::string& error) {
    error.clear();
    const SambaActiveServer* active = getSambaConnection()->getActiveServer();
    if (!active) {
        error = "SMB connection is not active";
        return false;
    }

    outPath = sambaMakeUri(*active, item.fullPath);
    sambaRememberVideo(*active, currentPath_, item.fullPath);
    browserSession().lastSource = 1;
    browserSession().hasLastSource = true;
    return true;
}

bool SambaDirectoryProvider::playbackPath(const FileBrowserItem& item,
                                          std::string& outPath) const {
    const SambaActiveServer* active = getSambaConnection()->getActiveServer();
    if (!active || item.isDirectory)
        return false;
    outPath = sambaMakeUri(*active, item.fullPath);
    return !outPath.empty();
}

bool SambaDirectoryProvider::restore(std::vector<FileBrowserItem>& out,
                                     std::string& error) {
    restoredSelection_.clear();
    SambaResumeInfo& resume = browserSession().samba;
    if (!resume.valid)
        return false;

    if (!ensureServersLoaded())
        return false;
    const auto& servers = getSambaConnection()->getServers();
    const size_t serverIndex = getSambaConnection()->findServer(resume.serverName, resume.host);
    const bool found = serverIndex < servers.size();
    const auto* active = getSambaConnection()->getActiveServer();
    // Reuse the browser connection, separate from libmpv's playback context.
    if (found && active && active->name == resume.serverName && active->host == resume.host &&
        active->share == resume.shareName && active->username == servers[serverIndex].username &&
        active->domain == servers[serverIndex].domain &&
        sambaListDirectory(resume.path, out, error)) {
        resume.activeServerIndex = serverIndex;
        level_ = Level::Files;
        currentPath_ = resume.path;
        restoredSelection_ = resume.filePath;
        resume.valid = false;
        return true;
    }

    if (found && sambaConnectAndListShares(serverIndex, shares_, shareRows_, error)) {
        level_ = Level::Shares;
        currentPath_ = "/";

        size_t shareIndex = shares_.size();
        for (size_t i = 0; i < shares_.size(); ++i) {
            if (shares_[i].name == resume.shareName) {
                shareIndex = i;
                break;
            }
        }

        if (shareIndex < shares_.size() &&
            sambaConnectShareAndListRoot(shares_[shareIndex].name, dirItems_, error)) {
            level_ = Level::Files;
            if (!resume.path.empty() && resume.path != "/" &&
                sambaListDirectory(resume.path, dirItems_, error)) {
                currentPath_ = resume.path;
            } else {
                currentPath_ = "/";
            }
            restoredSelection_ = resume.filePath;
            out = dirItems_;
        } else {
            out = shareRows_;
        }
    } else {
        out = buildServerRows();
    }

    resume.valid = false;
    return !restoredSelection_.empty();
}

bool SambaDirectoryProvider::isServerItem(int index) const {
    if (level_ != Level::Servers || index < 0)
        return false;
    return static_cast<size_t>(index) < getSambaConnection()->getServers().size();
}

bool SambaDirectoryProvider::isAddItem(const FileBrowserItem& item) const {
    return item.fullPath == kAddSambaServerPath;
}

void SambaDirectoryProvider::addItem() {
    if (!ensureServersLoaded())
        return;

    SambaServerConfig candidate;
    if (!promptSambaServerConfig(nullptr, candidate))
        return;

    std::string error;
    if (!getSambaConnection()->addServer(candidate, error)) {
        actionError_ = error.empty() ? "Unable to save SMB server" : error;
    } else {
        actionError_.clear();
    }
}

void SambaDirectoryProvider::editItem(int index) {
    if (!ensureServersLoaded())
        return;

    SambaConnection* samba = getSambaConnection();
    const auto& servers = samba->getServers();
    if (index < 0 || static_cast<size_t>(index) >= servers.size())
        return;

    SambaServerConfig candidate;
    if (!promptSambaServerConfig(&servers[static_cast<size_t>(index)], candidate))
        return;

    std::string error;
    if (!samba->updateServer(static_cast<size_t>(index), candidate, error)) {
        actionError_ = error.empty() ? "Unable to update SMB server" : error;
    } else {
        actionError_.clear();
    }
}

void SambaDirectoryProvider::requestDelete(int index) {
    pendingDelete_ = index;
    actionError_.clear();
}

void SambaDirectoryProvider::cancelDelete() {
    pendingDelete_ = -1;
}

std::string SambaDirectoryProvider::pendingDeleteName() const {
    if (pendingDelete_ < 0)
        return std::string();

    const auto& servers = getSambaConnection()->getServers();
    if (static_cast<size_t>(pendingDelete_) >= servers.size())
        return std::string();

    const SambaServerConfig& target =
        servers[static_cast<size_t>(pendingDelete_)];
    return target.name.empty() ? target.host : target.name;
}

bool SambaDirectoryProvider::confirmDelete() {
    if (pendingDelete_ < 0)
        return false;

    SambaConnection* samba = getSambaConnection();
    const auto& servers = samba->getServers();
    if (static_cast<size_t>(pendingDelete_) >= servers.size()) {
        pendingDelete_ = -1;
        return false;
    }

    const SambaActiveServer* active = samba->getActiveServer();
    const SambaServerConfig& target = servers[static_cast<size_t>(pendingDelete_)];
    if (active && active->host == target.host && active->username == target.username)
        sambaDisconnect();

    std::string error;
    const bool ok = samba->removeServer(static_cast<size_t>(pendingDelete_), error);
    pendingDelete_ = -1;
    if (!ok) {
        actionError_ = error.empty() ? "Unable to delete SMB server" : error;
        return false;
    }

    actionError_.clear();
    return true;
}