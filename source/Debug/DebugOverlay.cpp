
#include "DebugOverlay.h"
#include "Subtitles.h"
#include <SDL2/SDL_ttf.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <string>
#include <algorithm>

static TTF_Font* fontSmall = nullptr;
static TTF_Font* fontMedium = nullptr;
static TTF_Font* fontLarge = nullptr;
static TTF_Font* fontTiny = nullptr;

static int trackScrollOffset = 0;
static int audioTrackScrollOffset = 0;
static int subtitleTrackScrollOffset = 0;
static int debugRawModalMode = 0;

bool isDebugRawModalOpen() {
    return debugRawModalMode != 0;
}

void toggleDebugRawModal(int mode) {
    debugRawModalMode = mode;
}

void scrollDebugTracks(int amount) {
    trackScrollOffset += amount;

    if (trackScrollOffset < 0)
        trackScrollOffset = 0;
}

void revealDebugTrack(int trackIndex, int totalTracks) {
    const int maxRows = 7;

    if (trackIndex < trackScrollOffset)
        trackScrollOffset = trackIndex;
    else if (trackIndex >= trackScrollOffset + maxRows)
        trackScrollOffset = trackIndex - maxRows + 1;

    const int maxOffset = std::max(0, totalTracks - maxRows);

    trackScrollOffset = std::clamp(
        trackScrollOffset,
        0,
        maxOffset
    );
}

static void updateIndependentScroll(
    int selected,
    int count,
    int visibleRows,
    int& offset
) {
    const int maxOffset = std::max(0, count - visibleRows);

    if (selected < 0) {
        offset = 0;
        return;
    }

    if (selected < offset)
        offset = selected;
    else if (selected >= offset + visibleRows)
        offset = selected - visibleRows + 1;

    offset = std::clamp(offset, 0, maxOffset);
}

bool initFonts() {
    if (TTF_Init() < 0)
        return false;

    const char* const fontCandidates[] = {
        "romfs:/resources/fonts/FiraCode-Regular.ttf",
        "romfs:/resources/fonts/Roboto-Bold.ttf"
    };

    const char* selectedFont = nullptr;

    for (const char* candidate : fontCandidates) {
        TTF_Font* probe = TTF_OpenFont(candidate, 24);
        if (probe) {
            TTF_CloseFont(probe);
            selectedFont = candidate;
            break;
        }
    }

    if (!selectedFont)
        return false;

    fontSmall = TTF_OpenFont(selectedFont, 24);
    fontMedium = TTF_OpenFont(selectedFont, 32);
    fontLarge = TTF_OpenFont(selectedFont, 44);
    fontTiny = TTF_OpenFont(selectedFont, 16);

    return (fontSmall && fontMedium && fontLarge && fontTiny);
}

void cleanupFonts() {
    if (fontSmall) {
        TTF_CloseFont(fontSmall);
        fontSmall = nullptr;
    }

    if (fontMedium) {
        TTF_CloseFont(fontMedium);
        fontMedium = nullptr;
    }

    if (fontLarge) {
        TTF_CloseFont(fontLarge);
        fontLarge = nullptr;
    }

    if (fontTiny) {
        TTF_CloseFont(fontTiny);
        fontTiny = nullptr;
    }

    TTF_Quit();
}

void drawTextDebugTTF(
    SDL_Renderer* renderer,
    const std::string& text,
    int x,
    int y,
    int fontSize,
    SDL_Color color
) {
    if (!renderer || text.empty())
        return;

    TTF_Font* selectedFont = fontMedium;

    if (fontSize <= 26)
        selectedFont = fontSmall;
    else if (fontSize >= 40)
        selectedFont = fontLarge;

    if (!selectedFont)
        return;

    SDL_Surface* surface = TTF_RenderUTF8_Blended(
        selectedFont,
        text.c_str(),
        color
    );

    if (!surface)
        return;

    SDL_Texture* texture = SDL_CreateTextureFromSurface(
        renderer,
        surface
    );

    if (texture) {
        SDL_SetTextureBlendMode(
            texture,
            SDL_BLENDMODE_BLEND
        );

        SDL_Rect destRect = {
            x,
            y,
            surface->w,
            surface->h
        };

        SDL_RenderCopy(
            renderer,
            texture,
            nullptr,
            &destRect
        );

        SDL_DestroyTexture(texture);
    }

    SDL_FreeSurface(surface);
}

int measureDebugTextWidth(const char* text, int fontSize) {
    if (!text || !text[0])
        return 0;

    TTF_Font* selectedFont = fontMedium;

    if (fontSize <= 26)
        selectedFont = fontSmall;
    else if (fontSize >= 40)
        selectedFont = fontLarge;

    if (!selectedFont)
        return 0;

    int width = 0;
    int height = 0;
    TTF_SizeUTF8(selectedFont, text, &width, &height);
    return width;
}

