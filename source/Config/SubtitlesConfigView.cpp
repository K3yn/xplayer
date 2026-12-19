#include "Config/SubtitlesConfigView.h"
#include "Config/PreferenceRow.h"

namespace {
bool saveFailed = false;
bool gFirstSubtitleFocused = false;

void adjust(int step) {
    if (step == 0) return;
    saveFailed = !playbackSetFirstSubtitle(!playbackFirstSubtitle());
}
}

void handleSubtitlesConfigViewInput(bool focused, u64 buttonsDown,
                              bool left, bool right, bool up, bool down,
                              bool& sidebarFocused) {
    if (!focused) {
        gFirstSubtitleFocused = false;
        return;
    }

    if (!gFirstSubtitleFocused) {
        if (left) {
            sidebarFocused = true;
            return;
        }
        if (down || up || right || (buttonsDown & HidNpadButton_A)) {
            gFirstSubtitleFocused = true;
        }
        return;
    }

    if (left) {
        adjust(-1);
        return;
    }

    if (right) {
        adjust(1);
        return;
    }

    if (up) {
        return;
    }

    if (down || (buttonsDown & HidNpadButton_A)) {
        gFirstSubtitleFocused = false;
    }
}

void handleSubtitlesConfigViewTouch(float x, float y, bool&) {
    adjust(preference_row::step(x, y));
}

void drawSubtitlesConfigViewContent(SDL_Renderer* renderer, bool focused,
                              const SDL_Color& textColor, const SDL_Color& mutedColor) {
    preference_row::draw(renderer, focused && gFirstSubtitleFocused, textColor, mutedColor,
        "Subtitles at startup", "Use the first available subtitle track when opening a video.",
        playbackFirstSubtitle() ? "First" : "Off", saveFailed);
}