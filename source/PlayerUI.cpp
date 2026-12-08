
#include "PlayerUI.h"

#include "DebugOverlay.h"
#include "UIFonts.h"
#include "DrawControls.h"

#include <SDL2/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

// ------------------------------------------------------------
// FORMATO DE TIEMPO
// ------------------------------------------------------------

static void formatTime(
    double seconds,
    char* buffer,
    size_t bufferSize
) {
    if (seconds < 0.0)
        seconds = 0.0;

    const int totalSeconds = static_cast<int>(seconds);
    const int hours = totalSeconds / 3600;
    const int minutes = (totalSeconds % 3600) / 60;
    const int secs = totalSeconds % 60;

    if (hours > 0) {
        snprintf(
            buffer,
            bufferSize,
            "%d:%02d:%02d",
            hours,
            minutes,
            secs
        );
    } else {
        snprintf(
            buffer,
            bufferSize,
            "%d:%02d",
            minutes,
            secs
        );
    }
}

// ------------------------------------------------------------
// CAPTURAS DE PANTALLA
// ------------------------------------------------------------

static void saveScreenshot(
    SDL_Renderer* renderer,
    int width,
    int height
) {
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(
        0,
        width,
        height,
        32,
        SDL_PIXELFORMAT_RGBA32
    );

    if (!surface)
        return;

    if (SDL_RenderReadPixels(
            renderer,
            nullptr,
            SDL_PIXELFORMAT_RGBA32,
            surface->pixels,
            surface->pitch
        ) == 0) {

        char filename[128];

        snprintf(
            filename,
            sizeof(filename),
            "/smea/screenshot_%u.bmp",
            static_cast<unsigned int>(SDL_GetTicks())
        );

        SDL_SaveBMP(surface, filename);
    }

    SDL_FreeSurface(surface);
}

// ------------------------------------------------------------
// SINCRONIZACIÓN DEL ESTADO SDL / OPENGL
// ------------------------------------------------------------

static void resyncOverlayGLState(SDL_Renderer* renderer) {
    if (!renderer)
        return;

    static SDL_Texture* dummyTexture = nullptr;

    if (!dummyTexture) {
        dummyTexture = SDL_CreateTexture(
            renderer,
            SDL_PIXELFORMAT_ARGB8888,
            SDL_TEXTUREACCESS_STATIC,
            1,
            1
        );

        if (dummyTexture) {
            const Uint32 transparent = 0;

            SDL_UpdateTexture(
                dummyTexture,
                nullptr,
                &transparent,
                sizeof(transparent)
            );
        }
    }

    if (dummyTexture) {
        const SDL_Rect onscreenPixel = {
            0, 0, 1, 1
        };

        SDL_SetTextureBlendMode(
            dummyTexture,
            SDL_BLENDMODE_BLEND
        );

        SDL_RenderCopy(
            renderer,
            dummyTexture,
            nullptr,
            &onscreenPixel
        );
    }

    const SDL_Rect offscreen = {
        -8, -8, 1, 1
    };

    SDL_SetRenderDrawBlendMode(
        renderer,
        SDL_BLENDMODE_NONE
    );

    SDL_SetRenderDrawColor(
        renderer,
        0, 0, 0, 0
    );

    SDL_RenderFillRect(
        renderer,
        &offscreen
    );
}

// ------------------------------------------------------------
// DEPURACIÓN MÍNIMA
// ------------------------------------------------------------

static void drawMinimalDebugOverlay(
    SDL_Renderer* renderer,
    const DebugInfo& debug,
    const PlaybackState& playback,
    const PlayerResources& p,
    int outputW
) {
    SDL_SetRenderDrawBlendMode(
        renderer,
        SDL_BLENDMODE_BLEND
    );

    SDL_SetRenderDrawColor(
        renderer,
        10, 15, 25, 220
    );

    SDL_Rect panel = {
        24,
        24,
        std::min(500, outputW - 48),
        150
    };

    SDL_RenderFillRect(
        renderer,
        &panel
    );

    SDL_SetRenderDrawBlendMode(
        renderer,
        SDL_BLENDMODE_NONE
    );

    SDL_Color white = {
        240, 245, 255, 255
    };

    drawTextDebugTTF(
        renderer,
        "XPLAYER - MPV",
        42,
        38,
        26,
        white
    );

    drawTextDebugTTF(
        renderer,
        playback.paused
            ? "Estado: PAUSA"
            : "Estado: REPRODUCIENDO",
        42,
        78,
        20,
        white
    );

    char info[160];

    snprintf(
        info,
        sizeof(info),
        "Tiempo: %.1f / %.1f s   Velocidad: %.2fx",
        playback.timelineOffsetSec,
        p.durationSeconds,
        playback.playbackSpeed
    );

    drawTextDebugTTF(
        renderer,
        info,
        42,
        108,
        18,
        white
    );

    snprintf(
        info,
        sizeof(info),
        "Audio: %d pistas   Subtitulos: %d pistas   FPS: %d",
        static_cast<int>(p.audioTracks.size()),
        static_cast<int>(p.subtitleTracks.size()),
        debug.currentFps
    );

    drawTextDebugTTF(
        renderer,
        info,
        42,
        136,
        18,
        white
    );
}

