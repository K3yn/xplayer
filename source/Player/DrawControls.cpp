#include "Player/TrackLayout.h"
#include "DrawControls.h"
#include "UIFonts.h"
#include "DebugSupport.h"
#include "Config/PlaybackConfig.h"

#include <cmath>
#include <cstdio>
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace {
constexpr int kSpeedRowHeight = 38;
constexpr int kSpeedRowGap = 4;
constexpr int kSpeedPadX = 12;
constexpr int kSpeedPadY = 10;
constexpr int kSpeedPanelWidth = 132;
constexpr int kAspectRowHeight = 36;
constexpr int kAspectRowGap = 4;
constexpr int kAspectPadX = 10;
constexpr int kAspectPadY = 10;
constexpr int kAspectPanelWidth = 104;
constexpr std::size_t kMaxTrackLabelChars = 24;

std::string formatTrackLabelMax26(const std::string& label) {
    if (label.size() <= kMaxTrackLabelChars)
        return label;

    if (kMaxTrackLabelChars <= 3)
        return std::string(kMaxTrackLabelChars, '.');

    return label.substr(0, kMaxTrackLabelChars - 3) + "...";
}
} // namespace

// Funciones auxiliares para dibujar triángulos.
void drawTriangleRight(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    int halfH = h / 2;

    for (int i = 0; i < h; i++) {
        int currentWidth = (i <= halfH) ? (i * w) / halfH : ((h - i) * w) / halfH;
        SDL_RenderDrawLine(renderer, x, y + i, x + currentWidth, y + i);
    }
}

static void drawTriangleLeft(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    int halfH = h / 2;

    for (int i = 0; i < h; i++) {
        int currentWidth = (i <= halfH) ? (i * w) / halfH : ((h - i) * w) / halfH;
        SDL_RenderDrawLine(renderer, x + w - currentWidth, y + i, x + w, y + i);
    }
}

void drawJumpStartIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_Rect bar = { x, y, 4, h };
    SDL_RenderFillRect(renderer, &bar);
    drawTriangleLeft(renderer, x + 6, y, w - 6, h, color);
}

void drawJumpEndIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    int halfW = w - 6;
    drawTriangleRight(renderer, x, y, halfW, h, color);
    SDL_Rect bar = { x + w - 4, y, 4, h };
    SDL_RenderFillRect(renderer, &bar);
}

void drawPauseIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_Rect bar1 = { x, y, w / 3 - 2, h };
    SDL_Rect bar2 = { x + (w * 2 / 3), y, w / 3 - 2, h };
    SDL_RenderFillRect(renderer, &bar1);
    SDL_RenderFillRect(renderer, &bar2);
}

void drawRewindIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color) {
    int halfW = w / 2 - 2;
    drawTriangleLeft(renderer, x, y, halfW, h, color);
    drawTriangleLeft(renderer, x + halfW + 4, y, halfW, h, color);
}

void drawForwardIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color) {
    int halfW = w / 2 - 2;
    drawTriangleRight(renderer, x, y, halfW, h, color);
    drawTriangleRight(renderer, x + halfW + 4, y, halfW, h, color);
}

void drawAudioTrackIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color) {
    if (!renderer || w <= 4 || h <= 4)
        return;

    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);

    // Patrón de alturas relativas (0.25 a 1.0) para simular una onda de audio
    static const float kHeights[] = {
        0.45f, 0.75f, 0.55f, 1.00f, 0.70f, 0.45f,
        0.35f, 0.50f, 0.75f, 1.00f, 0.55f, 0.75f, 0.45f
    };
    constexpr int kBarCount = static_cast<int>(sizeof(kHeights) / sizeof(kHeights[0]));

    const int cy = y + h / 2;
    const int maxBarH = std::max(4, h - 2);
    const int barW = std::max(2, w / (kBarCount * 2));
    const int totalW = kBarCount * barW + (kBarCount - 1) * barW;
    const int startX = x + (w - totalW) / 2;

    for (int i = 0; i < kBarCount; ++i) {
        const int barH = std::max(2, static_cast<int>(std::round(maxBarH * kHeights[i])));
        const int bx = startX + i * (barW * 2);
        const int by = cy - barH / 2;
        SDL_Rect bar = { bx, by, barW, barH };
        SDL_RenderFillRect(renderer, &bar);
    }
}

void drawSubTrackIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_Rect bubble = { x, y + 4, w, h - 10 };
    SDL_RenderDrawRect(renderer, &bubble);
    SDL_RenderDrawLine(renderer, x + 8, y + h - 6, x + 12, y + h - 2);
    SDL_RenderDrawLine(renderer, x + 12, y + h - 2, x + 16, y + h - 6);
}

void drawCameraIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_Rect body = { x, y + 6, w, h - 10 };
    SDL_RenderDrawRect(renderer, &body);

    int cx = x + w / 2;
    int cy = y + h / 2 + 1;

    SDL_RenderDrawPoint(renderer, cx, cy);
    SDL_RenderDrawPoint(renderer, cx - 1, cy);
    SDL_RenderDrawPoint(renderer, cx + 1, cy);
    SDL_RenderDrawPoint(renderer, cx, cy - 1);
    SDL_RenderDrawPoint(renderer, cx, cy + 1);
}

void drawLockIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color, bool locked) {
    if (!renderer || w <= 2 || h <= 2)
        return;

    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_Rect outer = { x, y, w, h };
    SDL_RenderDrawRect(renderer, &outer);

    if (locked) {
        const int innerW = w / 2;
        const int innerH = h / 2;
        SDL_Rect inner = {
            x + (w - innerW) / 2,
            y + (h - innerH) / 2,
            innerW,
            innerH
        };
        SDL_RenderFillRect(renderer, &inner);
    }
}

void drawLockControl(SDL_Renderer* renderer, int outputW,
                     bool& visible, bool locked,
                     Uint32& lastInteractionTime, Uint32 hideDelay) {
    if (!renderer || outputW <= 0)
        return;

    const Uint32 now = SDL_GetTicks();

    if (visible && now - lastInteractionTime >= hideDelay) {
        visible = false;
    }

    if (visible) {
        SDL_BlendMode previousBlendMode = SDL_BLENDMODE_NONE;
        SDL_GetRenderDrawBlendMode(renderer, &previousBlendMode);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 10, 15, 25, 190);

        SDL_Rect backdrop = { outputW - 64, 10, 48, 48 };
        SDL_RenderFillRect(renderer, &backdrop);

        drawLockIcon(renderer, outputW - 56, 18, 32, 32,
                     {255, 255, 255, 255}, locked);

        SDL_SetRenderDrawBlendMode(renderer, previousBlendMode);
    }
}

void drawBrightnessIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);

    int cx = x + w / 2;
    int cy = y + h / 2;
    int radius = w / 3;

    for (int dy = -radius; dy <= radius; dy++) {
        int dx = (int)std::sqrt(radius * radius - dy * dy);
        SDL_RenderDrawLine(renderer, cx - dx, cy + dy, cx + dx, cy + dy);
    }

    int innerR = radius + 3;
    int outerR = w / 2;

    for (int i = 0; i < 8; i++) {
        double angle = i * (3.14159265 / 4.0);
        int x1 = cx + (int)std::round(std::cos(angle) * innerR);
        int y1 = cy + (int)std::round(std::sin(angle) * innerR);
        int x2 = cx + (int)std::round(std::cos(angle) * outerR);
        int y2 = cy + (int)std::round(std::sin(angle) * outerR);
        SDL_RenderDrawLine(renderer, x1, y1, x2, y2);
    }
}

