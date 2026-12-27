#include "PlayerUIWidgets.h"

#include "Config/PlaybackConfig.h"
#include "DebugSupport.h"
#include "DrawControls.h"
#include "UIFonts.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int getVisualActiveTrackIndex(const PlayerResources& p, TrackSelectorType type) {
    if (type == TrackSelectorType::Audio) {
        for (std::size_t i = 0; i < p.audioTracks.size(); ++i) {
            if (p.audioTracks[i].streamIndex == p.selectedAudioTrack)
                return static_cast<int>(i);
        }
    }

    if (type == TrackSelectorType::Subtitle) {
        if (p.selectedSubtitleTrack < 0)
            return 0;

        for (std::size_t i = 0; i < p.subtitleTracks.size(); ++i) {
            if (p.subtitleTracks[i].streamIndex == p.selectedSubtitleTrack)
                return static_cast<int>(i) + 1;
        }
    }

    return 0;
}

std::string getVisualTrackLabel(const PlayerResources& p, TrackSelectorType type, int index) {
    if (type == TrackSelectorType::Subtitle && index == 0)
        return "Disabled";

    const MediaTrack* track = nullptr;
    if (type == TrackSelectorType::Audio) {
        if (index >= 0 && index < static_cast<int>(p.audioTracks.size()))
            track = &p.audioTracks[static_cast<std::size_t>(index)];
    } else if (type == TrackSelectorType::Subtitle) {
        const int trackIndex = index - 1;
        if (trackIndex >= 0 && trackIndex < static_cast<int>(p.subtitleTracks.size()))
            track = &p.subtitleTracks[static_cast<std::size_t>(trackIndex)];
    }

    if (!track)
        return "Unknown track";
    if (!track->title.empty())
        return track->title;
    if (!track->language.empty())
        return track->language;
    return "Track " + std::to_string(index + 1);
}

} // namespace

void formatPlaybackTime(double seconds, char* buffer, std::size_t bufferSize) {
    if (seconds < 0.0)
        seconds = 0.0;

    const int totalSeconds = static_cast<int>(seconds);
    const int hours = totalSeconds / 3600;
    const int minutes = (totalSeconds % 3600) / 60;
    const int secs = totalSeconds % 60;

    if (hours > 0)
        std::snprintf(buffer, bufferSize, "%d:%02d:%02d", hours, minutes, secs);
    else
        std::snprintf(buffer, bufferSize, "%d:%02d", minutes, secs);
}

void resyncOverlayGLState(SDL_Renderer* renderer) {
    if (!renderer)
        return;

    static SDL_Texture* dummyTexture = nullptr;
    if (!dummyTexture) {
        dummyTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                         SDL_TEXTUREACCESS_STATIC, 1, 1);
        if (dummyTexture) {
            const Uint32 transparent = 0;
            SDL_UpdateTexture(dummyTexture, nullptr, &transparent, sizeof(transparent));
        }
    }

    if (dummyTexture) {
        const SDL_Rect onscreenPixel = { 0, 0, 1, 1 };
        SDL_SetTextureBlendMode(dummyTexture, SDL_BLENDMODE_BLEND);
        SDL_RenderCopy(renderer, dummyTexture, nullptr, &onscreenPixel);
    }

    const SDL_Rect offscreen = { -8, -8, 1, 1 };
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
    SDL_RenderFillRect(renderer, &offscreen);
}

