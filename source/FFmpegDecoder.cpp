#include "FFmpegDecoder.h"
#include "RomfsIO.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
#include <libavutil/imgutils.h>
#include <libavutil/channel_layout.h>
#include <libavutil/dict.h>
}

bool checkVideoFile(DebugInfo& debug, const std::string& path) {
    FILE* file = fopen(path.c_str(), "rb");
    if (!file) {
        setError(debug, "VIDEO NOT FOUND ON SD CARD");
        return false;
    }
    if (fseeko(file, 0, SEEK_END) == 0) {
        debug.fileSize = (int64_t)ftello(file);
    }
    fclose(file);
    if (debug.fileSize <= 0) {
        setError(debug, "VIDEO FILE EMPTY");
        return false;
    }
    return true;
}

static MediaTrack buildMediaTrack(AVStream* stream, int streamIndex) {
    MediaTrack track;
    track.streamIndex = streamIndex;
    if (!stream || !stream->codecpar) return track;

    const AVDictionaryEntry* entry = av_dict_get(stream->metadata, "language", nullptr, 0);
    if (entry && entry->value) track.language = entry->value;

    entry = av_dict_get(stream->metadata, "title", nullptr, 0);
    if (entry && entry->value) track.title = entry->value;

    track.codec = avcodec_get_name(stream->codecpar->codec_id);
    return track;
}

void detectMediaTracks(PlayerResources& p) {
    p.audioTracks.clear();
    p.subtitleTracks.clear();
    p.audioIndex = -1;
    p.selectedAudioTrack = -1;
    p.selectedSubtitleTrack = -1;

    if (!p.format) return;

    for (unsigned int i = 0; i < p.format->nb_streams; ++i) {
        AVStream* stream = p.format->streams[i];
        if (!stream || !stream->codecpar) continue;

        if (stream->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
            p.audioTracks.push_back(buildMediaTrack(stream, (int)i));
        } else if (stream->codecpar->codec_type == AVMEDIA_TYPE_SUBTITLE) {
            p.subtitleTracks.push_back(buildMediaTrack(stream, (int)i));
        }
    }

    if (!p.audioTracks.empty()) {
        p.audioIndex = p.audioTracks[0].streamIndex;
        p.selectedAudioTrack = p.audioIndex;
    }
}

bool createAudioTrackDecoder(PlayerResources& p, int streamIndex,
                             AVCodecContext** decoderOut, SwrContext** swrOut,
                             DebugInfo& debug) {
    *decoderOut = nullptr;
    *swrOut = nullptr;

    if (!p.format || streamIndex < 0 || streamIndex >= (int)p.format->nb_streams) {
        setError(debug, "INVALID AUDIO STREAM");
        return false;
    }

    AVStream* stream = p.format->streams[streamIndex];
    if (!stream || !stream->codecpar || stream->codecpar->codec_type != AVMEDIA_TYPE_AUDIO) {
        setError(debug, "SELECTED STREAM IS NOT AUDIO");
        return false;
    }

    const AVCodec* codec = avcodec_find_decoder(stream->codecpar->codec_id);
    if (!codec) {
        setError(debug, "AUDIO CODEC NOT AVAILABLE");
        return false;
    }

    AVCodecContext* newDecoder = avcodec_alloc_context3(codec);
    if (!newDecoder) {
        setError(debug, "AUDIO DECODER ALLOCATION FAILED");
        return false;
    }

    int ret = avcodec_parameters_to_context(newDecoder, stream->codecpar);
    if (ret < 0) {
        setAvError(debug, "AUDIO DECODER CONFIG FAILED", ret);
        avcodec_free_context(&newDecoder);
        return false;
    }

    ret = avcodec_open2(newDecoder, codec, nullptr);
    if (ret < 0) {
        setAvError(debug, "AUDIO DECODER OPEN FAILED", ret);
        avcodec_free_context(&newDecoder);
        return false;
    }

    AVChannelLayout outputLayout = AV_CHANNEL_LAYOUT_STEREO;
    SwrContext* newSwr = nullptr;
    ret = swr_alloc_set_opts2(
        &newSwr,
        &outputLayout, AV_SAMPLE_FMT_S16, 48000,
        &newDecoder->ch_layout, newDecoder->sample_fmt, newDecoder->sample_rate,
        0, nullptr
    );
    if (ret < 0 || !newSwr) {
        setAvError(debug, "AUDIO RESAMPLER CONFIG FAILED", ret < 0 ? ret : AVERROR(ENOMEM));
        swr_free(&newSwr);
        avcodec_free_context(&newDecoder);
        return false;
    }

    ret = swr_init(newSwr);
    if (ret < 0) {
        setAvError(debug, "AUDIO RESAMPLER INIT FAILED", ret);
        swr_free(&newSwr);
        avcodec_free_context(&newDecoder);
        return false;
    }

    *decoderOut = newDecoder;
    *swrOut = newSwr;
    return true;
}