void drawSpeakerIcon(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);

    int boxW = w / 3;
    int boxH = h / 3;
    int boxY = y + (h - boxH) / 2;
    SDL_Rect box = { x, boxY, boxW, boxH };
    SDL_RenderFillRect(renderer, &box);

    int coneStartX = x + boxW;
    int coneWidth = w / 3;
    int halfH = h / 2;
    int cy = y + halfH;

    for (int i = 0; i < coneWidth; i++) {
        int currentHalfH = (boxH / 2) + ((halfH - boxH / 2) * i) / coneWidth;
        SDL_RenderDrawLine(renderer, coneStartX + i, cy - currentHalfH,
                           coneStartX + i, cy + currentHalfH);
    }

    int waveOriginX = coneStartX + coneWidth - 1;
    int radii[2] = { w / 4, (w * 2) / 4 };

    for (int rIdx = 0; rIdx < 2; rIdx++) {
        int r = radii[rIdx];

        for (double angle = -3.14159265 / 4.0;
             angle <= 3.14159265 / 4.0; angle += 0.05) {
            int wx = waveOriginX + (int)std::round(std::cos(angle) * r);
            int wy = cy + (int)std::round(std::sin(angle) * r);
            SDL_RenderDrawPoint(renderer, wx, wy);
            SDL_RenderDrawPoint(renderer, wx + 1, wy);
        }
    }
}

static void drawSwitchBatteryIcon(SDL_Renderer* renderer, int x, int y,
                                  int percent, bool charging) {
    if (!renderer || percent < 0)
        return;

    percent = std::clamp(percent, 0, 100);
    const SDL_Color batteryColor = percent <= 20
        ? SDL_Color{255, 105, 105, 255}
        : SDL_Color{245, 248, 255, 255};
    SDL_SetRenderDrawColor(renderer, batteryColor.r, batteryColor.g,
                           batteryColor.b, batteryColor.a);

    const SDL_Rect body = {x, y + 2, 36, 21};
    const SDL_Rect terminal = {x + 36, y + 8, 4, 8};
    SDL_RenderDrawRect(renderer, &body);
    SDL_RenderFillRect(renderer, &terminal);

    const int segments = percent == 0 ? 0 : (percent + 24) / 25;
    for (int i = 0; i < segments; ++i) {
        const SDL_Rect segment = {x + 4 + i * 6, y + 6, 5, 13};
        SDL_RenderFillRect(renderer, &segment);
    }

    if (charging) {
        SDL_SetRenderDrawColor(renderer, 25, 30, 42, 255);
        SDL_RenderDrawLine(renderer, x + 20, y + 7, x + 17, y + 12);
        SDL_RenderDrawLine(renderer, x + 17, y + 12, x + 22, y + 12);
        SDL_RenderDrawLine(renderer, x + 22, y + 12, x + 18, y + 19);
    }
}

static void drawSwitchWifiIcon(SDL_Renderer* renderer, int x, int y,
                               int strength) {
    if (!renderer)
        return;

    strength = std::clamp(strength, 0, 3);
    const int centerX = x + 22;
    const int centerY = y + 27;
    const int radii[] = {8, 15, 22};

    for (int arc = 0; arc < 3; ++arc) {
        const SDL_Color color = arc < strength
            ? SDL_Color{245, 248, 255, 255}
            : SDL_Color{105, 115, 135, 255};
        SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
        for (double angle = 0.30; angle <= 2.84; angle += 0.055) {
            const int px = centerX + static_cast<int>(std::round(
                std::cos(angle) * radii[arc]));
            const int py = centerY - static_cast<int>(std::round(
                std::sin(angle) * radii[arc]));
            SDL_RenderDrawPoint(renderer, px, py);
            SDL_RenderDrawPoint(renderer, px + 1, py);
            SDL_RenderDrawPoint(renderer, px, py + 1);
        }
    }

    const SDL_Color dotColor = strength > 0
        ? SDL_Color{245, 248, 255, 255}
        : SDL_Color{105, 115, 135, 255};
    SDL_SetRenderDrawColor(renderer, dotColor.r, dotColor.g,
                           dotColor.b, dotColor.a);
    const SDL_Rect dot = {centerX - 3, centerY - 3, 6, 6};
    SDL_RenderFillRect(renderer, &dot);
}