void drawMinimalDebugOverlay(SDL_Renderer* renderer, const DebugInfo& debug,
                             const PlaybackState& playback, const PlayerResources& p,
                             int outputW) {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 10, 15, 25, 220);
    SDL_Rect panel = { 24, 24, std::min(1232, std::max(400, outputW - 48)), 226 };
    SDL_RenderFillRect(renderer, &panel);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);

    const SDL_Color white    = { 240, 245, 255, 255 };
    const SDL_Color blue     = { 120, 200, 255, 255 };
    const SDL_Color darkBlue = { 55, 105, 205, 255 };
    const SDL_Color red      = { 255, 110, 110, 255 };
    const SDL_Color green    = { 120, 230, 150, 255 };

    const int titleSize = 40;
    // Título grande a 26 px del borde superior; sufijo 20px más abajo.
    drawTextDebugTTF(renderer, "XPLAYER", 42, 26, titleSize, darkBlue);

    const int suffixX = 42 + measureDebugTextWidth("XPLAYER", titleSize) + 4;
    drawTextDebugTTF(renderer, " - Debug", suffixX, 46, 26, white);

    // Cuatro columnas de hasta cuatro celdas: solo ocupa la franja alta.
    // 15 px de hueco a cada lado de la columna (30 px entre columnas).
    const int columnWidth = (panel.w - 36) / 4;
    const int columnGap = 15;
    const int columnStep = columnWidth + columnGap * 2;
    int column = 0;
    int row = 0;

    auto cellPos = [&]() -> SDL_Rect {
        return { 42 + column * columnStep, 106 + row * 27, 0, 0 };
    };

    auto advanceCell = [&]() {
        ++row;
        if (row >= 4) {
            row = 0;
            ++column;
        }
    };

    // Cabecera en azul y valor en blanco; los estados especiales pueden
    // pedir otro color para el valor.
    auto drawValueCell = [&](const char* label, const char* value,
                             SDL_Color valueColor) {
        const SDL_Rect pos = cellPos();
        drawDebugLabelValue(renderer, label, value, pos.x, pos.y, 18, blue, valueColor);
        advanceCell();
    };
    auto cell = [&](const char* label, const char* value) {
        drawValueCell(label, value, white);
    };

    auto hasValue = [](const char* value) {
        return value && value[0] &&
               std::strcmp(value, "PENDIENTE") != 0 &&
               std::strcmp(value, "UNKNOWN") != 0 &&
               std::strcmp(value, "NINGUNO") != 0 &&
               std::strcmp(value, "Nothing") != 0 &&
               std::strcmp(value, "No error") != 0 &&
               std::strcmp(value, "No disponible") != 0;
    };

    char info[192];

    // Columna 1: estado de la reproduccion.
    cell("Status:", playback.paused ? "PAUSED" : "PLAYING");

    std::snprintf(info, sizeof(info), "%.1f/%.1f",
                  playback.timelineOffsetSec, p.durationSeconds);
    cell("Time:", info);

    std::snprintf(info, sizeof(info), "%.2fx", playback.playbackSpeed);
    cell("Speed:", info);

    if (playback.muted) {
        drawValueCell("Volume:", "MUTED", red);
    } else {
        std::snprintf(info, sizeof(info), "%d%%",
                      static_cast<int>(std::lround(playback.volumeLevel * 100.0f)));
        cell("Volume:", info);
    }

    // Columna 2: controles y rendimiento.
    std::snprintf(info, sizeof(info), "%d%%",
                  static_cast<int>(std::lround(playback.brightnessLevel * 100.0f)));
    cell("Brightness:", info);

    cell("Locked:", playback.screenLocked ? "YES" : "NO");

    std::snprintf(info, sizeof(info), "%d", debug.currentFps);
    cell("UI FPS:", info);

    if (debug.mpvFps > 0.0f) {
        std::snprintf(info, sizeof(info), "%.3f", debug.mpvFps);
        cell("Video FPS:", info);
    } else {
        cell("Video FPS:", "No disp.");
    }

    // Columna 3: decodificacion. El codec se reparte en dos lineas.
    if (hasValue(debug.mpvHwdec)) {
        cell("hwdec:", debug.mpvHwdec);
    } else {
        cell("hwdec:", "No disp.");
    }

    if (debug.mpvWidth > 0 && debug.mpvHeight > 0) {
        std::snprintf(info, sizeof(info), "%d x %d",
                      debug.mpvWidth, debug.mpvHeight);
        cell("Res:", info);
    } else {
        cell("Res:", "No disp.");
    }

    {
        const bool codecAvailable = hasValue(debug.mpvCodec);

        const std::string codecValue = codecAvailable
            ? std::string(debug.mpvCodec)
            : std::string("No disp.");

        // Misma fuente que el resto del panel. Se ajusta por palabras al
        // ancho real de la columna; si no caben dos lineas, se usa una
        // tercera (el panel ya tiene altura para ella).
        const int maxWidth = columnWidth - columnGap;
        const int firstMax = std::max(
            40,
            maxWidth - measureDebugTextWidth("Codec:") - 8
        );

        std::vector<std::string> codecLines;
        std::string current;
        std::size_t i = 0;

        while (i < codecValue.size()) {
            const std::size_t spaceStart = i;

            while (i < codecValue.size() && codecValue[i] == ' ')
                ++i;

            if (i >= codecValue.size())
                break;

            const std::string sep =
                codecValue.substr(spaceStart, i - spaceStart);

            std::size_t j = i;
            while (j < codecValue.size() && codecValue[j] != ' ')
                ++j;

            const std::string word = codecValue.substr(i, j - i);
            i = j;

            const std::string glue = current.empty()
                ? std::string()
                : (sep.empty() ? std::string(" ") : sep);
            const std::string candidate = current + glue + word;
            const int budget = codecLines.empty() ? firstMax : maxWidth;

            if (!current.empty() &&
                measureDebugTextWidth(candidate.c_str()) > budget) {

                codecLines.push_back(current);
                current = word;
            } else {
                current = candidate;
            }
        }

        if (!current.empty())
            codecLines.push_back(current);

        if (codecLines.size() > 3)
            codecLines.resize(3);

        const SDL_Rect pos = cellPos();

        if (!codecLines.empty()) {
            drawDebugLabelValue(
                renderer, "Codec:", codecLines[0].c_str(),
                pos.x, pos.y, 18, blue, white);
        }

        advanceCell();

        for (std::size_t line = 1; line < codecLines.size() && line < 3; ++line) {
            drawTextDebugTTF(
                renderer,
                codecLines[line],
                pos.x,
                pos.y + static_cast<int>(line) * 27,
                18,
                white
            );
        }

        advanceCell();
    }

    // Al ocupar el codec dos lineas, Audio pasa a ser la primera celda
    // de la columna 4.
    {
        const int total = static_cast<int>(p.audioTracks.size());
        const int active = getVisualActiveTrackIndex(p, TrackSelectorType::Audio) + 1;
        std::snprintf(info, sizeof(info), "%d / %d", active, total);
        cell("Audio:", info);
    }

    // Columna 4: audio, subtitulos y errores.
    {
        const int total = static_cast<int>(p.subtitleTracks.size());
        const int active = getVisualActiveTrackIndex(p, TrackSelectorType::Subtitle);
        if (active == 0)
            std::snprintf(info, sizeof(info), "OFF / %d", total);
        else
            std::snprintf(info, sizeof(info), "%d / %d", active, total);
        cell("Sub:", info);
    }

    if (debug.hasError || hasValue(debug.mpvLastError)) {
        std::snprintf(info, sizeof(info), "%.12s",
                      debug.hasError ? debug.error : debug.mpvLastError);
        drawValueCell("Error:", info, red);
    } else {
        // mpvLastError trae "Nothing" cuando no se ha producido ningun error:
        // se muestra tal cual, en verde, sin inventar el mensaje aqui.
        char errorText[32];
        std::snprintf(errorText, sizeof(errorText), "%.24s",
                      debug.mpvLastError[0] != '\0'
                          ? debug.mpvLastError
                          : "Nothing");

        const SDL_Rect pos = cellPos();
        drawDebugLabelValue(renderer, "Error", errorText,
                            pos.x, pos.y, 18, white, green);
        advanceCell();
    }
}