// ------------------------------------------------------------
// TIMELINE
// ------------------------------------------------------------

static void drawProgressTimeline(
    SDL_Renderer* renderer,
    int outputW,
    int outputH,
    double currentSeconds,
    double durationSeconds
) {
    if (!renderer || outputW <= 0 || outputH <= 0)
        return;

    const int barWidth = std::max(
        100,
        static_cast<int>(outputW * 0.65)
    );

    const int barHeight = 12;
    const int barX = (outputW - barWidth) / 2;
    const int barY = outputH - 95;

    double progress = 0.0;

    if (durationSeconds > 0.0 &&
        std::isfinite(durationSeconds)) {

        progress = std::clamp(
            currentSeconds / durationSeconds,
            0.0,
            1.0
        );
    }

    SDL_SetRenderDrawBlendMode(
        renderer,
        SDL_BLENDMODE_NONE
    );

    SDL_SetRenderDrawColor(
        renderer,
        48, 54, 68, 255
    );

    for (int y = 0; y < barHeight; ++y) {
        SDL_RenderDrawLine(
            renderer,
            barX,
            barY + y,
            barX + barWidth - 1,
            barY + y
        );
    }

    const int filledWidth = (durationSeconds > 0.0)
        ? std::clamp(
            static_cast<int>(
                std::lround(barWidth * progress)
            ),
            3,
            barWidth
        )
        : 3;

    SDL_SetRenderDrawColor(
        renderer,
        0, 165, 255, 255
    );

    for (int y = 0; y < barHeight; ++y) {
        SDL_RenderDrawLine(
            renderer,
            barX,
            barY + y,
            barX + filledWidth - 1,
            barY + y
        );
    }

    const int thumbX = std::clamp(
        barX + static_cast<int>(
            std::lround(barWidth * progress)
        ),
        barX,
        barX + barWidth - 1
    );

    SDL_SetRenderDrawColor(
        renderer,
        245, 250, 255, 255
    );

    SDL_Rect thumb = {
        thumbX - 5,
        barY - 5,
        10,
        barHeight + 10
    };

    SDL_RenderFillRect(
        renderer,
        &thumb
    );
}

// ------------------------------------------------------------
// SELECTOR VISUAL DE PISTAS
// ------------------------------------------------------------

static int getVisualActiveTrackIndex(
    const PlayerResources& p,
    TrackSelectorType type
) {
    if (type == TrackSelectorType::Audio) {
        for (size_t i = 0; i < p.audioTracks.size(); ++i) {
            if (p.audioTracks[i].streamIndex ==
                p.selectedAudioTrack) {

                return static_cast<int>(i);
            }
        }
    }

    if (type == TrackSelectorType::Subtitle) {
        if (p.selectedSubtitleTrack < 0)
            return 0;

        for (size_t i = 0; i < p.subtitleTracks.size(); ++i) {
            if (p.subtitleTracks[i].streamIndex ==
                p.selectedSubtitleTrack) {

                return static_cast<int>(i) + 1;
            }
        }
    }

    return 0;
}

static std::string getVisualTrackLabel(
    const PlayerResources& p,
    TrackSelectorType type,
    int index
) {
    if (type == TrackSelectorType::Subtitle && index == 0)
        return "Desactivados";

    const MediaTrack* track = nullptr;

    if (type == TrackSelectorType::Audio) {
        if (index >= 0 &&
            index < static_cast<int>(p.audioTracks.size())) {

            track = &p.audioTracks[
                static_cast<size_t>(index)
            ];
        }
    } else if (type == TrackSelectorType::Subtitle) {
        const int trackIndex = index - 1;

        if (trackIndex >= 0 &&
            trackIndex < static_cast<int>(p.subtitleTracks.size())) {

            track = &p.subtitleTracks[
                static_cast<size_t>(trackIndex)
            ];
        }
    }

    if (!track)
        return "Pista desconocida";

    if (!track->title.empty())
        return track->title;

    if (!track->language.empty())
        return track->language;

    return "Pista " + std::to_string(index + 1);
}

