#include "DebugOverlay.h"
#include <SDL2/SDL_ttf.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <string>
#include <algorithm>

extern "C" {
#include <libavutil/error.h>
#include <libavutil/pixdesc.h>
}

extern const std::string& getSubtitleRawText();
extern const std::string& getSubtitleRawAss();

static TTF_Font* fontSmall = nullptr;
static TTF_Font* fontMedium = nullptr;
static TTF_Font* fontLarge = nullptr;
static int trackScrollOffset = 0;

static int debugRawModalMode = 0;

bool isDebugRawModalOpen() {
    return debugRawModalMode != 0;
}

void toggleDebugRawModal(int mode) {
    debugRawModalMode = mode;
}

void scrollDebugTracks(int amount) {
    trackScrollOffset += amount;
    if (trackScrollOffset < 0) trackScrollOffset = 0;
}

void revealDebugTrack(int trackIndex, int totalTracks) {
    const int maxRows = 7;
    if (trackIndex < trackScrollOffset)
        trackScrollOffset = trackIndex;
    else if (trackIndex >= trackScrollOffset + maxRows)
        trackScrollOffset = trackIndex - maxRows + 1;

    const int maxOffset = std::max(0, totalTracks - maxRows);
    trackScrollOffset = std::clamp(trackScrollOffset, 0, maxOffset);
}

bool initFonts() {
    if (TTF_Init() < 0) return false;

    fontSmall = TTF_OpenFont("romfs:/resources/fonts/FiraCode-VariableFont_wght.ttf", 24);
    fontMedium = TTF_OpenFont("romfs:/resources/fonts/FiraCode-VariableFont_wght.ttf", 32);
    fontLarge = TTF_OpenFont("romfs:/resources/fonts/FiraCode-VariableFont_wght.ttf", 44);

    return (fontSmall && fontMedium && fontLarge);
}

void cleanupFonts() {
    if (fontSmall) { TTF_CloseFont(fontSmall); fontSmall = nullptr; }
    if (fontMedium) { TTF_CloseFont(fontMedium); fontMedium = nullptr; }
    if (fontLarge) { TTF_CloseFont(fontLarge); fontLarge = nullptr; }
    TTF_Quit();
}

void drawTextDebugTTF(SDL_Renderer* renderer, const std::string& text, int x, int y, int fontSize, SDL_Color color) {
    if (!renderer || text.empty()) return;

    TTF_Font* selectedFont = fontMedium;
    if (fontSize <= 26) selectedFont = fontSmall;
    else if (fontSize >= 40) selectedFont = fontLarge;

    if (!selectedFont) return;

    SDL_Surface* surface = TTF_RenderUTF8_Blended(selectedFont, text.c_str(), color);
    if (!surface) return;

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    if (texture) {
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        SDL_Rect destRect = {x, y, surface->w, surface->h};
        SDL_RenderCopy(renderer, texture, nullptr, &destRect);
        SDL_DestroyTexture(texture);
    }
    SDL_FreeSurface(surface);
}

static void drawTextWrappedDebugTTF(SDL_Renderer* renderer, const std::string& text, int x, int y, int wrapWidth, SDL_Color color) {
    if (!renderer || text.empty() || !fontSmall) return;

    SDL_Surface* surface = TTF_RenderUTF8_Blended_Wrapped(fontSmall, text.c_str(), color, (Uint32)wrapWidth);
    if (!surface) return;

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    if (texture) {
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        SDL_Rect destRect = {x, y, surface->w, surface->h};
        SDL_RenderCopy(renderer, texture, nullptr, &destRect);
        SDL_DestroyTexture(texture);
    }
    SDL_FreeSurface(surface);
}

void drawSubtitleTTF(SDL_Renderer* renderer, const std::string& text, const SDL_Rect& videoRect) {
    if (!renderer || text.empty() || !fontMedium) return;

    SDL_Color white = {255, 255, 255, 255};
    SDL_Surface* surface = TTF_RenderUTF8_Blended_Wrapped(
        fontMedium, text.c_str(), white, (Uint32)std::max(100, videoRect.w - 80));
    if (!surface) return;

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    if (texture) {
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        int drawW = std::min(surface->w, std::max(100, videoRect.w - 80));
        int drawH = surface->h;
        SDL_Rect dest = {videoRect.x + (videoRect.w - drawW) / 2,
                         videoRect.y + videoRect.h - drawH - 34, drawW, drawH};
        SDL_Rect bg = {dest.x - 12, dest.y - 7, dest.w + 24, dest.h + 14};
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 175);
        SDL_RenderFillRect(renderer, &bg);
        SDL_RenderCopy(renderer, texture, nullptr, &dest);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
        SDL_DestroyTexture(texture);
    }
    SDL_FreeSurface(surface);
}

