#include "RomfsIO.h"
#include <errno.h>

extern "C" {
#include <libavformat/avformat.h>
}

int readRomfs(void* opaque, uint8_t* buffer, int bufferSize) {
    FILE* file = (FILE*)opaque;
    size_t bytes = fread(buffer, 1, bufferSize, file);

    if (bytes > 0)
        return (int)bytes;

    if (feof(file))
        return AVERROR_EOF;

    return AVERROR(errno ? errno : EIO);
}

int64_t seekRomfs(void* opaque, int64_t offset, int whence) {
    FILE* file = (FILE*)opaque;
    whence &= ~AVSEEK_FORCE;

    if (whence == AVSEEK_SIZE) {
        off_t current = ftello(file);
        if (current < 0) return AVERROR(EIO);
        if (fseeko(file, 0, SEEK_END) != 0) return AVERROR(EIO);
        off_t size = ftello(file);
        if (fseeko(file, current, SEEK_SET) != 0) return AVERROR(EIO);
        if (size < 0) return AVERROR(EIO);
        return (int64_t)size;
    }

    if (fseeko(file, (off_t)offset, whence) != 0)
        return AVERROR(EIO);

    off_t position = ftello(file);
    if (position < 0) return AVERROR(EIO);

    return (int64_t)position;
}