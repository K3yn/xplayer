#include "Config/AudioConfigView.h"
#include "Config/PreferenceRow.h"
#include <algorithm>
#include <string>

namespace {
bool saveFailed = false;
bool gInitialVolumeFocused = false;

void adjust(int step) {
    if (step == 0) return;
    const int volume = std::clamp(playbackInitialVolume() + step * 10, 0, 100);
    saveFailed = !playbackSetInitialVolume(volume);
}
}

void handleAudioConfigViewInput(bool focused, u64 buttonsDown,
                              bool left, bool right, bool up, bool down,
                              bool& sidebarFocused) {
    if (!focused) {
        gInitialVolumeFocused = false;
        return;
    }

    if (!gInitialVolumeFocused) {
        if (left) {
            sidebarFocused = true;
            return;
        }
        if (down || up || right || (buttonsDown & HidNpadButton_A)) {
            gInitialVolumeFocused = true;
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
        gInitialVolumeFocused = false;
    }
}

void handleAudioConfigViewTouch(float x, float y, bool&) {
    adjust(preference_row::step(x, y));
}

void drawAudioConfigViewContent(SDL_Renderer* renderer, bool focused,
                              const SDL_Color& textColor, const SDL_Color& mutedColor) {
    preference_row::draw(renderer, focused && gInitialVolumeFocused, textColor, mutedColor,
        "Initial volume", "Applied when entering the player.",
        (std::to_string(playbackInitialVolume()) + "%").c_str(), saveFailed);
}