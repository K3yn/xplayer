#include "DrawControls.h"
#include "UIFonts.h"
#include "DebugOverlay.h"

#include <cmath>
#include <cstdio>
#include <algorithm>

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
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_Rect base = { x + 2, y + h - 8, w - 4, 5 };
    SDL_RenderFillRect(renderer, &base);
    SDL_RenderDrawLine(renderer, x + w - 6, y + 4, x + w - 6, y + h - 8);
    SDL_RenderDrawLine(renderer, x + 8, y + 4, x + w - 6, y + 4);
    SDL_RenderDrawLine(renderer, x + 8, y + 8, x + w - 8, y + 8);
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
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);

    int scaledW = ((w * 3) / 4) * 80 / 100;
    int scaledH = (h * 3) / 4;
    int offsetX = x + (w - scaledW) / 2;
    int offsetY = y + (h - scaledH) / 2;

    SDL_Rect body = { offsetX + 2, offsetY + scaledH / 2, scaledW - 4, scaledH / 2 - 2 };
    SDL_RenderFillRect(renderer, &body);

    int shackleW = scaledW - 6;
    int shackleX = offsetX + 3;
    int bodyTop = offsetY + scaledH / 2;

    if (locked) {
        SDL_Rect topBar = { shackleX, offsetY + 2, shackleW, 3 };
        SDL_Rect leftStem = { shackleX, offsetY + 2, 3, (bodyTop - (offsetY + 2)) + 2 };
        SDL_Rect rightStem = { shackleX + shackleW - 3, offsetY + 2, 3, (bodyTop - (offsetY + 2)) + 2 };
        SDL_RenderFillRect(renderer, &topBar);
        SDL_RenderFillRect(renderer, &leftStem);
        SDL_RenderFillRect(renderer, &rightStem);
    } else {
        int openY = offsetY - 4;
        SDL_Rect topBar = { shackleX, openY, shackleW, 3 };
        SDL_Rect leftStem = { shackleX, openY, 3, (bodyTop - openY) + 2 };
        SDL_Rect rightStem = { shackleX + shackleW - 3, openY, 3, (scaledH / 3) + 2 };
        SDL_RenderFillRect(renderer, &topBar);
        SDL_RenderFillRect(renderer, &leftStem);
        SDL_RenderFillRect(renderer, &rightStem);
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

    double totalAngle = 2 * 3.14159265;
    double activeAngleLimit = totalAngle * level;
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
    drawTextDebugTTF(renderer, percentBuf, cx - 22, cy + baseRadius + 14,
                     20, {255, 255, 255, 255});

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}


// Ventana superpuesta para seleccionar pistas de audio o subtitulos.
void drawTrackSelectorWindow(SDL_Renderer* renderer, bool isAudio,
                             const std::vector<std::string>& labels,
                             int selectedIndex, int activeIndex) {
    if (!renderer || labels.empty())
        return;

    int outputW = 0;
    int outputH = 0;
    SDL_GetRendererOutputSize(renderer, &outputW, &outputH);

    const int totalTracks = static_cast<int>(labels.size());
    const int maxVisibleRows = 7;
    const int visibleRows = std::min(totalTracks, maxVisibleRows);
    const int rowHeight = 60; // Altura de fila ampliada para mayor comodidad táctil y visual
    const int panelW = std::min(860, outputW - 60); // Ventana más ancha
    const int panelH = 140 + visibleRows * rowHeight; // Ventana más alta
    const int panelX = (outputW - panelW) / 2;
    const int panelY = (outputH - panelH) / 2;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    // Oscurecer ligeramente el video.
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 145);
    SDL_Rect overlay = { 0, 0, outputW, outputH };
    SDL_RenderFillRect(renderer, &overlay);

    // Fondo y borde de la ventana.
    SDL_SetRenderDrawColor(renderer, 20, 25, 38, 248);
    SDL_Rect panel = { panelX, panelY, panelW, panelH };
    SDL_RenderFillRect(renderer, &panel);

    SDL_SetRenderDrawColor(renderer, 75, 105, 155, 255);
    SDL_RenderDrawRect(renderer, &panel);

    const char* title = isAudio
        ? "SELECCIONAR PISTA DE AUDIO"
        : "SELECCIONAR SUBTITULOS";

    // Título más grande (tamaño 34)
    drawUIText(renderer, title, panelX + 35, panelY + 25, 34,
               {255, 255, 255, 255});

    int firstVisible = 0;
    if (selectedIndex >= visibleRows)
        firstVisible = selectedIndex - visibleRows + 1;

    if (firstVisible > totalTracks - visibleRows)
        firstVisible = totalTracks - visibleRows;

    for (int row = 0; row < visibleRows; row++) {
        const int index = firstVisible + row;
        const int rowY = panelY + 85 + row * rowHeight;
        const bool highlighted = (index == selectedIndex);
        const bool active = (index == activeIndex);

        SDL_Rect rowRect = { panelX + 20, rowY, panelW - 40, rowHeight - 8 };
        if (highlighted) {
            SDL_SetRenderDrawColor(renderer, 45, 85, 145, 230);
            SDL_RenderFillRect(renderer, &rowRect);
        }

        // Anillo del selector tipo radio.
        const int circleX = panelX + 50;
        const int circleY = rowY + (rowHeight - 8) / 2;
        const int radius = 11;
        const SDL_Color radioColor = highlighted
            ? SDL_Color{255, 255, 255, 255}
            : SDL_Color{170, 180, 195, 255};
        SDL_SetRenderDrawColor(renderer, radioColor.r, radioColor.g,
                               radioColor.b, radioColor.a);

        for (int angle = 0; angle < 360; angle += 5) {
            const double rad = angle * 3.14159265 / 180.0;
            const int x = circleX + static_cast<int>(std::cos(rad) * radius);
            const int y = circleY + static_cast<int>(std::sin(rad) * radius);
            SDL_RenderDrawPoint(renderer, x, y);
        }

        // Punto verde en la pista que esta activa realmente.
        if (active) {
            SDL_SetRenderDrawColor(renderer, 40, 210, 125, 255);
            for (int y = -5; y <= 5; y++) {
                for (int x = -5; x <= 5; x++) {
                    if (x * x + y * y <= 20)
                        SDL_RenderDrawPoint(renderer, circleX + x, circleY + y);
                }
            }
        }

        // Texto de la opción de pista más grande (tamaño 28)
        drawUIText(renderer, labels[index].c_str(), panelX + 90, rowY + 12, 28,
                   {255, 255, 255, 255});

        if (active) {
            // Etiqueta ACTIVA más grande (tamaño 20)
            drawUIText(renderer, "ACTIVA", panelX + panelW - 130,
                       rowY + 15, 20, {70, 220, 145, 255});
        }
    }

    // Pie de página más grande (tamaño 20)
    drawUIText(renderer, "A: CONFIRMAR       B: CANCELAR",
               panelX + 35, panelY + panelH - 35, 20,
               {190, 200, 215, 255});

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}