#pragma once

#include <SDL2/SDL.h>
#include <algorithm>

namespace settings_row_scroll {

// Geometría común para Settings > Playback / Audio / Subtitles.
constexpr int kFirstRowY = 200;
constexpr int kRowStepY = 120;
constexpr int kVisibleRows = 4;
constexpr int kStatusY = 174;
constexpr int kContentLeftX = 344;
constexpr int kPageScrollThresholdPx = 60;

inline int maxPage(int rowCount) {
    return std::max(0, rowCount - kVisibleRows);
}

inline int clampPage(int page, int rowCount) {
    return std::clamp(page, 0, maxPage(rowCount));
}

inline int pageForRow(int rowIndex, int rowCount, int currentPage) {
    const int page = clampPage(currentPage, rowCount);
    if (rowIndex < page)
        return rowIndex;
    if (rowIndex >= page + kVisibleRows)
        return rowIndex - kVisibleRows + 1;
    return page;
}

inline int rowY(int rowIndex, int page) {
    return kFirstRowY + (rowIndex - page) * kRowStepY;
}

} // namespace settings_row_scroll
