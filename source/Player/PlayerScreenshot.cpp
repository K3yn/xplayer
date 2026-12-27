#include "PlayerScreenshot.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <csetjmp>
#include <ctime>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>
#include <vector>

#include <fcntl.h>
#include <unistd.h>
#include <jpeglib.h>

namespace {

struct JpegErrorManager {
    jpeg_error_mgr pub;
    jmp_buf jumpBuffer;
};

void onJpegError(j_common_ptr cinfo) {
    JpegErrorManager* manager = reinterpret_cast<JpegErrorManager*>(cinfo->err);
    longjmp(manager->jumpBuffer, 1);
}

bool captureScreenshotPixels(SDL_Renderer* renderer, int width, int height,
                             SDL_Surface*& surface, std::string& errorMessage) {
    surface = nullptr;
    errorMessage.clear();

    if (!renderer || width <= 0 || height <= 0) {
        errorMessage = "Invalid screenshot dimensions or renderer";
        return false;
    }

    SDL_Surface* captured = SDL_CreateRGBSurfaceWithFormat(
        0, width, height, 32, SDL_PIXELFORMAT_RGBA32);
    if (!captured) {
        errorMessage = std::string("Could not create screenshot surface: ") + SDL_GetError();
        return false;
    }

    if (SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_RGBA32,
                             captured->pixels, captured->pitch) != 0) {
        errorMessage = std::string("Could not read screen pixels: ") + SDL_GetError();
        SDL_FreeSurface(captured);
        return false;
    }

    surface = captured;
    return true;
}

bool saveScreenshotJpeg(SDL_Surface* surface, std::string& errorMessage) {
    errorMessage.clear();
    if (!surface) {
        errorMessage = "Invalid screenshot surface";
        return false;
    }

    const char* screenshotDir = "/switch/XPlayer/screenshots";
    auto ensureDir = [](const char* p) -> bool {
        struct stat st;
        if (stat(p, &st) == 0)
            return S_ISDIR(st.st_mode);
        if (mkdir(p, 0777) == 0)
            return true;
        if (errno != EEXIST)
            return false;
        return (stat(p, &st) == 0 && S_ISDIR(st.st_mode));
    };

    if (!ensureDir("/switch") || !ensureDir("/switch/XPlayer") || !ensureDir(screenshotDir)) {
        errorMessage = "Could not create screenshots directory";
        return false;
    }
    {
        struct stat st;
        if (stat(screenshotDir, &st) != 0 || !S_ISDIR(st.st_mode)) {
            errorMessage = "Screenshots path is not a directory";
            return false;
        }
    }

    const std::time_t captureTime = std::time(nullptr);
    const std::tm* localCaptureTime = std::localtime(&captureTime);
    if (!localCaptureTime) {
        errorMessage = "Could not read system date and time";
        return false;
    }

    char base[160];
    std::snprintf(
        base, sizeof(base),
        "%s/xplayer-%04d-%02d-%02d-%02d%02d%02d",
        screenshotDir,
        localCaptureTime->tm_year + 1900,
        localCaptureTime->tm_mon + 1,
        localCaptureTime->tm_mday,
        localCaptureTime->tm_hour,
        localCaptureTime->tm_min,
        localCaptureTime->tm_sec);

    std::vector<Uint8> rgbRow(static_cast<size_t>(surface->w) * 3);
    jpeg_compress_struct cinfo{};
    JpegErrorManager jpegError;
    cinfo.err = jpeg_std_error(&jpegError.pub);
    jpegError.pub.error_exit = onJpegError;

    char filename[160];
    FILE* file = nullptr;
    for (int suffix = 0; suffix < 1000; ++suffix) {
        if (suffix == 0)
            std::snprintf(filename, sizeof(filename), "%s.jpg", base);
        else
            std::snprintf(filename, sizeof(filename), "%s-%03d.jpg", base, suffix);
        const int fd = open(filename, O_CREAT | O_EXCL | O_WRONLY, 0666);
        if (fd < 0) {
            if (errno == EEXIST)
                continue;
            break;
        }
        file = fdopen(fd, "wb");
        if (!file) {
            close(fd);
            std::remove(filename);
        }
        break;
    }
    if (!file) {
        errorMessage = "Could not create JPG file";
        return false;
    }

    if (setjmp(jpegError.jumpBuffer) != 0) {
        jpeg_destroy_compress(&cinfo);
        std::fclose(file);
        std::remove(filename);
        errorMessage = "Could not encode JPG";
        return false;
    }

    jpeg_create_compress(&cinfo);
    jpeg_stdio_dest(&cinfo, file);
    cinfo.image_width = static_cast<JDIMENSION>(surface->w);
    cinfo.image_height = static_cast<JDIMENSION>(surface->h);
    cinfo.input_components = 3;
    cinfo.in_color_space = JCS_RGB;
    jpeg_set_defaults(&cinfo);
    jpeg_set_quality(&cinfo, 92, TRUE);
    cinfo.dct_method = JDCT_IFAST;
    jpeg_start_compress(&cinfo, TRUE);

    const Uint8* pixels = static_cast<const Uint8*>(surface->pixels);
    while (cinfo.next_scanline < cinfo.image_height) {
        const Uint8* source = pixels + static_cast<size_t>(cinfo.next_scanline) * surface->pitch;
        for (int x = 0; x < surface->w; ++x) {
            rgbRow[static_cast<size_t>(x) * 3 + 0] = source[x * 4 + 0];
            rgbRow[static_cast<size_t>(x) * 3 + 1] = source[x * 4 + 1];
            rgbRow[static_cast<size_t>(x) * 3 + 2] = source[x * 4 + 2];
        }
        JSAMPROW rowPointer = rgbRow.data();
        jpeg_write_scanlines(&cinfo, &rowPointer, 1);
    }

    jpeg_finish_compress(&cinfo);
    jpeg_destroy_compress(&cinfo);
    const bool written = std::fflush(file) == 0 && !std::ferror(file);
    if (std::fclose(file) != 0 || !written) {
        std::remove(filename);
        errorMessage = "Could not finish writing JPG";
        return false;
    }
    return true;
}

