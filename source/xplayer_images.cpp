
#include "xplayer_images.h"

#include <stdio.h>
#include <string.h>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdint>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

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

    // Decodificar el PNG en memoria como RGBA.
    int width = 0;
    int height = 0;
    int channels = 0;

    unsigned char* pixels = stbi_load_from_memory(
        imageData.data(),
        static_cast<int>(imageData.size()),
        &width,
        &height,
        &channels,
        4
    );

    if (!pixels || width <= 0 || height <= 0) {
        SDL_Log("XPLAYER Images: no se pudo decodificar mainTitle.png");

        if (pixels)
            stbi_image_free(pixels);

        return false;
    }

    SDL_Texture* texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_RGBA32,
        SDL_TEXTUREACCESS_STATIC,
        width,
        height
    );

    bool success = false;

    if (texture) {
        if (SDL_UpdateTexture(
                texture,
                nullptr,
                pixels,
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

    stbi_image_free(pixels);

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