static void renderDebugTextWithFont(
    SDL_Renderer* renderer,
    TTF_Font* font,
    const char* text,
    int x,
    int y,
    SDL_Color color
) {
    if (!renderer || !font || !text || !text[0])
        return;

    SDL_Surface* surface = TTF_RenderUTF8_Blended(font, text, color);
    if (!surface)
        return;

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);

    if (texture) {
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        SDL_Rect dest = { x, y, surface->w, surface->h };
        SDL_RenderCopy(renderer, texture, nullptr, &dest);
        SDL_DestroyTexture(texture);
    }

    SDL_FreeSurface(surface);
}

void drawTextDebugSmall(
    SDL_Renderer* renderer,
    const std::string& text,
    int x,
    int y,
    SDL_Color color
) {
    renderDebugTextWithFont(renderer, fontTiny, text.c_str(), x, y, color);
}

int drawDebugLabelValue(
    SDL_Renderer* renderer,
    const char* label,
    const char* value,
    int x,
    int y,
    int fontSize,
    SDL_Color labelColor,
    SDL_Color valueColor,
    bool smallValue
) {
    if (!renderer || !label || !value)
        return x;

    TTF_Font* selectedFont = fontMedium;

    if (fontSize <= 26)
        selectedFont = fontSmall;
    else if (fontSize >= 40)
        selectedFont = fontLarge;

    if (!selectedFont)
        return x;

    int labelWidth = 0;
    int labelHeight = 0;

    TTF_SizeUTF8(selectedFont, label, &labelWidth, &labelHeight);

    drawTextDebugTTF(renderer, label, x, y, fontSize, labelColor);

    const int valueX = x + labelWidth + 8;

    if (smallValue)
        renderDebugTextWithFont(renderer, fontTiny, value, valueX, y, valueColor);
    else
        drawTextDebugTTF(renderer, value, valueX, y, fontSize, valueColor);

    return valueX;
}

static void drawTextWrappedDebugTTF(
    SDL_Renderer* renderer,
    const std::string& text,
    int x,
    int y,
    int wrapWidth,
    SDL_Color color
) {
    if (!renderer || text.empty() || !fontSmall)
        return;

    SDL_Surface* surface = TTF_RenderUTF8_Blended_Wrapped(
        fontSmall,
        text.c_str(),
        color,
        (Uint32)wrapWidth
    );

    if (!surface)
        return;

    SDL_Texture* texture = SDL_CreateTextureFromSurface(
        renderer,
        surface
    );

    if (texture) {
        SDL_SetTextureBlendMode(
            texture,
            SDL_BLENDMODE_BLEND
        );

        SDL_Rect destRect = {
            x,
            y,
            surface->w,
            surface->h
        };

        SDL_RenderCopy(
            renderer,
            texture,
            nullptr,
            &destRect
        );

        SDL_DestroyTexture(texture);
    }

    SDL_FreeSurface(surface);
}

static bool isAvailableValue(const char* value) {
    if (!value || !value[0])
        return false;

    return strcmp(value, "UNKNOWN") != 0 &&
           strcmp(value, "PENDIENTE") != 0 &&
           strcmp(value, "No disponible") != 0 &&
           strcmp(value, "NO DISPONIBLE") != 0;
}

static void formatDebugDuration(
    double seconds,
    char* out,
    size_t outSize
) {
    if (seconds <= 0.0) {
        snprintf(out, outSize, "No disponible");
        return;
    }

    const int total = static_cast<int>(seconds);
    const int hours = total / 3600;
    const int minutes = (total % 3600) / 60;
    const int secs = total % 60;

    if (hours > 0)
        snprintf(out, outSize, "%02d:%02d:%02d", hours, minutes, secs);
    else
        snprintf(out, outSize, "%02d:%02d", minutes, secs);
}

static void formatDebugFileSize(
    int64_t bytes,
    char* out,
    size_t outSize
) {
    if (bytes <= 0) {
        snprintf(out, outSize, "No disponible");
        return;
    }

    const double value = static_cast<double>(bytes);

    if (value >= 1024.0 * 1024.0 * 1024.0)
        snprintf(out, outSize, "%.2f GB", value / (1024.0 * 1024.0 * 1024.0));
    else if (value >= 1024.0 * 1024.0)
        snprintf(out, outSize, "%.1f MB", value / (1024.0 * 1024.0));
    else if (value >= 1024.0)
        snprintf(out, outSize, "%.1f KB", value / 1024.0);
    else
        snprintf(out, outSize, "%lld B", static_cast<long long>(bytes));
}

static void copyDebugVideoName(
    const char* value,
    char* out,
    size_t outSize,
    size_t maxChars
) {
    if (!value || !value[0]) {
        snprintf(out, outSize, "No disponible");
        return;
    }

    const std::string name(value);

    if (name.length() <= maxChars) {
        snprintf(out, outSize, "%s", name.c_str());
        return;
    }

    snprintf(
        out,
        outSize,
        "%.*s...",
        static_cast<int>(maxChars > 3 ? maxChars - 3 : 0),
        name.c_str()
    );
}

