
#include "UI/Icons/XPlayerIcons.h"
#include "XPlayerStyle.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float PI = 3.14159265358979323846f;

// Colores del tema actual.
struct IconColors {
    SDL_Color first;
    SDL_Color second;
};

IconColors getIconColors(bool active) {
    const XPlayerThemePalette& palette =
        xPlayerPalette(xPlayerCurrentTheme());

    if (active) {
        return {
            palette.accentBlue,
            palette.accentRed
        };
    }

    return {
        palette.frameBlue,
        palette.frameRed
    };
}

SDL_Color interpolateColor(const SDL_Color& a,
                           const SDL_Color& b,
                           float t) {
    t = std::max(0.0f, std::min(1.0f, t));

    return {
        static_cast<Uint8>(a.r + (b.r - a.r) * t),
        static_cast<Uint8>(a.g + (b.g - a.g) * t),
        static_cast<Uint8>(a.b + (b.b - a.b) * t),
        255
    };
}

// Obtiene el color según la posición horizontal dentro del icono.
SDL_Color getHorizontalGradientColor(float x,
                                     const SDL_Rect& gradientRect,
                                     const IconColors& colors) {
    const float width = static_cast<float>(
        std::max(1, gradientRect.w - 1)
    );

    const float t = std::clamp(
        (x - static_cast<float>(gradientRect.x)) / width,
        0.0f,
        1.0f
    );

    return interpolateColor(colors.first, colors.second, t);
}

// Línea con degradado y grosor configurable.
// Si gradientRect está definido, utiliza un degradado horizontal común.
void drawGradientLine(SDL_Renderer* renderer,
                      float x1, float y1,
                      float x2, float y2,
                      const IconColors& colors,
                      int thickness = 2,
                      const SDL_Rect* gradientRect = nullptr) {
    if (!renderer)
        return;

    const float dx = x2 - x1;
    const float dy = y2 - y1;

    const int steps = std::max(
        1,
        static_cast<int>(std::ceil(
            std::max(std::fabs(dx), std::fabs(dy))
        ))
    );

    const float length = std::sqrt(dx * dx + dy * dy);

    float normalX = 0.0f;
    float normalY = 1.0f;

    if (length > 0.0f) {
        normalX = -dy / length;
        normalY = dx / length;
    }

    const int half = std::max(1, thickness) / 2;

    for (int i = 0; i <= steps; ++i) {
        const float t = static_cast<float>(i) / steps;

        const float x = x1 + dx * t;
        const float y = y1 + dy * t;

        const SDL_Color color = gradientRect
            ? getHorizontalGradientColor(x, *gradientRect, colors)
            : interpolateColor(colors.first, colors.second, t);

        SDL_SetRenderDrawColor(
            renderer,
            color.r,
            color.g,
            color.b,
            color.a
        );

        for (int offset = -half; offset <= half; ++offset) {
            const int px = static_cast<int>(
                std::lround(x + normalX * offset)
            );

            const int py = static_cast<int>(
                std::lround(y + normalY * offset)
            );

            SDL_RenderDrawPoint(renderer, px, py);
        }
    }
}

void drawGradientCircle(SDL_Renderer* renderer,
                        float cx,
                        float cy,
                        float radius,
                        const IconColors& colors,
                        int thickness = 2,
                        const SDL_Rect* gradientRect = nullptr) {
    if (!renderer || radius <= 0.0f)
        return;

    constexpr int SEGMENTS = 64;

    for (int i = 0; i < SEGMENTS; ++i) {
        const float a1 = (2.0f * PI * i) / SEGMENTS;
        const float a2 = (2.0f * PI * (i + 1)) / SEGMENTS;

        const float x1 = cx + std::cos(a1) * radius;
        const float y1 = cy + std::sin(a1) * radius;

        const float x2 = cx + std::cos(a2) * radius;
        const float y2 = cy + std::sin(a2) * radius;

        drawGradientLine(
            renderer,
            x1, y1,
            x2, y2,
            colors,
            thickness,
            gradientRect
        );
    }
}

bool validRect(SDL_Renderer* renderer, const SDL_Rect& rect) {
    return renderer &&
           rect.w >= 8 &&
           rect.h >= 8;
}

} // namespace

// ------------------------------------------------------------
// EXIT
// Puerta a la derecha y flecha apuntando hacia la izquierda.
// Diseño: [←
// Degradado horizontal común: azul -> rojo.
// ------------------------------------------------------------