void drawSwitchStatusOverlay(SDL_Renderer* renderer, int outputW,
                             int batteryPercent, bool charging,
                             int wifiStrength,
                             const char* clockText) {
    if (!renderer || outputW <= 0)
        return;

    const SDL_Color shadow = {0, 0, 0, 220};
    const SDL_Color white = {245, 248, 255, 255};
    drawSwitchBatteryIcon(renderer, outputW - 260, 21, batteryPercent, charging);
    drawSwitchWifiIcon(renderer, outputW - 206, 14, wifiStrength);
    if (clockText && clockText[0]) {
        drawUITextRightAligned(renderer, clockText, outputW - 76, 21,
                               24, shadow, true);
        drawUITextRightAligned(renderer, clockText, outputW - 78, 20,
                               24, white, true);
    }
}

void drawCircularControl(SDL_Renderer* renderer, int cx, int cy, int baseRadius,
                         float level, bool isVolume, SDL_Color iconColor) {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    SDL_SetRenderDrawColor(renderer, 25, 30, 45, 200);

    for (int dy = -baseRadius - 8; dy <= baseRadius + 8; dy++) {
        int dx = (int)std::sqrt((baseRadius + 8) * (baseRadius + 8) - dy * dy);
        SDL_RenderDrawLine(renderer, cx - dx, cy + dy, cx + dx, cy + dy);
    }

    SDL_SetRenderDrawColor(renderer, 80, 90, 120, 255);

    for (double angle = 0; angle < 2 * 3.14159265; angle += 0.01) {
        int bx = cx + (int)std::round(std::cos(angle) * baseRadius);
        int by = cy + (int)std::round(std::sin(angle) * baseRadius);
        SDL_RenderDrawPoint(renderer, bx, by);
    }

    const float maxLevel = (isVolume ? (playbackAudioMaxVolume() / 100.0f) : 1.0f);
    const float arcLevel = std::clamp(level / std::max(0.01f, maxLevel), 0.0f, 1.0f);
    double totalAngle = 2 * 3.14159265;
    double activeAngleLimit = totalAngle * arcLevel;
    double startAngle = 3.14159265 / 2.0;

    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);

    for (double angle = 0; angle <= activeAngleLimit; angle += 0.005) {
        double currentAngle = startAngle + angle;
        int x1 = cx + (int)std::round(std::cos(currentAngle) * (baseRadius - 5));
        int y1 = cy + (int)std::round(std::sin(currentAngle) * (baseRadius - 5));
        int x2 = cx + (int)std::round(std::cos(currentAngle) * (baseRadius + 5));
        int y2 = cy + (int)std::round(std::sin(currentAngle) * (baseRadius + 5));
        SDL_RenderDrawLine(renderer, x1, y1, x2, y2);
    }

    if (isVolume) {
        drawSpeakerIcon(renderer, cx - 16, cy - 16, 32, 32, iconColor);
    } else {
        drawBrightnessIcon(renderer, cx - 16, cy - 16, 32, 32, iconColor);
    }

    char percentBuf[16];
    snprintf(percentBuf, sizeof(percentBuf), "%d%%", (int)(level * 100.0f));
    drawUIText(renderer, percentBuf, cx - 24, cy + baseRadius + 14,
               20, {255, 255, 255, 255});

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}

