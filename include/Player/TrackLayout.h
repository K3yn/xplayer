#pragma once

#include <algorithm>

struct TrackLayout {
    static constexpr int rowHeight = 60;
    int rows, first, width, height, x, y;

    TrackLayout(int outputW, int outputH, bool audio, int count, int selected)
        : rows(std::clamp(count, 0, 7)),
          first(std::clamp(selected - rows + 1, 0, count - rows)),
          width(std::max(320, std::min(audio ? 520 : 540, outputW - 160))),
          height(140 + rows * rowHeight),
          x((outputW - width) / 2), y((outputH - height) / 2) {}

    int rowY(int row) const { return y + 85 + row * rowHeight; }
    int hit(int px, int py) const {
        if (px < x || px >= x + width || py < y || py >= y + height)
            return -2; // Outside the panel.
        if (px >= x + 16 && px < x + width - 16) {
            for (int row = 0; row < rows; ++row)
                if (py >= rowY(row) && py < rowY(row) + rowHeight - 8)
                    return first + row;
        }
        return -1;
    }

    int pageButtonX(bool next) const { return x + width - (next ? 72 : 136); }
    int pageButtonY() const { return y + height - 46; }
    bool pageHit(bool next, int px, int py) const {
        return px >= pageButtonX(next) && px < pageButtonX(next) + 60 &&
               py >= pageButtonY() && py < pageButtonY() + 44;
    }
};