void drawXPlayerExitIcon(SDL_Renderer* renderer,
                         const SDL_Rect& rect,
                         bool active) {
    if (!validRect(renderer, rect))
        return;

    const IconColors colors = getIconColors(active);

    const float x = static_cast<float>(rect.x);
    const float y = static_cast<float>(rect.y);
    const float w = static_cast<float>(rect.w);
    const float h = static_cast<float>(rect.h);

    // Puerta situada a la derecha.
    const float doorLeft = x + w * 0.57f;
    const float doorRight = x + w * 0.91f;
    const float doorTop = y + h * 0.13f;
    const float doorBottom = y + h * 0.87f;

    drawGradientLine(renderer,
        doorLeft, doorTop,
        doorRight, doorTop, colors, 2, &rect);

    drawGradientLine(renderer,
        doorRight, doorTop,
        doorRight, doorBottom, colors, 2, &rect);

    drawGradientLine(renderer,
        doorRight, doorBottom,
        doorLeft, doorBottom, colors, 2, &rect);

    drawGradientLine(renderer,
        doorLeft, doorTop,
        doorLeft, doorBottom, colors, 2, &rect);

    // Pomo de la puerta.
    drawGradientCircle(
        renderer,
        x + w * 0.81f,
        y + h * 0.52f,
        std::max(1.5f, w * 0.025f),
        colors,
        2,
        &rect
    );

    // Flecha horizontal hacia la izquierda.
    const float arrowY = y + h * 0.50f;
    const float arrowStart = x + w * 0.67f;
    const float arrowEnd = x + w * 0.09f;
    const float arrowHead = w * 0.20f;

    drawGradientLine(
        renderer,
        arrowStart, arrowY,
        arrowEnd, arrowY,
        colors, 3, &rect
    );

    // Punta de la flecha.
    drawGradientLine(
        renderer,
        arrowEnd, arrowY,
        arrowEnd + arrowHead,
        arrowY - h * 0.23f,
        colors, 3, &rect
    );

    drawGradientLine(
        renderer,
        arrowEnd, arrowY,
        arrowEnd + arrowHead,
        arrowY + h * 0.23f,
        colors, 3, &rect
    );
}

// ------------------------------------------------------------
// HOME
// ------------------------------------------------------------

void drawXPlayerHomeIcon(SDL_Renderer* renderer,
                         const SDL_Rect& rect,
                         bool active) {
    if (!validRect(renderer, rect))
        return;

    const IconColors colors = getIconColors(active);

    const float x = static_cast<float>(rect.x);
    const float y = static_cast<float>(rect.y);
    const float w = static_cast<float>(rect.w);
    const float h = static_cast<float>(rect.h);

    // Tejado.
    const float roofLeft = x + w * 0.10f;
    const float roofRight = x + w * 0.90f;
    const float roofTop = y + h * 0.43f;
    const float roofPeakX = x + w * 0.50f;
    const float roofPeakY = y + h * 0.10f;

    drawGradientLine(
        renderer,
        roofLeft, roofTop,
        roofPeakX, roofPeakY,
        colors, 3
    );

    drawGradientLine(
        renderer,
        roofPeakX, roofPeakY,
        roofRight, roofTop,
        colors, 3
    );

    // Paredes.
    const float wallLeft = x + w * 0.20f;
    const float wallRight = x + w * 0.80f;
    const float wallTop = y + h * 0.39f;
    const float wallBottom = y + h * 0.91f;

    drawGradientLine(
        renderer,
        wallLeft, wallTop,
        wallLeft, wallBottom,
        colors, 3
    );

    drawGradientLine(
        renderer,
        wallRight, wallTop,
        wallRight, wallBottom,
        colors, 3
    );

    drawGradientLine(
        renderer,
        wallLeft, wallBottom,
        wallRight, wallBottom,
        colors, 3
    );

    // Puerta.
    const float doorWidth = w * 0.22f;
    const float doorLeft = x + w * 0.50f - doorWidth * 0.5f;
    const float doorRight = doorLeft + doorWidth;
    const float doorTop = y + h * 0.59f;

    drawGradientLine(
        renderer,
        doorLeft, doorTop,
        doorLeft, wallBottom,
        colors, 2
    );

    drawGradientLine(
        renderer,
        doorRight, doorTop,
        doorRight, wallBottom,
        colors, 2
    );

    drawGradientLine(
        renderer,
        doorLeft, doorTop,
        doorRight, doorTop,
        colors, 2
    );
}

// ------------------------------------------------------------
// FOLDER
// ------------------------------------------------------------