void drawProgressTimeline(SDL_Renderer* renderer, int outputW, int outputH,
                          double currentSeconds, double durationSeconds) {
    if (!renderer || outputW <= 0 || outputH <= 0)
        return;

    const int barWidth = std::max(100, static_cast<int>(
        (double)outputW * playbackHudWidthFactor() / 100.0));
    const int barHeight = 12;
    const int barX = (outputW - barWidth) / 2;
    const int barY = outputH - 95;

    double progress = 0.0;
    if (durationSeconds > 0.0 && std::isfinite(durationSeconds))
        progress = std::clamp(currentSeconds / durationSeconds, 0.0, 1.0);

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(renderer, 48, 54, 68, 255);
    for (int y = 0; y < barHeight; ++y)
        SDL_RenderDrawLine(renderer, barX, barY + y, barX + barWidth - 1, barY + y);

    const int filledWidth = (durationSeconds > 0.0)
        ? std::clamp(static_cast<int>(std::lround(barWidth * progress)), 3, barWidth)
        : 3;

    SDL_SetRenderDrawColor(renderer, 0, 165, 255, 255);
    for (int y = 0; y < barHeight; ++y)
        SDL_RenderDrawLine(renderer, barX, barY + y, barX + filledWidth - 1, barY + y);

    const int thumbX = std::clamp(
        barX + static_cast<int>(std::lround(barWidth * progress)),
        barX, barX + barWidth - 1);

    SDL_SetRenderDrawColor(renderer, 245, 250, 255, 255);
    SDL_Rect thumb = { thumbX - 5, barY - 5, 10, barHeight + 10 };
    SDL_RenderFillRect(renderer, &thumb);
}

void drawPlaybackFocusFrame(SDL_Renderer* renderer, int x, int y,
                            bool speedControl, bool wideControl) {
    if (!renderer)
        return;

    const SDL_Rect frame = speedControl
        ? SDL_Rect{ x - 8, y - 5, 70, 44 }
        : (wideControl
            ? SDL_Rect{ x - 12, y - 8, 56, 48 }
            : SDL_Rect{ x - 8, y - 8, 48, 48 });

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 145, 255, 255);
    for (int i = 0; i < 3; ++i) {
        SDL_Rect outline = { frame.x - i, frame.y - i, frame.w + i * 2, frame.h + i * 2 };
        SDL_RenderDrawRect(renderer, &outline);
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}

void drawCircularPlaybackFocusFrame(SDL_Renderer* renderer, int centerX,
                                    int centerY, bool adjustMode) {
    if (!renderer)
        return;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    if (adjustMode)
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    else
        SDL_SetRenderDrawColor(renderer, 0, 145, 255, 255);

    for (int i = 0; i < 3; ++i) {
        SDL_Rect outline = { centerX - 60 - i, centerY - 60 - i, 120 + i * 2, 120 + i * 2 };
        SDL_RenderDrawRect(renderer, &outline);
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}

void drawTrackSelectorUI(PlayerResources& p) {
    const TrackSelectorType type = getTrackSelectorType();
    if (type == TrackSelectorType::None)
        return;

    const int count = getTrackSelectorCount(p);
    if (count <= 0)
        return;

    std::vector<std::string> labels;
    labels.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i)
        labels.push_back(getVisualTrackLabel(p, type, i));

    drawTrackSelectorWindow(p.renderer, type == TrackSelectorType::Audio,
                            labels, getTrackSelectorIndex(),
                            getVisualActiveTrackIndex(p, type));
}