static std::string getActiveAudioCodec(const PlayerResources& p) {
    for (const MediaTrack& track : p.audioTracks) {
        if (track.streamIndex == p.selectedAudioTrack) {
            if (!track.codec.empty())
                return track.codec;

            return "No disponible";
        }
    }

    if (p.selectedAudioTrack < 0 &&
        !p.audioTracks.empty() &&
        !p.audioTracks[0].codec.empty()) {

        return p.audioTracks[0].codec;
    }

    return "No disponible";
}

static void drawDiagnosticInline(
    SDL_Renderer* renderer,
    const char* label,
    const char* value,
    int x,
    int y,
    int fontSize,
    SDL_Color white,
    SDL_Color green,
    SDL_Color red
) {
    if (!renderer || !label || !value)
        return;

    TTF_Font* selectedFont = fontMedium;

    if (fontSize <= 26)
        selectedFont = fontSmall;
    else if (fontSize >= 40)
        selectedFont = fontLarge;

    if (!selectedFont)
        return;

    int labelWidth = 0;
    int labelHeight = 0;

    TTF_SizeUTF8(
        selectedFont,
        label,
        &labelWidth,
        &labelHeight
    );

    drawTextDebugTTF(
        renderer,
        label,
        x,
        y,
        fontSize,
        white
    );

    std::string result = value;

    if (result.empty())
        result = "No disponible";

    drawTextDebugTTF(
        renderer,
        result,
        x + labelWidth + 8,
        y,
        fontSize,
        isAvailableValue(result.c_str()) ? green : red
    );
}

void drawSubtitleTTF(
    SDL_Renderer* renderer,
    const std::string& text,
    const SDL_Rect& videoRect
) {
    if (!renderer || text.empty() || !fontMedium)
        return;

    SDL_Color white = {255, 255, 255, 255};

    SDL_Surface* surface = TTF_RenderUTF8_Blended_Wrapped(
        fontMedium,
        text.c_str(),
        white,
        (Uint32)std::max(100, videoRect.w - 80)
    );

    if (!surface)
        return;

    SDL_Texture* texture = SDL_CreateTextureFromSurface(
        renderer,
        surface
    );

    if (texture) {
        SDL_SetTextureBlendMode(
            texture,
            SDL_BLENDMODE_BLEND
        );

        int drawW = std::min(
            surface->w,
            std::max(100, videoRect.w - 80)
        );

        int drawH = surface->h;

        SDL_Rect dest = {
            videoRect.x + (videoRect.w - drawW) / 2,
            videoRect.y + videoRect.h - drawH - 34,
            drawW,
            drawH
        };

        SDL_Rect bg = {
            dest.x - 12,
            dest.y - 7,
            dest.w + 24,
            dest.h + 14
        };

        SDL_SetRenderDrawBlendMode(
            renderer,
            SDL_BLENDMODE_BLEND
        );

        SDL_SetRenderDrawColor(
            renderer,
            0,
            0,
            0,
            175
        );

        SDL_RenderFillRect(renderer, &bg);

        SDL_RenderCopy(
            renderer,
            texture,
            nullptr,
            &dest
        );

        SDL_SetRenderDrawBlendMode(
            renderer,
            SDL_BLENDMODE_NONE
        );

        SDL_DestroyTexture(texture);
    }

    SDL_FreeSurface(surface);
}

void setState(DebugInfo& debug, const char* state) {
    strncpy(
        debug.state,
        state,
        sizeof(debug.state) - 1
    );

    debug.state[sizeof(debug.state) - 1] = '\0';
}

void setError(DebugInfo& debug, const char* message) {
    debug.hasError = true;

    strncpy(
        debug.error,
        message,
        sizeof(debug.error) - 1
    );

    debug.error[sizeof(debug.error) - 1] = '\0';
}

void setAvError(
    DebugInfo& debug,
    const char* message,
    int error
) {
    snprintf(
        debug.error,
        sizeof(debug.error),
        "%s: error %d",
        message,
        error
    );

    debug.hasError = true;
}

static void drawPanel(
    SDL_Renderer* renderer,
    const SDL_Rect& rect,
    SDL_Color borderColor
) {
    SDL_SetRenderDrawColor(
        renderer,
        20,
        25,
        45,
        235
    );

    SDL_RenderFillRect(renderer, &rect);

    SDL_SetRenderDrawColor(
        renderer,
        borderColor.r,
        borderColor.g,
        borderColor.b,
        borderColor.a
    );

    SDL_RenderDrawRect(renderer, &rect);
}

static void drawTrackRow(
    SDL_Renderer* renderer,
    const SDL_Rect& row,
    const std::string& text,
    bool selected,
    bool active,
    SDL_Color white,
    SDL_Color green
) {
    if (selected) {
        SDL_SetRenderDrawColor(
            renderer,
            45,
            75,
            105,
            255
        );

        SDL_RenderFillRect(renderer, &row);

        SDL_SetRenderDrawColor(
            renderer,
            100,
            190,
            255,
            255
        );

        SDL_RenderDrawRect(renderer, &row);
    }

    const int textHeight =
        fontSmall ? TTF_FontHeight(fontSmall) : 16;

    drawTextDebugTTF(
        renderer,
        text,
        row.x + 8,
        row.y + (row.h - textHeight) / 2,
        14,
        active ? green : white
    );
}