void drawXPlayerFolderIcon(SDL_Renderer* renderer,
                           const SDL_Rect& rect,
                           bool active) {
    if (!validRect(renderer, rect))
        return;

    const IconColors colors = getIconColors(active);

    const float x = static_cast<float>(rect.x);
    const float y = static_cast<float>(rect.y);
    const float w = static_cast<float>(rect.w);
    const float h = static_cast<float>(rect.h);

    const float left = x + w * 0.09f;
    const float right = x + w * 0.91f;
    const float top = y + h * 0.31f;
    const float bottom = y + h * 0.85f;

    const float tabTop = y + h * 0.16f;
    const float tabRight = x + w * 0.48f;

    // Pestaña superior.
    drawGradientLine(
        renderer,
        left, top,
        left, tabTop,
        colors, 3
    );

    drawGradientLine(
        renderer,
        left, tabTop,
        tabRight, tabTop,
        colors, 3
    );

    drawGradientLine(
        renderer,
        tabRight, tabTop,
        x + w * 0.59f, top,
        colors, 3
    );

    // Contorno de la carpeta.
    drawGradientLine(
        renderer,
        left, top,
        right, top,
        colors, 3
    );

    drawGradientLine(
        renderer,
        right, top,
        right, bottom,
        colors, 3
    );

    drawGradientLine(
        renderer,
        right, bottom,
        left, bottom,
        colors, 3
    );

    drawGradientLine(
        renderer,
        left, bottom,
        left, top,
        colors, 3
    );
}

// ------------------------------------------------------------
// SETTINGS
// ------------------------------------------------------------

void drawXPlayerSettingsIcon(SDL_Renderer* renderer,
                             const SDL_Rect& rect,
                             bool active) {
    if (!validRect(renderer, rect))
        return;

    const IconColors colors = getIconColors(active);

    const float x = static_cast<float>(rect.x);
    const float y = static_cast<float>(rect.y);
    const float w = static_cast<float>(rect.w);
    const float h = static_cast<float>(rect.h);

    const float cx = x + w * 0.50f;
    const float cy = y + h * 0.50f;

    const float outerRadius = std::min(w, h) * 0.36f;
    const float innerRadius = std::min(w, h) * 0.14f;

    // Ocho dientes del engranaje.
    for (int i = 0; i < 8; ++i) {
        const float angle = (2.0f * PI * i) / 8.0f;

        const float innerX =
            cx + std::cos(angle) * outerRadius * 0.77f;

        const float innerY =
            cy + std::sin(angle) * outerRadius * 0.77f;

        const float outerX =
            cx + std::cos(angle) * outerRadius * 1.22f;

        const float outerY =
            cy + std::sin(angle) * outerRadius * 1.22f;

        drawGradientLine(
            renderer,
            innerX, innerY,
            outerX, outerY,
            colors, 4
        );
    }

    // Cuerpo del engranaje.
    drawGradientCircle(
        renderer,
        cx, cy,
        outerRadius,
        colors, 3
    );

    // Hueco central.
    drawGradientCircle(
        renderer,
        cx, cy,
        innerRadius,
        colors, 3
    );
}

// ------------------------------------------------------------
// ABOUT
// Círculo con una "i" en el centro.
// ------------------------------------------------------------

void drawXPlayerAboutIcon(SDL_Renderer* renderer,
                          const SDL_Rect& rect,
                          bool active) {
    if (!validRect(renderer, rect))
        return;

    const IconColors colors = getIconColors(active);

    const float x = static_cast<float>(rect.x);
    const float y = static_cast<float>(rect.y);
    const float w = static_cast<float>(rect.w);
    const float h = static_cast<float>(rect.h);

    const float cx = x + w * 0.50f;
    const float cy = y + h * 0.50f;
    const float radius = std::min(w, h) * 0.43f;

    // Círculo exterior.
    drawGradientCircle(
        renderer,
        cx, cy,
        radius,
        colors, 3
    );

    // Punto de la i.
    drawGradientCircle(
        renderer,
        cx,
        cy - h * 0.19f,
        std::max(1.5f, std::min(w, h) * 0.045f),
        colors, 3
    );

    // Cuerpo de la i.
    drawGradientLine(
        renderer,
        cx, cy - h * 0.045f,
        cx, cy + h * 0.25f,
        colors, 3
    );
}

// ------------------------------------------------------------
// FUNCIÓN GENÉRICA
// ------------------------------------------------------------

void drawXPlayerIcon(SDL_Renderer* renderer,
                     XPlayerIconType icon,
                     const SDL_Rect& rect,
                     bool active) {
    switch (icon) {
        case XPlayerIconExit:
            drawXPlayerExitIcon(renderer, rect, active);
            break;

        case XPlayerIconHome:
            drawXPlayerHomeIcon(renderer, rect, active);
            break;

        case XPlayerIconFolder:
            drawXPlayerFolderIcon(renderer, rect, active);
            break;

        case XPlayerIconSettings:
            drawXPlayerSettingsIcon(renderer, rect, active);
            break;

        case XPlayerIconAbout:
            drawXPlayerAboutIcon(renderer, rect, active);
            break;

        default:
            break;
    }
}