void drawTrackSelectorWindow(SDL_Renderer* renderer, bool isAudio,
                             const std::vector<std::string>& labels,
                             int selectedIndex, int activeIndex) {
    if (!renderer || labels.empty())
        return;

    int outputW = 0;
    int outputH = 0;

    if (SDL_GetRendererOutputSize(renderer, &outputW, &outputH) != 0)
        return;

    if (outputW <= 0 || outputH <= 0)
        return;

    SDL_BlendMode previousBlendMode;
    SDL_Color previousDrawColor;

    SDL_GetRenderDrawBlendMode(renderer, &previousBlendMode);
    SDL_GetRenderDrawColor(renderer,
                           &previousDrawColor.r,
                           &previousDrawColor.g,
                           &previousDrawColor.b,
                           &previousDrawColor.a);

    const int totalTracks = static_cast<int>(labels.size());
    const TrackLayout layout(outputW, outputH, isAudio, totalTracks, selectedIndex);
    const int panelW = layout.width, panelH = layout.height;
    const int panelX = layout.x, panelY = layout.y;
    const int rowHeight = TrackLayout::rowHeight;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 145);
    SDL_Rect overlay = { 0, 0, outputW, outputH };
    SDL_RenderFillRect(renderer, &overlay);

    SDL_SetRenderDrawColor(renderer, 20, 25, 38, 248);
    SDL_Rect panel = { panelX, panelY, panelW, panelH };
    SDL_RenderFillRect(renderer, &panel);

    SDL_SetRenderDrawColor(renderer, 75, 105, 155, 255);
    SDL_RenderDrawRect(renderer, &panel);

    const char* title = isAudio
        ? "SELECT AUDIO TRACK"
        : "SELECT SUBTITLE TRACK";

    drawUIText(renderer, title, panelX + 24, panelY + 25, 28,
               {255, 255, 255, 255});

    for (int row = 0; row < layout.rows; ++row) {
        const int index = layout.first + row;
        const int rowY = layout.rowY(row);
        const bool highlighted = (index == selectedIndex);
        const bool active = (index == activeIndex);

        SDL_Rect rowRect = {
            panelX + 16,
            rowY,
            panelW - 32,
            rowHeight - 8
        };

        if (highlighted) {
            SDL_SetRenderDrawColor(renderer, 45, 85, 145, 230);
            SDL_RenderFillRect(renderer, &rowRect);
        }

        const int circleX = panelX + 40;
        const int circleY = rowY + (rowHeight - 8) / 2;
        const int radius = 11;

        const SDL_Color radioColor = highlighted
            ? SDL_Color{255, 255, 255, 255}
            : SDL_Color{170, 180, 195, 255};

        SDL_SetRenderDrawColor(renderer,
                               radioColor.r,
                               radioColor.g,
                               radioColor.b,
                               radioColor.a);

        for (int angle = 0; angle < 360; angle += 5) {
            const double rad = angle * 3.14159265 / 180.0;
            const int x = circleX + static_cast<int>(std::cos(rad) * radius);
            const int y = circleY + static_cast<int>(std::sin(rad) * radius);
            SDL_RenderDrawPoint(renderer, x, y);
        }

        if (active) {
            SDL_SetRenderDrawColor(renderer, 40, 210, 125, 255);

            for (int y = -5; y <= 5; y++) {
                for (int x = -5; x <= 5; x++) {
                    if (x * x + y * y <= 20)
                        SDL_RenderDrawPoint(renderer, circleX + x, circleY + y);
                }
            }
        }

        const std::string displayLabel = formatTrackLabelMax26(labels[index]);
        drawUIText(renderer, displayLabel.c_str(),
                   panelX + 72, rowY + 14, 24,
                   {255, 255, 255, 255});

        if (active) {
            drawUIText(renderer, "ACTIVE",
                       panelX + panelW - 105,
                       rowY + 17, 18,
                       {70, 220, 145, 255});
        }
    }

    drawUIText(renderer, "A: CONFIRM - B: CANCEL",
               panelX + 24, panelY + panelH - 35, 20,
               {190, 200, 215, 255});

    if (totalTracks > layout.rows) {
        for (bool next : {false, true}) {
            if (next ? layout.first + layout.rows >= totalTracks : layout.first == 0)
                continue;
            const int x = layout.pageButtonX(next);
            const int y = layout.pageButtonY();
            SDL_Rect button{x, y, 60, 44};
            SDL_SetRenderDrawColor(renderer, 75, 105, 155, 255);
            SDL_RenderDrawRect(renderer, &button);
            drawUIText(renderer, next ? ">" : "<", x + 22, y + 8, 24, {190, 200, 215, 255});
        }
    }

    SDL_SetRenderDrawBlendMode(renderer, previousBlendMode);
    SDL_SetRenderDrawColor(renderer,
                           previousDrawColor.r,
                           previousDrawColor.g,
                           previousDrawColor.b,
                           previousDrawColor.a);
}

const std::vector<float>& getPlaybackSpeedOptions() {
    static const std::vector<float> kSpeeds = {
        2.0f, 1.5f, 1.25f, 1.0f, 0.75f, 0.5f
    };
    return kSpeeds;
}