void drawDebug(
    PlayerResources& p,
    DebugInfo& debug,
    bool paused
) {
    if (!debug.visible || !p.renderer)
        return;

    SDL_Rect panel = {30, 30, 1220, 660};

    SDL_SetRenderDrawBlendMode(
        p.renderer,
        SDL_BLENDMODE_BLEND
    );

    SDL_SetRenderDrawColor(
        p.renderer,
        15,
        20,
        35,
        245
    );

    SDL_RenderFillRect(p.renderer, &panel);

    SDL_SetRenderDrawColor(
        p.renderer,
        60,
        150,
        210,
        255
    );

    SDL_RenderDrawRect(p.renderer, &panel);

    const SDL_Color white  = {245, 248, 255, 255};
    const SDL_Color blue   = {90, 190, 255, 255};
    const SDL_Color green  = {80, 230, 130, 255};
    const SDL_Color red    = {255, 80, 80, 255};
    const SDL_Color yellow = {255, 210, 70, 255};
    const SDL_Color muted  = {145, 165, 190, 255};

    const int startX = 60;

    drawTextDebugTTF(
        p.renderer,
        "XPLAYER - DEBUG",
        startX,
        48,
        32,
        blue
    );

    const SDL_Rect tabs[4] = {
        {60, 96, 272, 48},
        {342, 96, 272, 48},
        {624, 96, 272, 48},
        {906, 96, 272, 48}
    };

    const char* tabNames[4] = {
        "1: INFO DEL VIDEO",
        "2: MOTOR MPV",
        "3: AUDIO / SUBTITULOS",
        "4: DEBUG"
    };

    for (int i = 0; i < 4; ++i) {
        const bool selected = (debug.activeTab == i);

        SDL_SetRenderDrawColor(
            p.renderer,
            selected ? 35 : 25,
            selected ? 95 : 35,
            selected ? 145 : 55,
            255
        );

        SDL_RenderFillRect(p.renderer, &tabs[i]);

        SDL_SetRenderDrawColor(
            p.renderer,
            selected ? 100 : 65,
            selected ? 195 : 100,
            selected ? 255 : 140,
            255
        );

        SDL_RenderDrawRect(p.renderer, &tabs[i]);

        drawTextDebugTTF(
            p.renderer,
            tabNames[i],
            tabs[i].x + 14,
            tabs[i].y + 10,
            24,
            selected ? white : muted
        );
    }

    SDL_Rect cursor = {
        debug.cursorX - 7,
        debug.cursorY - 7,
        14,
        14
    };

    SDL_SetRenderDrawColor(
        p.renderer,
        255,
        230,
        90,
        255
    );

    SDL_RenderDrawRect(p.renderer, &cursor);

    SDL_RenderDrawLine(
        p.renderer,
        debug.cursorX - 11,
        debug.cursorY,
        debug.cursorX + 11,
        debug.cursorY
    );

    SDL_RenderDrawLine(
        p.renderer,
        debug.cursorX,
        debug.cursorY - 11,
        debug.cursorX,
        debug.cursorY + 11
    );

    int contentY = 160;
    char buf[256];

    // =========================================================
    // PESTAÑA 1: INFORMACION DEL VIDEO
    // =========================================================
    if (debug.activeTab == 0) {
        const int leftX = 60;
        const int lineHeight = 40;

        int leftY = contentY;

        drawTextDebugTTF(
            p.renderer,
            "INFORMACION DEL VIDEO",
            leftX,
            leftY,
            20,
            blue
        );

        leftY += 48;

        char value[160];

        copyDebugVideoName(
            debug.fileName,
            value,
            sizeof(value),
            52
        );

        drawDiagnosticInline(
            p.renderer, "Nombre:", value,
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        drawDiagnosticInline(
            p.renderer,
            "Formato:",
            isAvailableValue(debug.mpvFileFormat) ? debug.mpvFileFormat : "No disponible",
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        formatDebugDuration(
            p.durationSeconds,
            value,
            sizeof(value)
        );

        drawDiagnosticInline(
            p.renderer, "Duracion:", value,
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        formatDebugFileSize(
            debug.fileSize,
            value,
            sizeof(value)
        );

        drawDiagnosticInline(
            p.renderer, "Tamano:", value,
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        if (debug.mpvWidth > 0 && debug.mpvHeight > 0)
            snprintf(value, sizeof(value), "%d x %d", debug.mpvWidth, debug.mpvHeight);
        else
            snprintf(value, sizeof(value), "No disponible");

        drawDiagnosticInline(
            p.renderer, "Resolucion:", value,
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        drawDiagnosticInline(
            p.renderer,
            "Codec de video:",
            isAvailableValue(debug.mpvCodec) ? debug.mpvCodec : "No disponible",
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        const std::string audioCodec = getActiveAudioCodec(p);

        drawDiagnosticInline(
            p.renderer, "Codec de audio:", audioCodec.c_str(),
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        snprintf(
            value,
            sizeof(value),
            "%d",
            static_cast<int>(p.audioTracks.size())
        );

        drawDiagnosticInline(
            p.renderer, "Pistas de audio:", value,
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        snprintf(
            value,
            sizeof(value),
            "%d",
            static_cast<int>(p.subtitleTracks.size())
        );

        drawDiagnosticInline(
            p.renderer, "Pistas de subtitulos:", value,
            leftX, leftY, 18, white, green, red
        );

        drawTextDebugTTF(
            p.renderer,
            "A: CONFIRMAR PESTAÑA  |  X: CERRAR DEBUG",
            startX, 620, 20, muted
        );
    }

    // =========================================================
    // PESTAÑA 2: MOTOR MPV
    // =========================================================
    else if (debug.activeTab == 1) {
        const int leftX = 60;
        const int lineHeight = 30;

        int leftY = contentY;

        drawTextDebugTTF(
            p.renderer,
            "DIAGNOSTICO DEL MOTOR MPV",
            leftX,
            leftY,
            20,
            blue
        );

        leftY += 42;

        drawTextDebugTTF(
            p.renderer,
            "REPRODUCCION",
            leftX,
            leftY,
            20,
            blue
        );

        leftY += 34;

        drawDiagnosticInline(
            p.renderer, "Perfil activo:", debug.mpvProfile,
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        drawDiagnosticInline(
            p.renderer, "Decodificacion hwdec:", debug.mpvHwdec,
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        char mpvFps[48];

        if (debug.mpvFps > 0.0f)
            snprintf(mpvFps, sizeof(mpvFps), "%.3f", debug.mpvFps);
        else
            snprintf(mpvFps, sizeof(mpvFps), "No disponible");

        drawDiagnosticInline(
            p.renderer, "FPS del contenedor:", mpvFps,
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        std::string mpvError = debug.mpvLastError;

        if (mpvError.empty())
            mpvError = "NINGUNO";

        drawDiagnosticInline(
            p.renderer, "Ultimo error:", mpvError.c_str(),
            leftX, leftY, 18, white, green, red
        );

        leftY += 34;

        drawTextDebugTTF(
            p.renderer,
            "CONFIGURACION",
            leftX,
            leftY,
            20,
            blue
        );

        leftY += 34;

        drawDiagnosticInline(
            p.renderer, "Hilos del decoder:",
            debug.mpvDecoderThreads,
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        drawDiagnosticInline(
            p.renderer, "Demuxer max bytes:",
            debug.mpvDemuxerMaxBytes,
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        drawDiagnosticInline(
            p.renderer, "Demuxer max back bytes:",
            debug.mpvDemuxerMaxBackBytes,
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        drawDiagnosticInline(
            p.renderer, "Readahead:",
            debug.mpvReadahead,
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        drawDiagnosticInline(
            p.renderer, "Framedrop:",
            debug.mpvFramedrop,
            leftX, leftY, 18, white, green, red
        );

        drawTextDebugTTF(
            p.renderer,
            "A: CONFIRMAR PESTAÑA  |  X: CERRAR DEBUG",
            startX, 620, 20, muted
        );
    }

    // =========================================================
    // PESTAÑA 3: AUDIO / SUBTITULOS
    // =========================================================
    else if (debug.activeTab == 2) {
        const int audioCount =
            static_cast<int>(p.audioTracks.size());

        const int subtitleCount =
            static_cast<int>(p.subtitleTracks.size());

        const int offIndex =
            audioCount + subtitleCount;

        const int rawTextIndex = offIndex + 1;
        const int rawAssIndex = offIndex + 2;

        const int totalTrackRows =
            audioCount + subtitleCount + 3;

        // Cada lista tiene su propio desplazamiento.
        // La selección global sigue usando los índices de PadControls.
        const int audioVisibleRows = 3;
        const int subtitleVisibleRows = 3;
        const int rowHeight = 36;

        if (debug.selectedTrackIndex < 0)
            debug.selectedTrackIndex = 0;

        if (totalTrackRows > 0) {
            debug.selectedTrackIndex = std::clamp(
                debug.selectedTrackIndex,
                0,
                totalTrackRows - 1
            );
        }

        if (debug.selectedTrackIndex < audioCount) {
            updateIndependentScroll(
                debug.selectedTrackIndex,
                audioCount,
                audioVisibleRows,
                audioTrackScrollOffset
            );
        }

        if (debug.selectedTrackIndex >= audioCount &&
            debug.selectedTrackIndex <= offIndex) {

            const int localSubtitleIndex =
                debug.selectedTrackIndex - audioCount;

            updateIndependentScroll(
                localSubtitleIndex,
                subtitleCount + 1,
                subtitleVisibleRows,
                subtitleTrackScrollOffset
            );
        }

        // BLOQUE 1: AUDIO, ANCHO COMPLETO.
        const SDL_Rect audioBox = {
            50, 158, 1160, 150
        };

        drawPanel(p.renderer, audioBox, blue);

        snprintf(
            buf,
            sizeof(buf),
            "BLOQUE 1: PISTAS DE AUDIO (%d)",
            audioCount
        );

        drawTextDebugTTF(
            p.renderer, buf, 68, 166, 18, blue
        );

        SDL_Rect audioClip = {
            60, 192, 1140, 108
        };

        SDL_RenderSetClipRect(p.renderer, &audioClip);

        if (audioCount == 0) {
            drawTextDebugTTF(
                p.renderer,
                "No hay pistas de audio disponibles.",
                72, 207, 16, red
            );
        }

        for (int i = 0; i < audioCount; ++i) {
            if (i < audioTrackScrollOffset ||
                i >= audioTrackScrollOffset + audioVisibleRows) {
                continue;
            }

            const MediaTrack& track = p.audioTracks[i];

            const int rowY =
                194 + (i - audioTrackScrollOffset) * rowHeight;

            const bool selected =
                debug.selectedTrackIndex == i;

            const bool active =
                track.streamIndex == p.selectedAudioTrack;

            const std::string language =
                track.language.empty() ? "und" : track.language;

            const std::string codec =
                track.codec.empty() ? "unknown" : track.codec;

            const std::string title =
                track.title.empty() ? "(sin titulo)" : track.title;

            char rowText[256];

            snprintf(
                rowText,
                sizeof(rowText),
                "%s  Stream %d  |  %s  |  %s  |  %s",
                active ? "[ACTIVA]" : "[AUDIO]",
                track.streamIndex,
                language.c_str(),
                codec.c_str(),
                title.c_str()
            );

            SDL_Rect row = {
                65, rowY, 1130, 30
            };

            drawTrackRow(
                p.renderer,
                row,
                rowText,
                selected,
                active,
                white,
                green
            );
        }

        SDL_RenderSetClipRect(p.renderer, nullptr);

        // BLOQUE 2: SUBTITULOS, DEBAJO DEL AUDIO.
        const SDL_Rect subtitleBox = {
            50, 318, 1160, 150
        };

        drawPanel(p.renderer, subtitleBox, blue);

        snprintf(
            buf,
            sizeof(buf),
            "BLOQUE 2: PISTAS DE SUBTITULOS (%d)",
            subtitleCount
        );

        drawTextDebugTTF(
            p.renderer, buf, 68, 326, 18, blue
        );

        SDL_Rect subtitleClip = {
            60, 352, 1140, 108
        };

        SDL_RenderSetClipRect(p.renderer, &subtitleClip);

        if (subtitleCount == 0) {
            drawTextDebugTTF(
                p.renderer,
                "No hay pistas de subtitulos.",
                72, 367, 16, red
            );
        }

        for (int i = 0; i < subtitleCount; ++i) {
            if (i < subtitleTrackScrollOffset ||
                i >= subtitleTrackScrollOffset + subtitleVisibleRows) {
                continue;
            }

            const MediaTrack& track = p.subtitleTracks[i];

            const int logicalIndex = audioCount + i;

            const int rowY =
                354 + (i - subtitleTrackScrollOffset) * rowHeight;

            const bool selected =
                debug.selectedTrackIndex == logicalIndex;

            const bool active =
                track.streamIndex == p.selectedSubtitleTrack;

            const std::string language =
                track.language.empty() ? "und" : track.language;

            const std::string codec =
                track.codec.empty() ? "unknown" : track.codec;

            const std::string title =
                track.title.empty() ? "(sin titulo)" : track.title;

            char rowText[256];

            snprintf(
                rowText,
                sizeof(rowText),
                "%s  Stream %d  |  %s  |  %s  |  %s",
                active ? "[ACTIVA]" : "[SUB]",
                track.streamIndex,
                language.c_str(),
                codec.c_str(),
                title.c_str()
            );

            SDL_Rect row = {
                65, rowY, 1130, 30
            };

            drawTrackRow(
                p.renderer,
                row,
                rowText,
                selected,
                active,
                white,
                green
            );
        }

        // DESACTIVADOS forma parte de la lista de subtítulos.
        const int offLocalIndex = subtitleCount;

        if (offLocalIndex >= subtitleTrackScrollOffset &&
            offLocalIndex < subtitleTrackScrollOffset +
                            subtitleVisibleRows) {

            const int rowY =
                354 +
                (offLocalIndex - subtitleTrackScrollOffset) * rowHeight;

            const bool selected =
                debug.selectedTrackIndex == offIndex;

            const bool active =
                p.selectedSubtitleTrack < 0;

            SDL_Rect row = {
                65, rowY, 1130, 30
            };

            drawTrackRow(
                p.renderer,
                row,
                active
                    ? "[ACTIVA]  SUBTITULOS DESACTIVADOS"
                    : "[OFF]  SUBTITULOS DESACTIVADOS",
                selected,
                active,
                white,
                green
            );
        }

        SDL_RenderSetClipRect(p.renderer, nullptr);

        // BLOQUE 3: INFORMACION DE LA PISTA DE SUBTITULOS ACTIVA.
        const SDL_Rect infoBox = {
            50, 478, 1160, 174
        };

        drawPanel(p.renderer, infoBox, blue);

        drawTextDebugTTF(
            p.renderer,
            "BLOQUE 3: INFORMACION DEL SUBTITULO",
            68, 486, 18, blue
        );

        // Resolver la pista realmente seleccionada en MPV.
        const MediaTrack* selectedSubtitle = nullptr;

        if (p.selectedSubtitleTrack >= 0) {
            for (const MediaTrack& track : p.subtitleTracks) {
                if (track.streamIndex == p.selectedSubtitleTrack) {
                    selectedSubtitle = &track;
                    break;
                }
            }
        }

        std::string selectedTrackInfo = "Subtitulos desactivados";
        std::string subtitleCodec = "No hay pista activa";

        if (selectedSubtitle) {
            const std::string language = selectedSubtitle->language.empty()
                ? "idioma desconocido"
                : selectedSubtitle->language;

            const std::string title = selectedSubtitle->title.empty()
                ? "sin titulo"
                : selectedSubtitle->title;

            selectedTrackInfo =
                "Stream " + std::to_string(selectedSubtitle->streamIndex) +
                "  |  " + language + "  |  " + title;

            subtitleCodec = selectedSubtitle->codec.empty()
                ? "Codec no disponible"
                : selectedSubtitle->codec;
        }

        drawDiagnosticInline(
            p.renderer,
            "PISTA ACTIVA:",
            selectedTrackInfo.c_str(),
            68, 516, 16,
            white, green, red
        );

        drawDiagnosticInline(
            p.renderer,
            "TIPO / CODEC:",
            subtitleCodec.c_str(),
            68, 540, 16,
            white, green, red
        );

        // Accesos a los visores. Se mantienen los índices usados por PadControls.
        const bool cursorOnText =
            debug.selectedTrackIndex == rawTextIndex;

        const bool cursorOnAss =
            debug.selectedTrackIndex == rawAssIndex;

        // Primera fila: TEXTO LIMPIO.
        SDL_Rect rawTextRow = {
            68, 574, 500, 28
        };

        // Segunda fila: RAW ASS.
        SDL_Rect rawAssRow = {
            68, 608, 500, 28
        };

        if (cursorOnText) {
            SDL_SetRenderDrawColor(
                p.renderer, 45, 75, 105, 255
            );

            SDL_RenderFillRect(p.renderer, &rawTextRow);

            SDL_SetRenderDrawColor(
                p.renderer, 100, 190, 255, 255
            );

            SDL_RenderDrawRect(p.renderer, &rawTextRow);
        }

        if (cursorOnAss) {
            SDL_SetRenderDrawColor(
                p.renderer, 45, 75, 105, 255
            );

            SDL_RenderFillRect(p.renderer, &rawAssRow);

            SDL_SetRenderDrawColor(
                p.renderer, 100, 190, 255, 255
            );

            SDL_RenderDrawRect(p.renderer, &rawAssRow);
        }

        drawTextDebugTTF(
            p.renderer,
            "[TEXTO LIMPIO] VER SUBTITULO ACTUAL",
            78, 578, 14,
            cursorOnText ? yellow : white
        );

        drawTextDebugTTF(
            p.renderer,
            "[RAW ASS] VER CADENA ORIGINAL",
            78, 612, 14,
            cursorOnAss ? yellow : white
        );

        drawTextDebugTTF(
            p.renderer,
            "ARRIBA / ABAJO: SELECCIONAR  |  A: CONFIRMAR",
            68, 654, 13, muted
        );
    }

    // =========================================================
    // PESTAÑA 4: DEBUG GENERAL
    // =========================================================
    else if (debug.activeTab == 3) {
        const int leftX = 60;
        const int rightX = 630;
        const int lineHeight = 38;

        int leftY = contentY;
        int rightY = contentY;

        drawTextDebugTTF(
            p.renderer,
            "ESTADO DEL SISTEMA",
            leftX, leftY, 20, blue
        );

        leftY += 42;

        drawDiagnosticInline(
            p.renderer, "ROMFS:", "OK",
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        drawDiagnosticInline(
            p.renderer, "SDL2:", "OK",
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        drawDiagnosticInline(
            p.renderer, "SDL TTF:", "OK",
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        drawDiagnosticInline(
            p.renderer, "Decodificador MPV:", "ACTIVE",
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        drawDiagnosticInline(
            p.renderer, "Estado del reproductor:", debug.state,
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight + 10;

        drawTextDebugTTF(
            p.renderer, "ESTADO DE ERRORES",
            leftX, leftY, 20, blue
        );

        leftY += 42;

        drawDiagnosticInline(
            p.renderer, "Errores detectados:",
            debug.hasError ? "SI" : "NINGUNO",
            leftX, leftY, 18, white, green, red
        );

        leftY += lineHeight;

        if (debug.hasError) {
            drawTextWrappedDebugTTF(
                p.renderer,
                debug.error,
                leftX, leftY, 540, red
            );
        }
        else {
            drawDiagnosticInline(
                p.renderer, "Ultimo estado:", "Sin errores",
                leftX, leftY, 18, white, green, red
            );
        }

        drawTextDebugTTF(
            p.renderer, "MANDO Y ENTRADAS",
            rightX, rightY, 20, blue
        );

        rightY += 42;

        snprintf(
            buf, sizeof(buf), "%016llX",
            (unsigned long long)debug.padButtonsHeld
        );

        drawDiagnosticInline(
            p.renderer, "Botones pulsados:", buf,
            rightX, rightY, 18, white, green, red
        );

        rightY += lineHeight + 10;

        drawTextDebugTTF(
            p.renderer, "JOYSTICK IZQUIERDO",
            rightX, rightY, 20, blue
        );

        rightY += 42;

        snprintf(buf, sizeof(buf), "%d", debug.stickLeftX);

        drawDiagnosticInline(
            p.renderer, "Eje X:", buf,
            rightX, rightY, 18, white, green, red
        );

        rightY += lineHeight;

        snprintf(buf, sizeof(buf), "%d", debug.stickLeftY);

        drawDiagnosticInline(
            p.renderer, "Eje Y:", buf,
            rightX, rightY, 18, white, green, red
        );

        rightY += lineHeight + 10;

        drawTextDebugTTF(
            p.renderer, "CONTROLES DEL DEBUG",
            rightX, rightY, 20, blue
        );

        rightY += 42;

        drawDiagnosticInline(
            p.renderer, "Joystick:", "Mover puntero",
            rightX, rightY, 18, white, green, red
        );

        rightY += lineHeight;

        drawDiagnosticInline(
            p.renderer, "Boton A:", "Seleccionar pestaña",
            rightX, rightY, 18, white, green, red
        );

        rightY += lineHeight;

        drawDiagnosticInline(
            p.renderer, "Boton X:", "Cerrar debug",
            rightX, rightY, 18, white, green, red
        );

        drawTextDebugTTF(
            p.renderer,
            "A: CONFIRMAR PESTAÑA  |  X: CERRAR DEBUG",
            startX, 620, 20, muted
        );
    }

    // =========================================================
    // VISOR MODAL RAW
    // =========================================================
    if (debugRawModalMode != 0) {
        SDL_Rect modalBg = {
            120, 140, 1040, 440
        };

        SDL_SetRenderDrawColor(
            p.renderer, 10, 14, 24, 250
        );

        SDL_RenderFillRect(p.renderer, &modalBg);

        SDL_SetRenderDrawColor(
            p.renderer, 255, 210, 70, 255
        );

        SDL_RenderDrawRect(p.renderer, &modalBg);

        const char* modalTitle =
            (debugRawModalMode == 1)
            ? "INSPECCION: TEXTO LIMPIO DEL SUBTITULO"
            : "INSPECCION: CADENA ORIGINAL (RAW ASS)";

        drawTextDebugTTF(
            p.renderer, modalTitle,
            150, 165, 24, yellow
        );

        std::string modalContent;

        if (debugRawModalMode == 1) {
            modalContent = getSubtitleRawText();
        } else {
            modalContent = getSubtitleRawAss();
        }

        SDL_Rect modalTextClip = {
            150, 220, 980, 290
        };

        SDL_RenderSetClipRect(p.renderer, &modalTextClip);
        drawTextWrappedDebugTTF(
            p.renderer,
            modalContent,
            150, 220, 980, white
        );
        SDL_RenderSetClipRect(p.renderer, nullptr);

        drawTextDebugTTF(
            p.renderer,
            "PULSA A, B O X PARA CERRAR ESTE VISOR",
            150, 535, 20, blue
        );
    }

    SDL_SetRenderDrawBlendMode(
        p.renderer,
        SDL_BLENDMODE_NONE
    );
}

void showErrorScreen(
    PlayerResources& p,
    DebugInfo& debug
) {
    if (!p.renderer)
        return;

    SDL_SetRenderDrawColor(
        p.renderer, 15, 5, 5, 255
    );

    SDL_RenderClear(p.renderer);

    SDL_Color red = {255, 90, 90, 255};
    SDL_Color white = {240, 240, 240, 255};

    drawTextDebugTTF(
        p.renderer, "PLAYER ERROR",
        80, 80, 44, red
    );

    drawTextDebugTTF(
        p.renderer, debug.error,
        80, 160, 24, white
    );

    drawTextDebugTTF(
        p.renderer, "PRESS B TO RETURN TO MENU",
        80, 260, 24, red
    );

    SDL_RenderPresent(p.renderer);
}