bool screenshotFlashActive = false;
Uint32 screenshotFlashStart = 0;
SDL_Surface* pendingScreenshotSurface = nullptr;

constexpr Uint32 SCREENSHOT_FLASH_DURATION_MS = 200;
constexpr int SCREENSHOT_FLASH_BORDER_SIZE = 18;

void startScreenshotFlash() {
    screenshotFlashStart = SDL_GetTicks();
    screenshotFlashActive = true;
}

} // namespace

void processScreenshotRequest(PlayerResources& p, PlaybackState& playback,
                              int outputW, int outputH) {
    if (!playback.triggerScreenshot)
        return;

    playback.triggerScreenshot = false;
    flushPendingScreenshotSave(playback);
    SDL_Surface* screenshotSurface = nullptr;
    std::string screenshotError;

    if (!captureScreenshotPixels(p.renderer, outputW, outputH,
                                 screenshotSurface, screenshotError)) {
        playback.trackNotificationText = "Screenshot failed: " + screenshotError;
    } else {
        pendingScreenshotSurface = screenshotSurface;
        startScreenshotFlash();
        playback.trackNotificationText.clear();
    }
    playback.trackNotificationTimer = SDL_GetTicks();
}

void drawScreenshotFlash(SDL_Renderer* renderer, int outputW, int outputH) {
    if (!renderer || !screenshotFlashActive || outputW <= 0 || outputH <= 0)
        return;

    const Uint32 elapsed = SDL_GetTicks() - screenshotFlashStart;
    if (elapsed >= SCREENSHOT_FLASH_DURATION_MS) {
        screenshotFlashActive = false;
        return;
    }

    const float progress = static_cast<float>(elapsed) /
                           static_cast<float>(SCREENSHOT_FLASH_DURATION_MS);
    const Uint8 alpha = static_cast<Uint8>(
        std::clamp(std::lround((1.0f - progress) * 255.0f), 0L, 255L));
    if (alpha == 0)
        return;

    const int border = std::min(SCREENSHOT_FLASH_BORDER_SIZE,
                                std::max(1, std::min(outputW, outputH) / 2));

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, alpha);

    const SDL_Rect top = { 0, 0, outputW, border };
    const SDL_Rect bottom = { 0, outputH - border, outputW, border };
    const SDL_Rect left = { 0, border, border, std::max(0, outputH - border * 2) };
    const SDL_Rect right = { outputW - border, border, border, std::max(0, outputH - border * 2) };

    SDL_RenderFillRect(renderer, &top);
    SDL_RenderFillRect(renderer, &bottom);
    SDL_RenderFillRect(renderer, &left);
    SDL_RenderFillRect(renderer, &right);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}

void flushPendingScreenshotSave(PlaybackState& playback) {
    if (!pendingScreenshotSurface)
        return;

    SDL_Surface* surface = pendingScreenshotSurface;
    pendingScreenshotSurface = nullptr;

    std::string screenshotError;
    const bool screenshotSaved = saveScreenshotJpeg(surface, screenshotError);
    SDL_FreeSurface(surface);

    playback.trackNotificationText = screenshotSaved
        ? "Screenshot saved to SD: sdmc:/switch/XPlayer/screenshots/"
        : "Screenshot failed: " + screenshotError;
    playback.trackNotificationTimer = SDL_GetTicks();
}