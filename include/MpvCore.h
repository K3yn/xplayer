
#pragma once

#include <stddef.h>

extern "C" {
#include <mpv/client.h>
}

struct DebugInfo;

struct MpvConfig {
    const char* demuxerMaxBytes;
    const char* demuxerReadahead;
    const char* decoderThreads;
    const char* framedrop;
    const char* demuxerMaxBackBytes;
    const char* videoSync;
    const char* hwdec;
    const char* cache;
};

MpvConfig getMpvConfig(bool appletMode);

void copyDebugString(char* destination,
                     size_t destinationSize,
                     const char* source);

void setMpvDebugError(DebugInfo& debug, const char* message);

void setMpvDebugErrorCode(DebugInfo& debug, int error);

void initializeMpvDebugInfo(DebugInfo& debug,
                             bool appletMode,
                             const MpvConfig& config);

void updateMpvDebugInfo(mpv_handle* mpv, DebugInfo& debug);

void logMpvVideoInfo(mpv_handle* mpv, bool appletMode);
