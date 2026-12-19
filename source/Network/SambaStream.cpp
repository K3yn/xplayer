
#include "Network/SambaStream.h"
#include "FileBrowser/SambaBrowser.h"
#include "Network/SambaConnection.h"

#include <smb2/smb2.h>
#include <smb2/libsmb2.h>

#include <atomic>
#include <cctype>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <string>

extern "C" {
#include <mpv/client.h>
#include <mpv/stream_cb.h>
}

namespace {

struct SambaStream {
    struct smb2_context* context = nullptr;
    struct smb2fh* file = nullptr;
    std::atomic<bool> cancelled{false};
    std::mutex operationMutex;
};

// libmpv can call this on another thread. Only the reader owns the SMB context.
void streamCancel(void* cookie) {
    if (auto* stream = static_cast<SambaStream*>(cookie))
        stream->cancelled.store(true);
}

int64_t streamRead(void* cookie, char* buffer, uint64_t size) {
    SambaStream* stream = static_cast<SambaStream*>(cookie);

    if (!stream)
        return -1;

    std::lock_guard<std::mutex> operationLock(stream->operationMutex);

    if (stream->cancelled.load() || !stream->context || !stream->file || !buffer)
        return -1;

    const uint32_t chunk = size > 0xFFFFFFFFULL
                               ? 0xFFFFFFFFu
                               : static_cast<uint32_t>(size);

    const int result = smb2_read(
        stream->context,
        stream->file,
        reinterpret_cast<uint8_t*>(buffer),
        chunk
    );

    if (result < 0 || stream->cancelled.load())
        return -1;

    return result;
}

int64_t streamSeek(void* cookie, int64_t offset) {
    SambaStream* stream = static_cast<SambaStream*>(cookie);

    if (!stream)
        return MPV_ERROR_UNSUPPORTED;

    std::lock_guard<std::mutex> operationLock(stream->operationMutex);

    if (stream->cancelled.load() || !stream->context || !stream->file || offset < 0)
        return MPV_ERROR_UNSUPPORTED;

    uint64_t currentOffset = 0;

    const int64_t result = smb2_lseek(
        stream->context,
        stream->file,
        offset,
        SEEK_SET,
        &currentOffset
    );

    if (result < 0 || stream->cancelled.load())
        return MPV_ERROR_UNSUPPORTED;

    return result;
}

int64_t streamSize(void* cookie) {
    SambaStream* stream = static_cast<SambaStream*>(cookie);

    if (!stream)
        return MPV_ERROR_UNSUPPORTED;

    std::lock_guard<std::mutex> operationLock(stream->operationMutex);

    if (stream->cancelled.load() || !stream->context || !stream->file)
        return MPV_ERROR_UNSUPPORTED;

    struct smb2_stat_64 info{};

    if (smb2_fstat(stream->context, stream->file, &info) < 0)
        return MPV_ERROR_UNSUPPORTED;

    return static_cast<int64_t>(info.smb2_size);
}

void streamClose(void* cookie) {
    SambaStream* stream = static_cast<SambaStream*>(cookie);

    if (!stream)
        return;

    stream->cancelled.store(true);
    std::lock_guard<std::mutex> operationLock(stream->operationMutex);

    if (stream->context && stream->file) {
        smb2_close(stream->context, stream->file);
        stream->file = nullptr;
    }

    if (stream->context) {
        smb2_disconnect_share(stream->context);
        smb2_destroy_context(stream->context);
        stream->context = nullptr;
    }

    delete stream;
}

bool equalsIgnoreCase(const std::string& left, const std::string& right) {
    if (left.size() != right.size())
        return false;

    for (size_t i = 0; i < left.size(); ++i) {
        const unsigned char a = static_cast<unsigned char>(left[i]);
        const unsigned char b = static_cast<unsigned char>(right[i]);

        if (std::tolower(a) != std::tolower(b))
            return false;
    }

    return true;
}

// Recibe "smb://host/share/ruta" y abre "ruta" como ruta relativa
// a la raiz del recurso compartido que ya tiene conectado libsmb2.
int openSambaStream(void* /*userData*/, char* uri,
                    mpv_stream_cb_info* info) {
    if (!uri || !info)
        return MPV_ERROR_LOADING_FAILED;

    SambaConnection* connection = getSambaConnection();

    if (!connection)
        return MPV_ERROR_LOADING_FAILED;

    const SambaActiveServer* server = connection->getActiveServer();

    if (!server)
        return MPV_ERROR_LOADING_FAILED;

    const std::string url(uri);
    const std::string prefix = "smb://";

    if (url.compare(0, prefix.size(), prefix) != 0)
        return MPV_ERROR_LOADING_FAILED;

    const std::string rest = url.substr(prefix.size());

    const size_t hostEnd = rest.find('/');
    if (hostEnd == std::string::npos)
        return MPV_ERROR_LOADING_FAILED;

    const size_t shareEnd = rest.find('/', hostEnd + 1);
    if (shareEnd == std::string::npos)
        return MPV_ERROR_LOADING_FAILED;

    const std::string host = rest.substr(0, hostEnd);
    const std::string share = rest.substr(
        hostEnd + 1,
        shareEnd - hostEnd - 1
    );
    const std::string path = rest.substr(shareEnd + 1);

    if (!equalsIgnoreCase(host, server->host) ||
        !equalsIgnoreCase(share, server->share) ||
        path.empty()) {
        return MPV_ERROR_LOADING_FAILED;
    }

    std::string error;
    struct smb2_context* playbackContext =
        connection->createPlaybackContext(error);

    if (!playbackContext)
        return MPV_ERROR_LOADING_FAILED;

    struct smb2fh* file =
        smb2_open(playbackContext, path.c_str(), O_RDONLY);

    if (!file) {
        smb2_disconnect_share(playbackContext);
        smb2_destroy_context(playbackContext);
        return MPV_ERROR_LOADING_FAILED;
    }

    SambaStream* stream = new SambaStream();
    stream->context = playbackContext;
    stream->file = file;

    std::memset(info, 0, sizeof(*info));

    info->cookie = stream;
    info->read_fn = streamRead;
    info->seek_fn = streamSeek;
    info->size_fn = streamSize;
    info->close_fn = streamClose;
    info->cancel_fn = streamCancel;

    return 0;
}

} // namespace

void registerSambaStream(struct mpv_handle* mpv) {
    if (!mpv)
        return;

    mpv_stream_cb_add_ro(mpv, "smb", nullptr, openSambaStream);
}