static void drawTrackSelectorUI(PlayerResources& p) {
    const TrackSelectorType type = getTrackSelectorType();

    if (type == TrackSelectorType::None)
        return;

    const int count = getTrackSelectorCount(p);

    if (count <= 0)
        return;

    std::vector<std::string> labels;
    labels.reserve(static_cast<size_t>(count));

    for (int i = 0; i < count; ++i) {
        labels.push_back(
            getVisualTrackLabel(p, type, i)
        );
    }

    drawTrackSelectorWindow(
        p.renderer,
        type == TrackSelectorType::Audio,
        labels,
        getTrackSelectorIndex(),
        getVisualActiveTrackIndex(p, type)
    );
}

// ------------------------------------------------------------
// RENDERIZADO COMPLETO DE LA INTERFAZ
// ------------------------------------------------------------

bool renderPlayerUI(
    PlayerResources& p,
    DebugInfo& debug,
    PlaybackState& playback,
    int outputW,
    int outputH
) {
    if (!p.renderer || outputW <= 0 || outputH <= 0)
        return false;

    const Uint32 now = SDL_GetTicks();

    // Recuperar el estado de SDL después del renderizado MPV/OpenGL.

    resyncOverlayGLState(p.renderer);

    SDL_RenderSetViewport(
        p.renderer,
        nullptr
    );

    SDL_RenderSetClipRect(
        p.renderer,
        nullptr
    );

    // --------------------------------------------------------
    // BRILLO
    // --------------------------------------------------------

    const float brightness = std::clamp(
        playback.brightnessLevel,
        0.0f,
        1.0f
    );

    if (brightness < 0.999f) {
        const Uint8 overlayAlpha = static_cast<Uint8>(
            std::lround(
                (1.0f - brightness) * 255.0f
            )
        );

        if (overlayAlpha > 0) {
            SDL_SetRenderDrawBlendMode(
                p.renderer,
                SDL_BLENDMODE_BLEND
            );

            SDL_SetRenderDrawColor(
                p.renderer,
                0, 0, 0, overlayAlpha
            );

            SDL_RenderFillRect(
                p.renderer,
                nullptr
            );

            SDL_SetRenderDrawBlendMode(
                p.renderer,
                SDL_BLENDMODE_NONE
            );
        }
    }

    // --------------------------------------------------------
    // TEMPORIZADORES
    // --------------------------------------------------------

    if (playback.barVisible &&
        now - playback.barLastInteractionTime > 3000) {

        playback.barVisible = false;
    }

    const double elapsedSec = std::max(
        0.0,
        playback.timelineOffsetSec
    );

    const double totalSec = std::max(
        0.0,
        p.durationSeconds
    );

    const int barWidth = static_cast<int>(
        outputW * 0.65
    );

    const int barX = (outputW - barWidth) / 2;
    const int barY = outputH - 95;

    // --------------------------------------------------------
    // BARRA DE CONTROLES
    // --------------------------------------------------------

    if (playback.barVisible) {
        char currentText[32];
        char totalText[32];

        formatTime(
            elapsedSec,
            currentText,
            sizeof(currentText)
        );

        formatTime(
            totalSec,
            totalText,
            sizeof(totalText)
        );

        const SDL_Color textColor = {
            255, 255, 255, 255
        };

        const int timeGap = 24;
        const int timeY = barY - 12;

        drawUITextRightAligned(
            p.renderer,
            currentText,
            barX - timeGap,
            timeY,
            24,
            textColor
        );

        drawUIText(
            p.renderer,
            totalText,
            barX + barWidth + timeGap,
            timeY,
            24,
            textColor
        );

        const int centerX = outputW / 2;
        const int buttonY = barY + 49;
        const int iconSize = 32;

        const SDL_Color iconColor = {
            255, 255, 255, 255
        };

        const bool hasMultiAudio =
            p.audioTracks.size() > 1;

        const bool hasSubtitles =
            !p.subtitleTracks.empty();

        const int playX = centerX - 21;
        const int rewindX = playX - 60;
        const int startX = playX - 120;
        const int speedX = playX - 180;

        const int audioX = hasMultiAudio
            ? playX - 240
            : -999;

        const int forwardX = playX + 60;
        const int endX = playX + 120;
        const int screenshotX = playX + 180;

        const int subtitleX = hasSubtitles
            ? playX + 240
            : -999;

        if (hasMultiAudio) {
            drawAudioTrackIcon(
                p.renderer,
                audioX,
                buttonY,
                iconSize,
                iconSize,
                iconColor
            );
        }

        char speedText[16];

        snprintf(
            speedText,
            sizeof(speedText),
            "%.1fx",
            playback.playbackSpeed
        );

        drawUIText(
            p.renderer,
            speedText,
            speedX,
            buttonY + 4,
            20,
            textColor
        );

        drawJumpStartIcon(
            p.renderer,
            startX,
            buttonY,
            iconSize,
            iconSize,
            iconColor
        );

        drawRewindIcon(
            p.renderer,
            rewindX,
            buttonY,
            iconSize,
            iconSize,
            iconColor
        );

        if (playback.paused) {
            drawTriangleRight(
                p.renderer,
                playX + iconSize / 4,
                buttonY,
                iconSize,
                iconSize,
                iconColor
            );
        } else {
            drawPauseIcon(
                p.renderer,
                playX,
                buttonY,
                iconSize,
                iconSize,
                iconColor
            );
        }

        drawForwardIcon(
            p.renderer,
            forwardX,
            buttonY,
            iconSize,
            iconSize,
            iconColor
        );

        drawJumpEndIcon(
            p.renderer,
            endX,
            buttonY,
            iconSize,
            iconSize,
            iconColor
        );

        drawCameraIcon(
            p.renderer,
            screenshotX,
            buttonY,
            iconSize,
            iconSize,
            iconColor
        );

        if (hasSubtitles) {
            drawSubTrackIcon(
                p.renderer,
                subtitleX,
                buttonY,
                iconSize,
                iconSize,
                iconColor
            );
        }

        drawProgressTimeline(
            p.renderer,
            outputW,
            outputH,
            elapsedSec,
            totalSec
        );
    }

    // --------------------------------------------------------
    // NOTIFICACIONES
    // --------------------------------------------------------

    if (!playback.trackNotificationText.empty()) {
        if (now - playback.trackNotificationTimer < 2000) {
            const SDL_Color textColor = {
                255, 255, 255, 255
            };

            const bool lockNotification =
                playback.trackNotificationText ==
                    "Pantalla Bloqueada (Tactil)" ||
                playback.trackNotificationText ==
                    "Pantalla Desbloqueada";

            const int notificationY = playback.barVisible
                ? barY - 25 - (lockNotification ? 30 : 0)
                : outputH - 150;

            drawUIText(
                p.renderer,
                playback.trackNotificationText.c_str(),
                outputW / 2 - 160,
                notificationY,
                28,
                textColor
            );
        } else {
            playback.trackNotificationText.clear();
        }
    }

    // --------------------------------------------------------
    // CONTROLES CIRCULARES DE VOLUMEN Y BRILLO
    // --------------------------------------------------------

    if (playback.isDraggingVolume ||
        (playback.volumeBarTimer > 0 &&
         now - playback.volumeBarTimer < 2000)) {

        drawCircularControl(
            p.renderer,
            100,
            outputH / 2,
            52,
            playback.volumeLevel,
            true,
            { 255, 255, 255, 255 }
        );
    }

    if (playback.isDraggingBrightness ||
        (playback.brightnessBarTimer > 0 &&
         now - playback.brightnessBarTimer < 2000)) {

        drawCircularControl(
            p.renderer,
            outputW - 100,
            outputH / 2,
            52,
            playback.brightnessLevel,
            false,
            { 255, 255, 255, 255 }
        );
    }

    // --------------------------------------------------------
    // SELECTOR DE PISTAS Y DEPURACIÓN
    // --------------------------------------------------------

    drawTrackSelectorUI(p);

    if (debug.displayMode == 1) {
        drawMinimalDebugOverlay(
            p.renderer,
            debug,
            playback,
            p,
            outputW
        );
    } else if (debug.displayMode == 2) {
        drawDebug(
            p,
            debug,
            playback.paused
        );
    }

    // --------------------------------------------------------
    // CAPTURAS
    // --------------------------------------------------------

    if (playback.triggerScreenshot) {
        saveScreenshot(
            p.renderer,
            outputW,
            outputH
        );

        playback.triggerScreenshot = false;

        playback.trackNotificationText =
            "Captura guardada en SD";

        playback.trackNotificationTimer =
            SDL_GetTicks();
    }

    // --------------------------------------------------------
    // CANDADO
    // --------------------------------------------------------

    drawLockControl(
        p.renderer,
        outputW,
        playback.lockIconVisible,
        playback.screenLocked,
        playback.lockIconLastInteractionTime,
        playback.lockIconHideDelay
    );

    // --------------------------------------------------------
    // PRESENTAR INTERFAZ
    // --------------------------------------------------------

    SDL_RenderPresent(p.renderer);

    return true;
}