int findPlaybackSpeedOptionIndex(float speed) {
    const auto& speeds = getPlaybackSpeedOptions();
    int bestIndex = 0;
    float bestDiff = std::fabs(speeds[0] - speed);
    for (int i = 1; i < static_cast<int>(speeds.size()); ++i) {
        const float diff = std::fabs(speeds[i] - speed);
        if (diff < bestDiff) {
            bestDiff = diff;
            bestIndex = i;
        }
    }
    return bestIndex;
}

SDL_Rect getSpeedDropdownPanelRect(int outputW, int buttonY, int speedX, int optionCount) {
    const int count = std::max(1, optionCount);
    const int listH = count * kSpeedRowHeight + (count - 1) * kSpeedRowGap;
    const int panelW = std::min(kSpeedPanelWidth, std::max(80, outputW - 32));
    const int panelH = listH + kSpeedPadY * 2;
    const int rawX = speedX - 50;
    const int panelX = std::clamp(rawX, 16, std::max(16, outputW - panelW - 16));
    const int panelY = std::max(16, buttonY - panelH - 8);
    return SDL_Rect{panelX, panelY, panelW, panelH};
}

int getSpeedDropdownOptionAt(int outputW, int buttonY, int speedX,
                             int optionCount, int px, int py) {
    const SDL_Rect panel = getSpeedDropdownPanelRect(outputW, buttonY, speedX, optionCount);
    const int listX = panel.x + kSpeedPadX;
    const int listW = panel.w - kSpeedPadX * 2;
    const int listTop = panel.y + kSpeedPadY;

    if (px < listX || px > listX + listW)
        return -1;

    for (int i = 0; i < optionCount; ++i) {
        const int rowY = listTop + i * (kSpeedRowHeight + kSpeedRowGap);
        if (py >= rowY && py <= rowY + kSpeedRowHeight)
            return i;
    }

    return -1;
}

void drawSpeedDropdownWindow(SDL_Renderer* renderer,
                             int outputW,
                             int buttonY,
                             int speedX,
                             const std::vector<float>& speeds,
                             int selectedIndex,
                             float activeSpeed) {
    if (!renderer || speeds.empty() || outputW <= 0)
        return;

    SDL_BlendMode previousBlendMode;
    SDL_Color previousDrawColor;

    SDL_GetRenderDrawBlendMode(renderer, &previousBlendMode);
    SDL_GetRenderDrawColor(renderer,
                           &previousDrawColor.r,
                           &previousDrawColor.g,
                           &previousDrawColor.b,
                           &previousDrawColor.a);

    const int count = static_cast<int>(speeds.size());
    const SDL_Rect panel = getSpeedDropdownPanelRect(outputW, buttonY, speedX, count);

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 18, 23, 36, 245);
    SDL_RenderFillRect(renderer, &panel);

    SDL_SetRenderDrawColor(renderer, 75, 105, 155, 255);
    SDL_RenderDrawRect(renderer, &panel);

    const int listX = panel.x + kSpeedPadX;
    const int listW = panel.w - kSpeedPadX * 2;
    const int listTop = panel.y + kSpeedPadY;

    for (int i = 0; i < count; ++i) {
        const int rowY = listTop + i * (kSpeedRowHeight + kSpeedRowGap);
        const bool highlighted = (i == selectedIndex);
        const bool isActive = std::fabs(speeds[i] - activeSpeed) < 0.001f;

        if (highlighted) {
            SDL_Rect rowRect = { listX, rowY, listW, kSpeedRowHeight };
            SDL_SetRenderDrawColor(renderer, 45, 85, 145, 235);
            SDL_RenderFillRect(renderer, &rowRect);
        }

        char label[16];
        std::snprintf(label, sizeof(label), "%.2fx", speeds[i]);

        const SDL_Color color = isActive
            ? SDL_Color{70, 220, 145, 255}
            : SDL_Color{255, 255, 255, 255};

        drawUITextRightAligned(renderer, label, listX + listW - 10, rowY + 8, 20, color);
    }

    SDL_SetRenderDrawBlendMode(renderer, previousBlendMode);
    SDL_SetRenderDrawColor(renderer,
                           previousDrawColor.r,
                           previousDrawColor.g,
                           previousDrawColor.b,
                           previousDrawColor.a);
}

