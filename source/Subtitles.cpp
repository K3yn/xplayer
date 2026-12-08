
#include "Subtitles.h"

#include <mpv/client.h>

static std::string subtitleRawText;
static std::string subtitleRawAss;

static std::string getMpvStringProperty(
    mpv_handle* mpv,
    const char* property
) {
    if (!mpv || !property || !property[0])
        return std::string();

    char* text = nullptr;

    if (mpv_get_property(
            mpv,
            property,
            MPV_FORMAT_STRING,
            &text
        ) < 0 || !text) {

        if (text)
            mpv_free(text);

        return std::string();
    }

    std::string value = text;
    mpv_free(text);
    return value;
}

void updateSubtitleDisplay(mpv_handle* mpv) {
    if (!mpv) {
        subtitleRawText.clear();
        subtitleRawAss.clear();
        return;
    }

    subtitleRawText = getMpvStringProperty(mpv, "sub-text");

    subtitleRawAss = getMpvStringProperty(
        mpv,
        "sub-text/ass-full"
    );

    if (subtitleRawAss.empty()) {
        subtitleRawAss = getMpvStringProperty(
            mpv,
            "sub-text/ass"
        );
    }

    if (subtitleRawAss.empty()) {
        subtitleRawAss = getMpvStringProperty(
            mpv,
            "sub-text-ass"
        );
    }
}

void clearSubtitleDisplay() {
    subtitleRawText.clear();
    subtitleRawAss.clear();
}

const std::string& getSubtitleRawText() {
    return subtitleRawText;
}

const std::string& getSubtitleRawAss() {
    return subtitleRawAss;
}