bool createSubtitleTrackDecoder(PlayerResources& p, int streamIndex,
                                AVCodecContext** decoderOut, DebugInfo& debug) {
    *decoderOut = nullptr;
    if (!p.format || streamIndex < 0 || streamIndex >= (int)p.format->nb_streams) {
        setError(debug, "INVALID SUBTITLE STREAM");
        return false;
    }

    AVStream* stream = p.format->streams[streamIndex];
    if (!stream || !stream->codecpar || stream->codecpar->codec_type != AVMEDIA_TYPE_SUBTITLE) {
        setError(debug, "SELECTED STREAM IS NOT SUBTITLE");
        return false;
    }

    const AVCodec* codec = avcodec_find_decoder(stream->codecpar->codec_id);
    if (!codec) {
        setError(debug, "SUBTITLE CODEC NOT AVAILABLE");
        return false;
    }

    AVCodecContext* decoder = avcodec_alloc_context3(codec);
    if (!decoder) {
        setError(debug, "SUBTITLE DECODER ALLOCATION FAILED");
        return false;
    }

    int ret = avcodec_parameters_to_context(decoder, stream->codecpar);
    if (ret >= 0) ret = avcodec_open2(decoder, codec, nullptr);
    if (ret < 0) {
        setAvError(debug, "SUBTITLE DECODER OPEN FAILED", ret);
        avcodec_free_context(&decoder);
        return false;
    }

    *decoderOut = decoder;
    return true;
}

bool initializeDecoder(PlayerResources& p, DebugInfo& debug, const std::string& path) {
    setState(debug, "OPENING SD CARD VIDEO");

    p.videoFile = fopen(path.c_str(), "rb");
    if (!p.videoFile) {
        setError(debug, "SD CARD FILE OPEN FAILED");
        return false;
    }

    p.format = avformat_alloc_context();
    if (!p.format) {
        setError(debug, "FORMAT ALLOCATION FAILED");
        return false;
    }

    const int ioBufferSize = 32768;
    uint8_t* ioBuffer = (uint8_t*)av_malloc(ioBufferSize);
    if (!ioBuffer) {
        setError(debug, "IO BUFFER ALLOCATION FAILED");
        return false;
    }

    p.io = avio_alloc_context(ioBuffer, ioBufferSize, 0, p.videoFile, readRomfs, nullptr, seekRomfs);
    if (!p.io) {
        av_free(ioBuffer);
        setError(debug, "AVIO CREATION FAILED");
        return false;
    }

    p.format->pb = p.io;
    p.format->flags |= AVFMT_FLAG_CUSTOM_IO;

    setState(debug, "OPENING FFMPEG");
    int ret = avformat_open_input(&p.format, nullptr, nullptr, nullptr);
    if (ret < 0) {
        setAvError(debug, "OPEN VIDEO FAILED", ret);
        return false;
    }

    setState(debug, "READING STREAMS");
    ret = avformat_find_stream_info(p.format, nullptr);
    if (ret < 0) {
        setAvError(debug, "STREAM INFO FAILED", ret);
        return false;
    }

    p.videoIndex = -1;
    for (unsigned int i = 0; i < p.format->nb_streams; i++) {
        if (p.format->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            p.videoIndex = (int)i;
            break;
        }
    }

    if (p.videoIndex < 0) {
        setError(debug, "NO VIDEO STREAM FOUND");
        return false;
    }

    detectMediaTracks(p);

    if (p.audioIndex >= 0) {
        if (!createAudioTrackDecoder(p, p.audioIndex, &p.audioDecoder, &p.swr, debug))
            return false;
    }

    p.audioFrame = av_frame_alloc();

    AVStream* stream = p.format->streams[p.videoIndex];
    setState(debug, "OPENING DECODER");

    const AVCodec* codec = avcodec_find_decoder(stream->codecpar->codec_id);
    if (!codec) {
        setError(debug, "CODEC NOT AVAILABLE");
        return false;
    }

    strncpy(debug.codec, codec->name, sizeof(debug.codec) - 1);
    debug.codec[sizeof(debug.codec) - 1] = '\0';

    p.decoder = avcodec_alloc_context3(codec);
    if (!p.decoder) {
        setError(debug, "DECODER ALLOCATION FAILED");
        return false;
    }

    ret = avcodec_parameters_to_context(p.decoder, stream->codecpar);
    if (ret < 0) {
        setAvError(debug, "DECODER CONFIG FAILED", ret);
        return false;
    }

    ret = avcodec_open2(p.decoder, codec, nullptr);
    if (ret < 0) {
        setAvError(debug, "DECODER OPEN FAILED", ret);
        return false;
    }

    p.width = p.decoder->width;
    p.height = p.decoder->height;

    if (p.width <= 0 || p.height <= 0 || p.width > 4096 || p.height > 4096) {
        setError(debug, "INVALID VIDEO RESOLUTION");
        return false;
    }

    p.texture = SDL_CreateTexture(p.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, p.width, p.height);
    if (!p.texture) {
        setError(debug, SDL_GetError());
        return false;
    }

    return true;
}