void drawSpeedDropdownWindow(SDL_Renderer* renderer,
                             int outputW,
                             int buttonY,
                             int speedX,
                             const std::vector<float>& speeds,
                             SpeedDropdownState& state,
                             float activeSpeed,
                             Uint32 hideDelayMs) {
    if (!state.open)
        return;

    if (hideDelayMs > 0 && SDL_GetTicks() - state.lastInteractionTime >= hideDelayMs) {
        state.open = false;
        return;
    }

    drawSpeedDropdownWindow(renderer, outputW, buttonY, speedX,
                            speeds, state.selectedIndex, activeSpeed);
}

bool handleSpeedDropdownTouch(int outputW,
                              int buttonY,
                              int speedX,
                              const SDL_Rect& buttonRect,
                              const std::vector<float>& speeds,
                              SpeedDropdownState& state,
                              float activeSpeed,
                              int px,
                              int py,
                              float& outSelectedSpeed,
                              bool& outHandled) {
    outHandled = false;
    outSelectedSpeed = activeSpeed;

    if (speeds.empty() || outputW <= 0)
        return false;

    static Uint32 sLastToggleMs = 0;
    const Uint32 now = SDL_GetTicks();

    if (state.open) {
        const int optionIdx = getSpeedDropdownOptionAt(
            outputW, buttonY, speedX, static_cast<int>(speeds.size()), px, py);

        if (optionIdx >= 0) {
            state.selectedIndex = optionIdx;
            state.lastInteractionTime = now;
            state.open = false;
            outSelectedSpeed = speeds[optionIdx];
            outHandled = true;
            return true;
        }

        const SDL_Rect panel = getSpeedDropdownPanelRect(
            outputW, buttonY, speedX, static_cast<int>(speeds.size()));
        const bool inPanel = (px >= panel.x && px <= panel.x + panel.w &&
                              py >= panel.y && py <= panel.y + panel.h);
        const bool inButton = (px >= buttonRect.x && px <= buttonRect.x + buttonRect.w &&
                               py >= buttonRect.y && py <= buttonRect.y + buttonRect.h);

        if (inButton && (now - sLastToggleMs >= 180)) {
            state.open = false;
            state.lastInteractionTime = now;
            sLastToggleMs = now;
            outHandled = true;
            return false;
        }

        if (!inPanel) {
            state.open = false;
            outHandled = true;
            return false;
        }

        state.lastInteractionTime = now;
        outHandled = true;
        return false;
    }

    const bool inButton = (px >= buttonRect.x && px <= buttonRect.x + buttonRect.w &&
                           py >= buttonRect.y && py <= buttonRect.y + buttonRect.h);
    if (inButton && (now - sLastToggleMs >= 180)) {
        state.selectedIndex = findPlaybackSpeedOptionIndex(activeSpeed);
        state.open = true;
        state.lastInteractionTime = now;
        sLastToggleMs = now;
        outHandled = true;
    }

    return false;
}

const std::vector<std::pair<int, const char*>>& getPlaybackAspectOptions() {
    static const std::vector<std::pair<int, const char*>> kAspects = {
        { XPlayerAspectAuto,    "Auto" },
        { XPlayerAspectFit,     "Fit" },
        { XPlayerAspectStretch, "Stretch" },
        { XPlayerAspect16_9,    "16:9" },
        { XPlayerAspect4_3,     "4:3" }
    };
    return kAspects;
}

int findPlaybackAspectOptionIndex(int aspectMode) {
    const auto& aspects = getPlaybackAspectOptions();
    for (int i = 0; i < static_cast<int>(aspects.size()); ++i) {
        if (aspects[i].first == aspectMode)
            return i;
    }
    return 0;
}

