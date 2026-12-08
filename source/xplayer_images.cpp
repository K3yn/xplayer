
#include "xplayer_images.h"

#include <stdio.h>
#include <string.h>
#include <vector>
#include <algorithm>
#include <cmath>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
#include <libavutil/pixfmt.h>
#include <libswscale/swscale.h>
}

static SDL_Texture* mainTitleTexture = nullptr;
static int mainTitleWidth = 0;
static int mainTitleHeight = 0;

void unloadXPlayerImages() {
    if (mainTitleTexture) {
        SDL_DestroyTexture(mainTitleTexture);
        mainTitleTexture = nullptr;
    }

    mainTitleWidth = 0;
    mainTitleHeight = 0;
}

bool loadXPlayerImages(SDL_Renderer* renderer) {
    unloadXPlayerImages();

    if (!renderer) return false;

    const char* imagePath =
        "romfs:/resources/images/mainTitle.png";

    // Abrir archivo desde RomFS.
    FILE* file = fopen(imagePath, "rb");

    if (!file) {
        SDL_Log("XPLAYER Images: no se pudo abrir %s", imagePath);
        return false;
    }

    fseek(file, 0, SEEK_END);
    long fileSize = ftell(file);
    rewind(file);

    if (fileSize <= 0 || fileSize > 50 * 1024 * 1024) {
        SDL_Log("XPLAYER Images: tamaño de imagen no valido");
        fclose(file);
        return false;
    }

    std::vector<uint8_t> imageData(
        static_cast<size_t>(fileSize)
    );

    const size_t bytesRead = fread(
        imageData.data(),
        1,
        imageData.size(),
        file
    );

    fclose(file);

    if (bytesRead != imageData.size()) {
        SDL_Log("XPLAYER Images: error leyendo el PNG");
        return false;
    }

    // Buscar el decodificador PNG de FFmpeg.
    const AVCodec* codec = avcodec_find_decoder(AV_CODEC_ID_PNG);

    if (!codec) {
        SDL_Log("XPLAYER Images: decodificador PNG no disponible");
        return false;
    }

    AVCodecContext* codecContext = avcodec_alloc_context3(codec);

    if (!codecContext) {
        SDL_Log("XPLAYER Images: no se pudo crear el contexto");
        return false;
    }

    if (avcodec_open2(codecContext, codec, nullptr) < 0) {
        SDL_Log("XPLAYER Images: error abriendo decodificador PNG");
        avcodec_free_context(&codecContext);
        return false;
    }

    AVPacket* packet = av_packet_alloc();
    AVFrame* frame = av_frame_alloc();

    if (!packet || !frame) {
        SDL_Log("XPLAYER Images: error reservando memoria FFmpeg");

        av_packet_free(&packet);
        av_frame_free(&frame);
        avcodec_free_context(&codecContext);

        return false;
    }

    bool success = false;

    if (av_new_packet(packet, static_cast<int>(imageData.size())) >= 0) {

        memcpy(
            packet->data,
            imageData.data(),
            imageData.size()
        );

        if (avcodec_send_packet(codecContext, packet) >= 0 &&
            avcodec_receive_frame(codecContext, frame) >= 0) {

            const int width = frame->width;
            const int height = frame->height;

            if (width > 0 && height > 0) {

                std::vector<uint8_t> rgba(
                    static_cast<size_t>(width) *
                    static_cast<size_t>(height) * 4
                );

                uint8_t* destinationData[4] = {
                    rgba.data(),
                    nullptr,
                    nullptr,
                    nullptr
                };

                int destinationLinesize[4] = {
                    width * 4,
                    0,
                    0,
                    0
                };

                SwsContext* swsContext = sws_getContext(
                    width,
                    height,
                    static_cast<AVPixelFormat>(frame->format),
                    width,
                    height,
                    AV_PIX_FMT_RGBA,
                    SWS_BILINEAR,
                    nullptr,
                    nullptr,
                    nullptr
                );

                if (swsContext) {

                    const int convertedRows = sws_scale(
                        swsContext,
                        frame->data,
                        frame->linesize,
                        0,
                        height,
                        destinationData,
                        destinationLinesize
                    );

                    sws_freeContext(swsContext);

                    if (convertedRows == height) {

                        SDL_Texture* texture = SDL_CreateTexture(
                            renderer,
                            SDL_PIXELFORMAT_RGBA32,
                            SDL_TEXTUREACCESS_STATIC,
                            width,
                            height
                        );

                        if (texture) {

                            if (SDL_UpdateTexture(
                                    texture,
                                    nullptr,
                                    rgba.data(),
                                    width * 4
                                ) == 0) {

                                SDL_SetTextureBlendMode(
                                    texture,
                                    SDL_BLENDMODE_BLEND
                                );

                                mainTitleTexture = texture;
                                mainTitleWidth = width;
                                mainTitleHeight = height;

                                success = true;
                            }
                            else {
                                SDL_DestroyTexture(texture);
                            }
                        }
                    }
                }
            }
        }
    }

    av_packet_free(&packet);
    av_frame_free(&frame);
    avcodec_free_context(&codecContext);

    if (!success) {
        SDL_Log("XPLAYER Images: no se pudo decodificar mainTitle.png");
    }

    return success;
}

void drawMainTitleImage(
    SDL_Renderer* renderer,
    int centerX,
    int topY,
    int maxWidth,
    int maxHeight
) {
    if (!renderer || !mainTitleTexture) return;
    if (mainTitleWidth <= 0 || mainTitleHeight <= 0) return;
    if (maxWidth <= 0 || maxHeight <= 0) return;

    // Ajustar imagen sin deformar su relacion de aspecto.
    const float scaleX =
        static_cast<float>(maxWidth) / mainTitleWidth;

    const float scaleY =
        static_cast<float>(maxHeight) / mainTitleHeight;

    const float scale = std::min(scaleX, scaleY);

    const int drawWidth = static_cast<int>(
        std::round(mainTitleWidth * scale)
    );

    const int drawHeight = static_cast<int>(
        std::round(mainTitleHeight * scale)
    );

    SDL_Rect destination = {
        centerX - drawWidth / 2,
        topY,
        drawWidth,
        drawHeight
    };

    SDL_RenderCopy(
        renderer,
        mainTitleTexture,
        nullptr,
        &destination
    );
}
