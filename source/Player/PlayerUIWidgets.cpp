#include "PlayerUIWidgets.h"

#include "DebugOverlay.h"
#include "DrawControls.h"
#include "UIFonts.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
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
    SDL_Rect panel = { 24, 24, std::min(500, outputW - 48), 150 };
    SDL_RenderFillRect(renderer, &panel);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);

    SDL_Color white = { 240, 245, 255, 255 };
    drawTextDebugTTF(renderer, "XPLAYER - MPV", 42, 38, 26, white);
    drawTextDebugTTF(renderer, playback.paused ? "Status: PAUSED" : "Status: PLAYING",
                     42, 78, 20, white);

    char info[160];
    std::snprintf(info, sizeof(info), "Time: %.1f / %.1f s   Speed: %.2fx",
                  playback.timelineOffsetSec, p.durationSeconds, playback.playbackSpeed);
    drawTextDebugTTF(renderer, info, 42, 108, 18, white);

    std::snprintf(info, sizeof(info), "Audio: %d tracks   Subtitles: %d tracks   FPS: %d",
                  static_cast<int>(p.audioTracks.size()),
                  static_cast<int>(p.subtitleTracks.size()),
                  debug.currentFps);
    drawTextDebugTTF(renderer, info, 42, 136, 18, white);
}

void drawProgressTimeline(SDL_Renderer* renderer, int outputW, int outputH,
                          double currentSeconds, double durationSeconds) {
    if (!renderer || outputW <= 0 || outputH <= 0)
        return;

    const int barWidth = std::max(100, static_cast<int>(outputW * 0.65));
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