SDL_Rect getAspectDropdownPanelRect(int outputW, int buttonY, int aspectX, int optionCount) {
    const int count = std::max(1, optionCount);
    const int listH = count * kAspectRowHeight + (count - 1) * kAspectRowGap;
    const int panelW = std::min(kAspectPanelWidth, std::max(76, outputW - 32));
    const int panelH = listH + kAspectPadY * 2;
    const int buttonCenterX = aspectX + 16;
    const int rawX = buttonCenterX - panelW / 2;
    const int panelX = std::clamp(rawX, 16, std::max(16, outputW - panelW - 16));
    const int panelY = std::max(16, buttonY - panelH - 8);
    return SDL_Rect{panelX, panelY, panelW, panelH};
}

int getAspectDropdownOptionAt(int outputW, int buttonY, int aspectX,
                              int optionCount, int px, int py) {
    const SDL_Rect panel = getAspectDropdownPanelRect(outputW, buttonY, aspectX, optionCount);
    if (px < panel.x || px > panel.x + panel.w ||
        py < panel.y || py > panel.y + panel.h)
        return -1;

    const int listTop = panel.y + kAspectPadY;
    for (int i = 0; i < optionCount; ++i) {
        const int rowY = listTop + i * (kAspectRowHeight + kAspectRowGap);
        if (py >= rowY && py <= rowY + kAspectRowHeight)
            return i;
    }

    // Dentro del panel pero entre filas: seleccionar la más cercana.
    const int listH = optionCount * kAspectRowHeight + (optionCount - 1) * kAspectRowGap;
    const int relY = std::clamp(py - listTop, 0, std::max(0, listH - 1));
    const int idx = std::clamp(relY / (kAspectRowHeight + kAspectRowGap), 0, optionCount - 1);
    return idx;
}

void drawAspectDropdownWindow(SDL_Renderer* renderer,
                              int outputW,
                              int buttonY,
                              int aspectX,
                              int selectedIndex,
                              int activeAspectMode) {
    if (!renderer || outputW <= 0)
        return;

    const auto& aspects = getPlaybackAspectOptions();
    const int count = static_cast<int>(aspects.size());
    if (count <= 0)
        return;

    SDL_BlendMode previousBlendMode;
    SDL_Color previousDrawColor;

    SDL_GetRenderDrawBlendMode(renderer, &previousBlendMode);
    SDL_GetRenderDrawColor(renderer,
                           &previousDrawColor.r,
                           &previousDrawColor.g,
                           &previousDrawColor.b,
                           &previousDrawColor.a);

    const SDL_Rect panel = getAspectDropdownPanelRect(outputW, buttonY, aspectX, count);

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 18, 23, 36, 245);
    SDL_RenderFillRect(renderer, &panel);

    SDL_SetRenderDrawColor(renderer, 75, 105, 155, 255);
    SDL_RenderDrawRect(renderer, &panel);

    const int listX = panel.x + kAspectPadX;
    const int listW = panel.w - kAspectPadX * 2;
    const int listTop = panel.y + kAspectPadY;

    for (int i = 0; i < count; ++i) {
        const int rowY = listTop + i * (kAspectRowHeight + kAspectRowGap);
        const bool highlighted = (i == selectedIndex);
        const bool isActive = (aspects[i].first == activeAspectMode);

        if (highlighted) {
            SDL_Rect rowRect = { listX, rowY, listW, kAspectRowHeight };
            SDL_SetRenderDrawColor(renderer, 45, 85, 145, 235);
            SDL_RenderFillRect(renderer, &rowRect);
        }

        const SDL_Color color = isActive
            ? SDL_Color{70, 220, 145, 255}
            : SDL_Color{255, 255, 255, 255};

        drawUITextCenteredAt(renderer, aspects[i].second,
                             listX + listW / 2, rowY + 7, 20, color);
    }

    SDL_SetRenderDrawBlendMode(renderer, previousBlendMode);
    SDL_SetRenderDrawColor(renderer,
                           previousDrawColor.r,
                           previousDrawColor.g,
                           previousDrawColor.b,
                           previousDrawColor.a);
}