void setState(DebugInfo& debug, const char* state) {
    strncpy(debug.state, state, sizeof(debug.state) - 1);
    debug.state[sizeof(debug.state) - 1] = '\0';
}

void setError(DebugInfo& debug, const char* message) {
    debug.hasError = true;
    strncpy(debug.error, message, sizeof(debug.error) - 1);
    debug.error[sizeof(debug.error) - 1] = '\0';
}

void setAvError(DebugInfo& debug, const char* message, int error) {
    char avError[AV_ERROR_MAX_STRING_SIZE];
    av_strerror(error, avError, sizeof(avError));
    snprintf(debug.error, sizeof(debug.error), "%s: %s", message, avError);
    debug.hasError = true;
}

void drawDebug(PlayerResources& p, DebugInfo& debug, bool paused) {
    if (!debug.visible || !p.renderer) return;

    SDL_Rect panel = {30, 30, 1220, 660};
    SDL_SetRenderDrawBlendMode(p.renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(p.renderer, 15, 20, 35, 245);
    SDL_RenderFillRect(p.renderer, &panel);
    SDL_SetRenderDrawColor(p.renderer, 60, 150, 210, 255);
    SDL_RenderDrawRect(p.renderer, &panel);

    const SDL_Color white  = {245, 248, 255, 255};
    const SDL_Color blue   = {90, 190, 255, 255};
    const SDL_Color green  = {80, 230, 130, 255};
    const SDL_Color red    = {255, 80, 80, 255};
    const SDL_Color yellow = {255, 210, 70, 255};
    const SDL_Color muted  = {145, 165, 190, 255};

    const int startX = 60;
    drawTextDebugTTF(p.renderer, "MEDIAPLAYER-NX - DEBUG", startX, 48, 32, blue);

    const SDL_Rect tabs[3] = {
        {60, 96, 365, 48},
        {440, 96, 365, 48},
        {820, 96, 365, 48}
    };
    const char* tabNames[3] = {"1: DEBUG", "2: AUDIO / SUBTITULOS", "3: INFO DEL VIDEO"};
    for (int i = 0; i < 3; ++i) {
        const bool selected = (debug.activeTab == i);
        SDL_SetRenderDrawColor(p.renderer,
            selected ? 35 : 25,
            selected ? 95 : 35,
            selected ? 145 : 55,
            255);
        SDL_RenderFillRect(p.renderer, &tabs[i]);
        SDL_SetRenderDrawColor(p.renderer, selected ? 100 : 65,
            selected ? 195 : 100, selected ? 255 : 140, 255);
        SDL_RenderDrawRect(p.renderer, &tabs[i]);
        drawTextDebugTTF(p.renderer, tabNames[i], tabs[i].x + 14, tabs[i].y + 10, 24,
                         selected ? white : muted);
    }

    // Cursor puntero visual dentro del debug
    SDL_Rect cursor = {debug.cursorX - 7, debug.cursorY - 7, 14, 14};
    SDL_SetRenderDrawColor(p.renderer, 255, 230, 90, 255);
    SDL_RenderDrawRect(p.renderer, &cursor);
    SDL_RenderDrawLine(p.renderer, debug.cursorX - 11, debug.cursorY, debug.cursorX + 11, debug.cursorY);
    SDL_RenderDrawLine(p.renderer, debug.cursorX, debug.cursorY - 11, debug.cursorX, debug.cursorY + 11);

    int contentY = 160;
    char buf[256];

    if (debug.activeTab == 0) {
        drawTextDebugTTF(p.renderer, "ESTADO GENERAL Y DIAGNOSTICO", startX, contentY, 24, blue);
        drawTextDebugTTF(p.renderer, "ROMFS: OK", startX, contentY + 55, 24, green);
        drawTextDebugTTF(p.renderer, "SDL2 & SDL_TTF: OK", startX, contentY + 100, 24, green);
        drawTextDebugTTF(p.renderer, "FFMPEG DECODER: ACTIVE", startX, contentY + 145, 24, green);
        snprintf(buf, sizeof(buf), "STATE: %s", debug.state);
        drawTextDebugTTF(p.renderer, buf, startX, contentY + 190, 24, debug.hasError ? red : white);
        snprintf(buf, sizeof(buf), "PAD BUTTONS: %016llX", (unsigned long long)debug.padButtonsHeld);
        drawTextDebugTTF(p.renderer, buf, startX, contentY + 250, 20, yellow);
        snprintf(buf, sizeof(buf), "LEFT STICK: X=%d  Y=%d", debug.stickLeftX, debug.stickLeftY);
        drawTextDebugTTF(p.renderer, buf, startX, contentY + 285, 20, yellow);
        drawTextDebugTTF(p.renderer, "STICK: MOVE POINTER  |  A: SELECT TAB  |  Y: CLOSE", startX, 620, 20, muted);
    }
    else if (debug.activeTab == 1) {
        const int audioCount = (int)p.audioTracks.size();
        const int subtitleCount = (int)p.subtitleTracks.size();
        
        const int totalTrackRows = audioCount + subtitleCount + 3;
        const int maxRows = 7;
        const int trackSpacing = 24;
        if (trackScrollOffset > totalTrackRows - maxRows)
            trackScrollOffset = std::max(0, totalTrackRows - maxRows);

        const int b1Y = contentY + 5;
        SDL_SetRenderDrawColor(p.renderer, 20, 25, 45, 200);
        SDL_Rect b1Box = {50, b1Y, 1160, 195};
        SDL_RenderFillRect(p.renderer, &b1Box);
        SDL_SetRenderDrawColor(p.renderer, 90, 190, 255, 255);
        SDL_RenderDrawRect(p.renderer, &b1Box);

        snprintf(buf, sizeof(buf), "BLOQUE 1: PISTAS (Audio: %d | Subtitulos: %d)", audioCount, subtitleCount);
        drawTextDebugTTF(p.renderer, buf, startX, b1Y + 8, 18, blue);

        SDL_Rect clip = {55, b1Y + 32, 1150, 155};
        SDL_RenderSetClipRect(p.renderer, &clip);
        for (int row = 0; row < maxRows; ++row) {
            const int trackIndex = trackScrollOffset + row;
            if (trackIndex >= totalTrackRows) break;

            const bool isAudio = trackIndex < audioCount;
            const bool isSubtitle = !isAudio && trackIndex < audioCount + subtitleCount;
            const bool isOff = trackIndex == audioCount + subtitleCount;
            const bool isRawText = trackIndex == audioCount + subtitleCount + 1;
            const bool isRawAss = trackIndex == audioCount + subtitleCount + 2;

            if (isRawText || isRawAss) continue;

            const MediaTrack* track = nullptr;
            const char* type = nullptr;
            if (isAudio) {
                track = &p.audioTracks[trackIndex];
                type = "[AUDIO]";
            } else if (isSubtitle) {
                track = &p.subtitleTracks[trackIndex - audioCount];
                type = "[SUB]";
            }

            const bool isCursor = trackIndex == debug.selectedTrackIndex;
            const bool isActive = isAudio
                ? (track->streamIndex == p.selectedAudioTrack)
                : (isSubtitle ? (track->streamIndex == p.selectedSubtitleTrack)
                              : (p.selectedSubtitleTrack < 0 && isOff));

            const int rowY = b1Y + 34 + row * trackSpacing;
            if (isCursor) {
                SDL_Rect selectedRow = {58, rowY - 2, 1134, 22};
                SDL_SetRenderDrawColor(p.renderer, 45, 75, 105, 230);
                SDL_RenderFillRect(p.renderer, &selectedRow);
                SDL_SetRenderDrawColor(p.renderer, 100, 190, 255, 255);
                SDL_RenderDrawRect(p.renderer, &selectedRow);
            }

            if (isOff) {
                snprintf(buf, sizeof(buf), "%s  SUBTITULOS DESACTIVADOS",
                         isActive ? "[ACTIVA]" : (isCursor ? "[ELEGIR]" : "[SUB]"));
            } else {
                const char* language = track->language.empty() ? "und" : track->language.c_str();
                const char* codecName = track->codec.empty() ? "unknown" : track->codec.c_str();
                const char* title = track->title.empty() ? "(sin titulo)" : track->title.c_str();
                const char* rowMarker = isActive ? "[ACTIVA]" : (isCursor ? "[ELEGIR]" : type);
                snprintf(buf, sizeof(buf),
                         "%s  Stream %d   |   Idioma: %.10s   |   Codec: %.14s   |   %.35s",
                         rowMarker, track->streamIndex, language, codecName, title);
            }
            drawTextDebugTTF(p.renderer, buf, startX, b1Y + 35 + row * trackSpacing, 15,
                             isActive ? green : (isCursor ? yellow : white));
        }
        SDL_RenderSetClipRect(p.renderer, nullptr);

        const int rawBlockY = b1Y + 205;
        SDL_SetRenderDrawColor(p.renderer, 25, 35, 55, 200);
        SDL_Rect rawBox = {50, rawBlockY, 1160, 115};
        SDL_RenderFillRect(p.renderer, &rawBox);
        SDL_SetRenderDrawColor(p.renderer, 90, 190, 255, 255);
        SDL_RenderDrawRect(p.renderer, &rawBox);

        drawTextDebugTTF(p.renderer, "BLOQUE 2: [RAW TEXT] Y [RAW ASS]", startX, rawBlockY + 8, 18, blue);
        
        std::string rawT = getSubtitleRawText();
        std::string rawA = getSubtitleRawAss();
        if (rawT.empty()) rawT = "(vacio)";
        if (rawA.empty()) rawA = "(vacio)";
        if (rawT.length() > 65) rawT = rawT.substr(0, 65) + "...";
        if (rawA.length() > 65) rawA = rawA.substr(0, 65) + "...";

        const bool cursorOnText = (debug.selectedTrackIndex == audioCount + subtitleCount + 1);
        const bool cursorOnAss  = (debug.selectedTrackIndex == audioCount + subtitleCount + 2);

        drawTextDebugTTF(p.renderer, (cursorOnText ? "> [RAW TEXT]  " : "  [RAW TEXT]  ") + rawT, startX, rawBlockY + 34, 15, cursorOnText ? yellow : white);
        drawTextDebugTTF(p.renderer, (cursorOnAss  ? "> [RAW ASS]   " : "  [RAW ASS]   ") + rawA, startX, rawBlockY + 58, 15, cursorOnAss ? yellow : white);
        drawTextDebugTTF(p.renderer, "Selecciona una y pulsa [A] para leer la cadena completa.", startX, rawBlockY + 86, 14, muted);

        const int controlsY = rawBlockY + 125;
        SDL_SetRenderDrawColor(p.renderer, 20, 25, 40, 220);
        SDL_Rect ctrlBox = {50, controlsY, 1160, 95};
        SDL_RenderFillRect(p.renderer, &ctrlBox);
        SDL_SetRenderDrawColor(p.renderer, 80, 230, 130, 255);
        SDL_RenderDrawRect(p.renderer, &ctrlBox);

        drawTextDebugTTF(p.renderer, "BLOQUE 3: GUIA DE TECLAS Y CONTROLES", startX, controlsY + 8, 18, green);
        drawTextDebugTTF(p.renderer, "[ARRIBA / ABAJO / STICK]: Mover seleccion  |  [A]: Seleccionar pista o abrir visor [RAW]", startX, controlsY + 36, 15, white);
        drawTextDebugTTF(p.renderer, "[Y]: Cerrar depuracion / visor flotante  |  [B / +]: Volver al menu principal", startX, controlsY + 62, 15, muted);
    }
    else {
        // --- TERCERA PESTAÑA: INFO DEL VÍDEO Y MÉTRICAS + FPS REALES ---
        drawTextDebugTTF(p.renderer, "=== INFORMACION TECNICA Y DECODIFICACION (FFMPEG) ===", startX, contentY, 20, yellow);
        contentY += 35;

        // Visualización de los FPS Reales en pantalla
        snprintf(buf, sizeof(buf), "FPS Reales en pantalla: %d fps", debug.currentFps);
        drawTextDebugTTF(p.renderer, buf, startX, contentY, 18, debug.currentFps >= 55 ? green : yellow);
        contentY += 25;

        snprintf(buf, sizeof(buf), "Codec de video: %s", debug.codec);
        drawTextDebugTTF(p.renderer, buf, startX, contentY, 18, white);
        contentY += 25;

        snprintf(buf, sizeof(buf), "Resolucion de origen: %d x %d", p.width, p.height);
        drawTextDebugTTF(p.renderer, buf, startX, contentY, 18, white);
        contentY += 25;

        if (p.format && p.format->bit_rate > 0) {
            snprintf(buf, sizeof(buf), "Bitrate global del archivo: %d kbps", (int)(p.format->bit_rate / 1000));
            drawTextDebugTTF(p.renderer, buf, startX, contentY, 18, white);
            contentY += 25;
        }

        if (p.decoder) {
            const char* pixFmtName = av_get_pix_fmt_name(p.decoder->pix_fmt);
            snprintf(buf, sizeof(buf), "Formato de pixeles (Pix Fmt): %s", pixFmtName ? pixFmtName : "Desconocido");
            drawTextDebugTTF(p.renderer, buf, startX, contentY, 18, white);
            contentY += 25;

            snprintf(buf, sizeof(buf), "Hilos de decodificacion activos: %d", p.decoder->thread_count);
            drawTextDebugTTF(p.renderer, buf, startX, contentY, 18, white);
            contentY += 25;
        }

        if (p.audioDecoder) {
            snprintf(buf, sizeof(buf), "Audio Sample Rate: %d Hz | Canales: %d", 
                     p.audioDecoder->sample_rate, 
                     p.audioDecoder->ch_layout.nb_channels);
            drawTextDebugTTF(p.renderer, buf, startX, contentY, 18, white);
            contentY += 25;
        }

        snprintf(buf, sizeof(buf), "Frames renderizados totales: %llu", (unsigned long long)debug.frames);
        drawTextDebugTTF(p.renderer, buf, startX, contentY, 18, white);
        contentY += 25;

        snprintf(buf, sizeof(buf), "Tamano del archivo en SD: %ld KB", debug.fileSize / 1024);
        drawTextDebugTTF(p.renderer, buf, startX, contentY, 18, white);
        contentY += 25;

        snprintf(buf, sizeof(buf), "Estado de reproduccion: %s", paused ? "PAUSADA" : "EN CURSO");
        drawTextDebugTTF(p.renderer, buf, startX, contentY, 18, paused ? yellow : green);
        contentY += 30;

        if (debug.hasError) {
            snprintf(buf, sizeof(buf), "ERROR: %.160s", debug.error);
            drawTextDebugTTF(p.renderer, buf, startX, contentY, 18, red);
        }

        drawTextDebugTTF(p.renderer, "A: CONFIRMAR PESTAÑA  |  Y: CERRAR DEBUG", startX, 620, 20, muted);
    }

    if (debugRawModalMode != 0) {
        SDL_Rect modalBg = {120, 140, 1040, 440};
        SDL_SetRenderDrawColor(p.renderer, 10, 14, 24, 250);
        SDL_RenderFillRect(p.renderer, &modalBg);
        SDL_SetRenderDrawColor(p.renderer, 255, 210, 70, 255);
        SDL_RenderDrawRect(p.renderer, &modalBg);

        const char* modalTitle = (debugRawModalMode == 1)
            ? "INSPECCION COMPLETA: TEXTO LIMPIO (RAW TEXT)"
            : "INSPECCION COMPLETA: TEXTO EN BRUTO (RAW ASS)";

        std::string fullContent = (debugRawModalMode == 1)
            ? getSubtitleRawText()
            : getSubtitleRawAss();

        if (fullContent.empty()) {
            fullContent = "(El paquete actual no contiene datos en este campo)";
        }

        drawTextDebugTTF(p.renderer, modalTitle, 150, 165, 24, yellow);
        drawTextWrappedDebugTTF(p.renderer, fullContent, 150, 220, 980, white);
        drawTextDebugTTF(p.renderer, "PULSA A, B O Y PARA CERRAR ESTE VISOR", 150, 535, 20, blue);
    }

    SDL_SetRenderDrawBlendMode(p.renderer, SDL_BLENDMODE_NONE);
}

void showErrorScreen(PlayerResources& p, DebugInfo& debug) {
    if (!p.renderer) return;

    SDL_SetRenderDrawColor(p.renderer, 15, 5, 5, 255);
    SDL_RenderClear(p.renderer);

    SDL_Color red = {255, 90, 90, 255};
    SDL_Color white = {240, 240, 240, 255};

    drawTextDebugTTF(p.renderer, "PLAYER ERROR", 80, 80, 44, red);
    drawTextDebugTTF(p.renderer, debug.error, 80, 160, 24, white);
    drawTextDebugTTF(p.renderer, "PRESS B TO RETURN TO MENU", 80, 260, 24, red);

    SDL_RenderPresent(p.renderer);
}