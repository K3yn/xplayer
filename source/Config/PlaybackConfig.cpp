#include "Config/PlaybackConfig.h"

#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <sys/stat.h>

namespace {

constexpr char configFile[] = "sdmc:/switch/xplayer/configuration/xplayer.cfg";
constexpr char legacyPlaybackFile[] = "sdmc:/switch/xplayer/configuration/playback.cfg";
constexpr char backupFile[] = "sdmc:/switch/xplayer/configuration/xplayer.cfg.bak";
constexpr char tempFile[] = "sdmc:/switch/xplayer/configuration/xplayer.cfg.tmp";

struct Preferences {
    int hide = XPlayerAutoHide4Sec;
    int endAction = XPlayerEndActionReturnBrowser;
    bool resumePlayback = false;
    int aspectRatio = XPlayerAspectAuto;
    int volume = 100;
    int audioLanguage = XPlayerAudioLanguageDefault;
    int audioStartupMode = XPlayerAudioStartupAuto;
    int audioDelayMs = 0;
    int audioMaxVolume = 100;
    bool audioNormalization = false;
    int audioChannels = XPlayerAudioChannelsStereo;
    int subtitleMode = XPlayerSubtitleStartupOff;
    int subtitleLanguage = XPlayerSubtitleLanguageSpanish;
    int subtitleSize = 100;
    int subtitleDelayMs = 0;
    int subtitlePosition = 0;
    int statusOverlayMode = XPlayerStatusOverlayAutoHide;
    int hudWidth = XPlayerHudWidthNormal;
    int videoRotation = XPlayerVideoRotationOff;
};

std::string trimWhitespace(const std::string& input) {
    size_t start = 0;
    while (start < input.size() &&
           std::isspace(static_cast<unsigned char>(input[start]))) {
        ++start;
    }

    size_t end = input.size();
    while (end > start &&
           std::isspace(static_cast<unsigned char>(input[end - 1]))) {
        --end;
    }

    return input.substr(start, end - start);
}

std::string toLowerAscii(const std::string& input) {
    std::string out = input;
    for (char& ch : out) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

const char* autoHideIniName(int option) {
    switch (option) {
        case XPlayerAutoHideOff:  return "off";
        case XPlayerAutoHide3Sec: return "3s";
        case XPlayerAutoHide4Sec: return "4s";
        case XPlayerAutoHide6Sec: return "6s";
        case XPlayerAutoHide8Sec: return "8s";
        default:                  return "4s";
    }
}

int parseAutoHideIniValue(const std::string& rawValue) {
    const std::string lower = toLowerAscii(trimWhitespace(rawValue));
    if (lower == "off" || lower == "manual" || lower == "no")
        return XPlayerAutoHideOff;
    if (lower == "3s" || lower == "3 s" || lower == "3")
        return XPlayerAutoHide3Sec;
    if (lower == "4s" || lower == "4 s" || lower == "4")
        return XPlayerAutoHide4Sec;
    if (lower == "6s" || lower == "6 s" || lower == "6")
        return XPlayerAutoHide6Sec;
    if (lower == "8s" || lower == "8 s" || lower == "8")
        return XPlayerAutoHide8Sec;
    return XPlayerAutoHide4Sec;
}

int parseEndActionIniValue(const std::string& rawValue) {
    const std::string lower = toLowerAscii(trimWhitespace(rawValue));
    if (lower == "next" || lower == "next_video")
        return XPlayerEndActionNextVideo;
    if (lower == "repeat" || lower == "repeat_video")
        return XPlayerEndActionRepeatVideo;
    if (lower == "pause" || lower == "pause_at_end")
        return XPlayerEndActionPauseAtEnd;
    return XPlayerEndActionReturnBrowser;
}

const char* endActionIniName(int action) {
    switch (action) {
        case XPlayerEndActionNextVideo:   return "next";
        case XPlayerEndActionRepeatVideo: return "repeat";
        case XPlayerEndActionPauseAtEnd:  return "pause";
        case XPlayerEndActionReturnBrowser:
        default:                          return "browser";
    }
}

const char* aspectRatioIniName(int mode) {
    switch (mode) {
        case XPlayerAspectFit:     return "fit";
        case XPlayerAspectStretch: return "stretch";
        case XPlayerAspect16_9:    return "16:9";
        case XPlayerAspect4_3:     return "4:3";
        case XPlayerAspectAuto:
        default:                   return "auto";
    }
}

int parseAspectRatioIniValue(const std::string& rawValue) {
    const std::string lower = toLowerAscii(trimWhitespace(rawValue));
    if (lower == "fit") return XPlayerAspectFit;
    if (lower == "stretch" || lower == "fill") return XPlayerAspectStretch;
    if (lower == "16:9" || lower == "16_9" || lower == "169") return XPlayerAspect16_9;
    if (lower == "4:3" || lower == "4_3" || lower == "43") return XPlayerAspect4_3;
    return XPlayerAspectAuto;
}

const char* statusOverlayIniName(int mode) {
    switch (mode) {
        case XPlayerStatusOverlayOff:     return "off";
        case XPlayerStatusOverlayAlwaysOn: return "always";
        case XPlayerStatusOverlayAutoHide:
        default:                         return "auto_hide";
    }
}

int parseStatusOverlayIniValue(const std::string& rawValue) {
    const std::string lower = toLowerAscii(trimWhitespace(rawValue));
    if (lower == "off" || lower == "manual" || lower == "false" ||
        lower == "none" || lower == "0") {
        return XPlayerStatusOverlayOff;
    }
    if (lower == "always" || lower == "always_on" ||
        lower == "alwayson" || lower == "true" || lower == "1") {
        return XPlayerStatusOverlayAlwaysOn;
    }
    return XPlayerStatusOverlayAutoHide;
}

const char* hudWidthIniName(int mode) {
    switch (mode) {
        case XPlayerHudWidthCompact: return "compact";
        case XPlayerHudWidthWide:   return "wide";
        case XPlayerHudWidthNormal:
        default:                   return "normal";
    }
}

int parseHudWidthIniValue(const std::string& rawValue) {
    const std::string lower = toLowerAscii(trimWhitespace(rawValue));
    if (lower == "compact" || lower == "small")
        return XPlayerHudWidthCompact;
    if (lower == "wide" || lower == "large")
        return XPlayerHudWidthWide;
    return XPlayerHudWidthNormal;
}

const char* videoRotationIniName(int rotation) {
    switch (rotation) {
        case XPlayerVideoRotation90:  return "90";
        case XPlayerVideoRotation180: return "180";
        case XPlayerVideoRotation270: return "270";
        case XPlayerVideoRotationOff:
        default:                      return "off";
    }
}

int parseVideoRotationIniValue(const std::string& rawValue) {
    const std::string lower = toLowerAscii(trimWhitespace(rawValue));
    if (lower == "off" || lower == "no" || lower == "none" || lower == "0" ||
        lower.empty()) {
        return XPlayerVideoRotationOff;
    }
    if (lower == "90" || lower == "270")
        return (lower == "90") ? XPlayerVideoRotation90 : XPlayerVideoRotation270;
    if (lower == "180")
        return XPlayerVideoRotation180;
    return XPlayerVideoRotationOff;
}

const char* subtitleStartupModeIniName(int mode) {
    switch (mode) {
        case XPlayerSubtitleStartupFirst: return "first";
        case XPlayerSubtitleStartupPreferLanguage: return "language";
        case XPlayerSubtitleStartupOff:
        default: return "off";
    }
}

const char* subtitleLanguageIniName(int language) {
    switch (language) {
        case XPlayerSubtitleLanguageEnglish: return "en";
        case XPlayerSubtitleLanguageFrench: return "fr";
        case XPlayerSubtitleLanguageGerman: return "de";
        case XPlayerSubtitleLanguageItalian: return "it";
        case XPlayerSubtitleLanguagePortuguese: return "pt";
        case XPlayerSubtitleLanguageJapanese: return "ja";
        case XPlayerSubtitleLanguageChinese: return "zh";
        case XPlayerSubtitleLanguageKorean: return "ko";
        case XPlayerSubtitleLanguageRussian: return "ru";
        case XPlayerSubtitleLanguageDutch: return "nl";
        case XPlayerSubtitleLanguageSpanish:
        default: return "es";
    }
}

bool parseResumePlaybackIniValue(const std::string& rawValue) {
    const std::string lower = toLowerAscii(trimWhitespace(rawValue));
    return lower != "off" && lower != "false" &&
           lower != "no" && lower != "0";
}

int parseIntInRange(const std::string& rawValue, int minValue,
                    int maxValue, int defaultValue) {
    std::string clean = trimWhitespace(rawValue);
    const std::string lower = toLowerAscii(clean);
    if (lower.size() >= 2 && lower.compare(lower.size() - 2, 2, "ms") == 0)
        clean = trimWhitespace(clean.substr(0, clean.size() - 2));
    if (!clean.empty() && clean.back() == '%')
        clean = trimWhitespace(clean.substr(0, clean.size() - 1));
    if (clean.empty())
        return defaultValue;
    char* endPtr = nullptr;
    const long val = std::strtol(clean.c_str(), &endPtr, 10);
    if (endPtr == clean.c_str() || *endPtr != '\0' ||
        val < minValue || val > maxValue)
        return defaultValue;
    return static_cast<int>(val);
}

int parseVolumeIniValue(const std::string& rawValue) {
    std::string clean = trimWhitespace(rawValue);
    if (!clean.empty() && clean.back() == '%')
        clean.pop_back();
    clean = trimWhitespace(clean);
    if (clean.empty())
        return 100;
    char* endPtr = nullptr;
    const long val = std::strtol(clean.c_str(), &endPtr, 10);
    if (endPtr == clean.c_str() || val < 0 || val > 200)
        return 100;
    return static_cast<int>(val);
}

int parseSubtitleStartupModeIniValue(const std::string& rawValue) {
    const std::string lower = toLowerAscii(trimWhitespace(rawValue));
    if (lower == "first" || lower == "on" || lower == "true" || lower == "1")
        return XPlayerSubtitleStartupFirst;
    if (lower == "language" || lower == "prefer_language" ||
        lower == "prefer-language")
        return XPlayerSubtitleStartupPreferLanguage;
    return XPlayerSubtitleStartupOff;
}

int parseSubtitleLanguageIniValue(const std::string& rawValue) {
    const std::string lower = toLowerAscii(trimWhitespace(rawValue));
    if (lower == "es" || lower == "spa" || lower == "spanish")
        return XPlayerSubtitleLanguageSpanish;
    if (lower == "en" || lower == "eng" || lower == "english")
        return XPlayerSubtitleLanguageEnglish;
    if (lower == "fr" || lower == "fra" || lower == "fre" || lower == "french")
        return XPlayerSubtitleLanguageFrench;
    if (lower == "de" || lower == "deu" || lower == "ger" || lower == "german")
        return XPlayerSubtitleLanguageGerman;
    if (lower == "it" || lower == "ita" || lower == "italian")
        return XPlayerSubtitleLanguageItalian;
    if (lower == "pt" || lower == "por" || lower == "portuguese")
        return XPlayerSubtitleLanguagePortuguese;
    if (lower == "ja" || lower == "jpn" || lower == "japanese")
        return XPlayerSubtitleLanguageJapanese;
    if (lower == "zh" || lower == "zho" || lower == "chi" || lower == "chinese")
        return XPlayerSubtitleLanguageChinese;
    if (lower == "ko" || lower == "kor" || lower == "korean")
        return XPlayerSubtitleLanguageKorean;
    if (lower == "ru" || lower == "rus" || lower == "russian")
        return XPlayerSubtitleLanguageRussian;
    if (lower == "nl" || lower == "nld" || lower == "dut" || lower == "dutch")
        return XPlayerSubtitleLanguageDutch;
    return XPlayerSubtitleLanguageSpanish;
}

int parseAudioLanguageIniValue(const std::string& rawValue) {
    const std::string lower = toLowerAscii(trimWhitespace(rawValue));
    if (lower.empty() || lower == "default" || lower == "auto")
        return XPlayerAudioLanguageDefault;
    return parseSubtitleLanguageIniValue(lower) + 1;
}

const char* audioLanguageIniName(int language) {
    if (language == XPlayerAudioLanguageDefault)
        return "default";
    return subtitleLanguageIniName(language - 1);
}

std::string parseSectionHeader(const std::string& trimmedLine) {
    if (trimmedLine.size() >= 3 &&
        trimmedLine.front() == '[' &&
        trimmedLine.back() == ']') {
        return toLowerAscii(trimWhitespace(
            trimmedLine.substr(1, trimmedLine.size() - 2)));
    }
    return std::string();
}

void parsePreferencesFromFile(const char* path, Preferences& prefs, bool& loadedAny) {
    FILE* file = std::fopen(path, "rb");
    if (!file)
        return;

    char line[512] = {};
    bool sawKeyValue = false;
    std::string currentSection;

    while (std::fgets(line, sizeof(line), file)) {
        const std::string trimmed = trimWhitespace(line);
        if (trimmed.empty() || trimmed[0] == ';' || trimmed[0] == '#')
            continue;

        const std::string section = parseSectionHeader(trimmed);
        if (!section.empty()) {
            currentSection = section;
            continue;
        }

        const size_t colonPos = trimmed.find(':');
        if (colonPos == std::string::npos)
            continue;

        sawKeyValue = true;
        loadedAny = true;
        const std::string key = toLowerAscii(trimWhitespace(trimmed.substr(0, colonPos)));
        const std::string value = trimWhitespace(trimmed.substr(colonPos + 1));

        if ((currentSection.empty() || currentSection == "playback") &&
            (key == "autohide" || key == "auto_hide" || key == "hide")) {
            prefs.hide = parseAutoHideIniValue(value);
        } else if ((currentSection.empty() || currentSection == "playback") &&
                   (key == "end_action" || key == "on_end")) {
            prefs.endAction = parseEndActionIniValue(value);
        } else if ((currentSection.empty() || currentSection == "playback") &&
                   (key == "resume_playback" || key == "resume")) {
            prefs.resumePlayback = parseResumePlaybackIniValue(value);
        } else if ((currentSection.empty() || currentSection == "playback") &&
                   (key == "aspect_ratio" || key == "aspect" || key == "video_aspect")) {
            prefs.aspectRatio = parseAspectRatioIniValue(value);
        } else if ((currentSection.empty() || currentSection == "audio") &&
                   (key == "volume" || key == "initial_volume")) {
            prefs.volume = parseVolumeIniValue(value);
        } else if ((currentSection.empty() || currentSection == "audio") &&
                   (key == "startup" || key == "audio_startup")) {
            const std::string lower = toLowerAscii(trimWhitespace(value));
            if (lower == "first") prefs.audioStartupMode = XPlayerAudioStartupFirst;
            else if (lower == "language" || lower == "preferred" || lower == "preferred_language")
                prefs.audioStartupMode = XPlayerAudioStartupPreferredLanguage;
            else prefs.audioStartupMode = XPlayerAudioStartupAuto;
        } else if ((currentSection.empty() || currentSection == "audio") &&
                   (key == "delay" || key == "audio_delay")) {
            prefs.audioDelayMs = parseIntInRange(value, -300, 300, 0);
        } else if ((currentSection.empty() || currentSection == "audio") &&
                   (key == "max_volume" || key == "volume_max")) {
            prefs.audioMaxVolume = parseIntInRange(value, 100, 200, 100);
        } else if ((currentSection.empty() || currentSection == "audio") &&
                   (key == "normalize" || key == "normalization" || key == "audio_normalization")) {
            const std::string lower = toLowerAscii(trimWhitespace(value));
            prefs.audioNormalization = (lower == "on" || lower == "yes" || lower == "true" || lower == "1");
        } else if ((currentSection.empty() || currentSection == "audio") &&
                   (key == "channels" || key == "audio_channels")) {
            const std::string lower = toLowerAscii(trimWhitespace(value));
            prefs.audioChannels = (lower == "mono" || lower == "1")
                ? XPlayerAudioChannelsMono : XPlayerAudioChannelsStereo;
        } else if (currentSection == "audio" &&
                   (key == "language" || key == "audio_language")) {
            prefs.audioLanguage = parseAudioLanguageIniValue(value);
        } else if ((currentSection.empty() || currentSection == "subtitles") &&
                   (key == "subtitles" || key == "first_subtitle")) {
            prefs.subtitleMode = parseSubtitleStartupModeIniValue(value);
        } else if (currentSection == "subtitles" &&
                   (key == "language" || key == "subtitle_language")) {
            prefs.subtitleLanguage = parseSubtitleLanguageIniValue(value);
        } else if ((currentSection.empty() || currentSection == "playback") &&
                   (key == "status_overlay" || key == "overlay")) {
            prefs.statusOverlayMode = parseStatusOverlayIniValue(value);
        } else if ((currentSection.empty() || currentSection == "playback") &&
                   (key == "hud_width" || key == "bar_width")) {
            prefs.hudWidth = parseHudWidthIniValue(value);
        } else if ((currentSection.empty() || currentSection == "playback") &&
                   (key == "video_rotation" || key == "rotation")) {
            prefs.videoRotation = parseVideoRotationIniValue(value);
        } else if ((currentSection.empty() || currentSection == "subtitles") &&
                   (key == "size" || key == "sub_size" || key == "subtitle_size")) {
            prefs.subtitleSize = parseIntInRange(value, 50, 200, 100);
        } else if ((currentSection.empty() || currentSection == "subtitles") &&
                   (key == "delay" || key == "sub_delay" || key == "subtitle_delay")) {
            prefs.subtitleDelayMs = parseIntInRange(value, -300, 300, 0);
        } else if ((currentSection.empty() || currentSection == "subtitles") &&
                   (key == "position" || key == "sub_pos" || key == "subtitle_position")) {
            const int parsed = parseIntInRange(value, 0, 150, 100);
            if (key == "sub_pos") {
                // Formato viejo: sub-pos de mpv (100 = abajo, 0 = arriba).
                // UI nueva: 0% = abajo, 100% = arriba.
                prefs.subtitlePosition = std::max(0, std::min(100, 100 - parsed));
            } else {
                // Formato nuevo (position/subtitle_position): UI 0% abajo, 100% arriba.
                prefs.subtitlePosition = std::max(0, std::min(100, parsed));
            }
        }
    }

    if (!sawKeyValue) {
        std::rewind(file);
        int hide, volume, subtitles;
        const int count = std::fscanf(file, "%d%d%d", &hide, &volume, &subtitles);
        if (count >= 1 && hide >= 0 && hide < XPlayerAutoHideCount) {
            prefs.hide = hide;
            loadedAny = true;
        }
        if (count >= 2 && volume >= 0 && volume <= 100) {
            prefs.volume = volume;
            loadedAny = true;
        }
        if (count >= 3 && (subtitles == 0 || subtitles == 1)) {
            prefs.subtitleMode = subtitles
                ? XPlayerSubtitleStartupFirst
                : XPlayerSubtitleStartupOff;
            loadedAny = true;
        }
    }

    std::fclose(file);
}

Preferences loadPreferences() {
    Preferences prefs;
    bool loadedUnified = false;
    FILE* checkUnified = std::fopen(configFile, "rb");
    if (!checkUnified && errno == ENOENT && std::rename(backupFile, configFile) == 0) {
        checkUnified = std::fopen(configFile, "rb");
    }
    if (checkUnified) {
        std::fclose(checkUnified);
        parsePreferencesFromFile(configFile, prefs, loadedUnified);
    }

    if (!loadedUnified) {
        bool loadedLegacy = false;
        parsePreferencesFromFile(legacyPlaybackFile, prefs, loadedLegacy);
    }

    return prefs;
}

Preferences& preferences() {
    static Preferences value = loadPreferences();
    return value;
}

void upsertKeyInSection(std::vector<std::string>& lines,
                        const std::string& targetSection,
                        const std::string& keyName,
                        const std::string& formattedLine) {
    std::string currentSection;
    int targetSectionStart = -1;
    int targetSectionEnd = static_cast<int>(lines.size());

    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        const std::string trimmed = trimWhitespace(lines[i]);
        const std::string sec = parseSectionHeader(trimmed);
        if (!sec.empty()) {
            if (targetSectionStart != -1 && targetSectionEnd == static_cast<int>(lines.size())) {
                targetSectionEnd = i;
            }
            currentSection = sec;
            if (currentSection == targetSection && targetSectionStart == -1) {
                targetSectionStart = i;
            }
            continue;
        }

        if (currentSection == targetSection) {
            const size_t colonPos = trimmed.find(':');
            if (colonPos != std::string::npos) {
                const std::string existingKey = toLowerAscii(
                    trimWhitespace(trimmed.substr(0, colonPos)));
                if (existingKey == keyName) {
                    lines[i] = formattedLine;
                    return;
                }
            }
        }
    }

    if (targetSectionStart == -1) {
        if (!lines.empty() && !lines.back().empty() && lines.back().back() != '\n') {
            lines.back().push_back('\n');
        }
        if (!lines.empty() && trimWhitespace(lines.back()).size() > 0) {
            lines.push_back("\n");
        }
        lines.push_back("[" + targetSection + "]\n");
        lines.push_back(formattedLine);
        return;
    }

    int insertPos = targetSectionEnd;
    while (insertPos > targetSectionStart + 1 &&
           trimWhitespace(lines[insertPos - 1]).empty()) {
        --insertPos;
    }
    lines.insert(lines.begin() + insertPos, formattedLine);
}

bool savePreferences() {
    mkdir("sdmc:/switch", 0777);
    mkdir("sdmc:/switch/xplayer", 0777);
    mkdir("sdmc:/switch/xplayer/configuration", 0777);

    std::vector<std::string> lines;
    FILE* existing = std::fopen(configFile, "rb");
    if (existing) {
        char buf[512] = {};
        while (std::fgets(buf, sizeof(buf), existing)) {
            lines.emplace_back(buf);
        }
        std::fclose(existing);
    }

    const auto& prefs = preferences();
    upsertKeyInSection(lines, "playback", "autohide",
                       std::string("autohide: ") + autoHideIniName(prefs.hide) + "\n");
    upsertKeyInSection(lines, "playback", "end_action",
                       std::string("end_action: ") + endActionIniName(prefs.endAction) + "\n");
    upsertKeyInSection(lines, "playback", "resume_playback",
                       std::string("resume_playback: ") +
                           (prefs.resumePlayback ? "on\n" : "off\n"));
    upsertKeyInSection(lines, "playback", "aspect_ratio",
                       std::string("aspect_ratio: ") + aspectRatioIniName(prefs.aspectRatio) + "\n");
    upsertKeyInSection(lines, "playback", "status_overlay",
                       std::string("status_overlay: ") + statusOverlayIniName(prefs.statusOverlayMode) + "\n");
    upsertKeyInSection(lines, "playback", "hud_width",
                       std::string("hud_width: ") + hudWidthIniName(prefs.hudWidth) + "\n");
    upsertKeyInSection(lines, "playback", "video_rotation",
                       std::string("video_rotation: ") + videoRotationIniName(prefs.videoRotation) + "\n");
    upsertKeyInSection(lines, "audio", "volume",
                       "volume: " + std::to_string(prefs.volume) + "%\n");
    upsertKeyInSection(lines, "audio", "startup",
                       std::string("startup: ") +
                           (prefs.audioStartupMode == XPlayerAudioStartupFirst ? "first" :
                            prefs.audioStartupMode == XPlayerAudioStartupPreferredLanguage ? "language" : "auto") + "\n");
    upsertKeyInSection(lines, "audio", "language",
                       std::string("language: ") +
                           audioLanguageIniName(prefs.audioLanguage) + "\n");
    upsertKeyInSection(lines, "audio", "delay",
                       "delay: " + std::to_string(prefs.audioDelayMs) + " ms\n");
    upsertKeyInSection(lines, "audio", "max_volume",
                       "max_volume: " + std::to_string(prefs.audioMaxVolume) + "%\n");
    upsertKeyInSection(lines, "audio", "normalize",
                       std::string("normalize: ") + (prefs.audioNormalization ? "on\n" : "off\n"));
    upsertKeyInSection(lines, "audio", "channels",
                       std::string("channels: ") + (prefs.audioChannels == XPlayerAudioChannelsMono ? "mono\n" : "stereo\n"));
    upsertKeyInSection(lines, "subtitles", "subtitles",
                       std::string("subtitles: ") +
                           subtitleStartupModeIniName(prefs.subtitleMode) + "\n");
    upsertKeyInSection(lines, "subtitles", "language",
                       std::string("language: ") +
                           subtitleLanguageIniName(prefs.subtitleLanguage) + "\n");
    upsertKeyInSection(lines, "subtitles", "size",
                       "size: " + std::to_string(prefs.subtitleSize) + "%\n");
    upsertKeyInSection(lines, "subtitles", "delay",
                       "delay: " + std::to_string(prefs.subtitleDelayMs) + " ms\n");
    upsertKeyInSection(lines, "subtitles", "position",
                       "position: " + std::to_string(prefs.subtitlePosition) + "%\n");

    FILE* file = std::fopen(tempFile, "wb");
    if (!file)
        return false;

    bool writeOk = true;
    for (const auto& l : lines) {
        if (std::fwrite(l.data(), 1, l.size(), file) != l.size()) {
            writeOk = false;
            break;
        }
    }
    if (std::fclose(file) != 0 || !writeOk) {
        std::remove(tempFile);
        return false;
    }

    struct stat status{};
    const bool original = stat(configFile, &status) == 0;
    if (original) {
        if (std::remove(backupFile) != 0 && errno != ENOENT)
            return false;
        if (std::rename(configFile, backupFile) != 0)
            return false;
    } else {
        if (errno != ENOENT)
            return false;
        if (stat(backupFile, &status) == 0 || errno != ENOENT)
            return false;
    }
    if (std::rename(tempFile, configFile) != 0) {
        if (original)
            std::rename(backupFile, configFile);
        return false;
    }
    if (original)
        std::remove(backupFile);
    return true;
}

} // namespace

int playbackInitialVolume() { return preferences().volume; }
int playbackAudioLanguage() { return preferences().audioLanguage; }
int playbackSubtitleStartupMode() { return preferences().subtitleMode; }
int playbackSubtitlePreferredLanguage() { return preferences().subtitleLanguage; }
int playbackAutoHideOption() { return preferences().hide; }
int playbackEndAction() { return preferences().endAction; }
bool playbackResumeEnabled() { return preferences().resumePlayback; }
int playbackAspectRatio() { return preferences().aspectRatio; }
int playbackStatusOverlayMode() { return preferences().statusOverlayMode; }
int playbackHudWidth() { return preferences().hudWidth; }

int playbackHudWidthFactor() {
    // Porcentaje de la anchura de pantalla para la barra de controles.
    switch (preferences().hudWidth) {
        case XPlayerHudWidthCompact: return 55;
        case XPlayerHudWidthWide:   return 75;
        case XPlayerHudWidthNormal:
        default:                   return 65;
    }
}

int playbackVideoRotation() { return preferences().videoRotation; }

int playbackVideoRotationDegrees() {
    switch (preferences().videoRotation) {
        case XPlayerVideoRotation90:  return 90;
        case XPlayerVideoRotation180: return 180;
        case XPlayerVideoRotation270: return 270;
        case XPlayerVideoRotationOff:
        default:                      return 0;
    }
}

bool playbackSetSubtitlePreferences(int mode, int language) {
    if (mode < 0 || mode >= XPlayerSubtitleStartupModeCount ||
        language < 0 || language >= XPlayerSubtitleLanguageCount)
        return false;
    preferences().subtitleMode = mode;
    preferences().subtitleLanguage = language;
    return savePreferences();
}

int playbackSubtitleSize() { return preferences().subtitleSize; }
int playbackSubtitleDelayMs() { return preferences().subtitleDelayMs; }
int playbackSubtitlePosition() { return preferences().subtitlePosition; }

int playbackSubtitleMpvPosition() {
    // La UI crece hacia arriba (0% abajo, 100% arriba); mpv hace lo contrario.
    return std::max(0, std::min(100, 100 - preferences().subtitlePosition));
}

bool playbackSetSubtitleDisplaySettings(int sizePercent, int delayMs,
                                        int positionPercent) {
    if (sizePercent < 50 || sizePercent > 200 ||
        delayMs < -300 || delayMs > 300 ||
        positionPercent < 0 || positionPercent > 100)
        return false;
    preferences().subtitleSize = sizePercent;
    preferences().subtitleDelayMs = delayMs;
    preferences().subtitlePosition = positionPercent;
    return savePreferences();
}

bool playbackSetAudioLanguage(int language) {
    if (language < 0 || language >= XPlayerAudioLanguageCount)
        return false;
    preferences().audioLanguage = language;
    return savePreferences();
}

const char* playbackAudioLanguageLabel(int language) {
    if (language == XPlayerAudioLanguageDefault)
        return "Default";
    if (language < XPlayerAudioLanguageDefault ||
        language >= XPlayerAudioLanguageCount)
        return "Default";
    return playbackSubtitleLanguageLabel(language - 1);
}

const char* playbackAudioLanguageCode(int language) {
    if (language == XPlayerAudioLanguageDefault)
        return "default";
    if (language < XPlayerAudioLanguageDefault ||
        language >= XPlayerAudioLanguageCount)
        return "default";
    return playbackSubtitleLanguageCode(language - 1);
}

int playbackAudioStartupMode() { return preferences().audioStartupMode; }

bool playbackSetAudioStartupMode(int mode) {
    if (mode < 0 || mode >= XPlayerAudioStartupModeCount)
        return false;
    preferences().audioStartupMode = mode;
    return savePreferences();
}

const char* playbackAudioStartupModeLabel(int mode) {
    switch (mode) {
        case XPlayerAudioStartupPreferredLanguage: return "Preferred language";
        case XPlayerAudioStartupFirst: return "First available";
        case XPlayerAudioStartupAuto:
        default: return "Auto";
    }
}

int playbackAudioDelayMs() { return preferences().audioDelayMs; }

bool playbackSetAudioDelayMs(int delayMs) {
    if (delayMs < -300 || delayMs > 300)
        return false;
    preferences().audioDelayMs = delayMs;
    return savePreferences();
}

int playbackAudioMaxVolume() { return preferences().audioMaxVolume; }

bool playbackSetAudioMaxVolume(int percent) {
    if (percent < 100 || percent > 200)
        return false;
    preferences().audioMaxVolume = percent;
    if (preferences().volume > percent)
        preferences().volume = percent;
    return savePreferences();
}

bool playbackAudioNormalizationEnabled() { return preferences().audioNormalization; }

bool playbackSetAudioNormalizationEnabled(bool enabled) {
    preferences().audioNormalization = enabled;
    return savePreferences();
}

int playbackAudioChannels() { return preferences().audioChannels; }

bool playbackSetAudioChannels(int channels) {
    if (channels < 0 || channels >= XPlayerAudioChannelsCount)
        return false;
    preferences().audioChannels = channels;
    return savePreferences();
}

const char* playbackAudioChannelsLabel(int mode) {
    switch (mode) {
        case XPlayerAudioChannelsMono: return "Mono";
        case XPlayerAudioChannelsStereo:
        default: return "Stereo";
    }
}

const char* playbackSubtitleStartupModeLabel(int mode) {
    switch (mode) {
        case XPlayerSubtitleStartupFirst: return "First available";
        case XPlayerSubtitleStartupPreferLanguage: return "Prefer language";
        case XPlayerSubtitleStartupOff:
        default: return "Off";
    }
}

const char* playbackSubtitleLanguageLabel(int language) {
    switch (language) {
        case XPlayerSubtitleLanguageEnglish: return "English";
        case XPlayerSubtitleLanguageFrench: return "French";
        case XPlayerSubtitleLanguageGerman: return "German";
        case XPlayerSubtitleLanguageItalian: return "Italian";
        case XPlayerSubtitleLanguagePortuguese: return "Portuguese";
        case XPlayerSubtitleLanguageJapanese: return "Japanese";
        case XPlayerSubtitleLanguageChinese: return "Chinese";
        case XPlayerSubtitleLanguageKorean: return "Korean";
        case XPlayerSubtitleLanguageRussian: return "Russian";
        case XPlayerSubtitleLanguageDutch: return "Dutch";
        case XPlayerSubtitleLanguageSpanish:
        default: return "Spanish";
    }
}

const char* playbackSubtitleLanguageCode(int language) {
    return subtitleLanguageIniName(language);
}

bool playbackSetResumeEnabled(bool enabled) {
    preferences().resumePlayback = enabled;
    return savePreferences();
}

bool playbackSetEndAction(int action) {
    if (action < 0 || action >= XPlayerEndActionCount)
        return false;
    preferences().endAction = action;
    return savePreferences();
}

bool playbackSetAspectRatio(int mode) {
    if (mode < 0 || mode >= XPlayerAspectRatioCount)
        return false;
    preferences().aspectRatio = mode;
    return savePreferences();
}

const char* playbackAspectRatioLabel(int mode) {
    switch (mode) {
        case XPlayerAspectFit:     return "Fit";
        case XPlayerAspectStretch: return "Stretch";
        case XPlayerAspect16_9:    return "16:9";
        case XPlayerAspect4_3:     return "4:3";
        case XPlayerAspectAuto:
        default:                   return "Auto";
    }
}

bool playbackSetStatusOverlayMode(int mode) {
    if (mode < 0 || mode >= XPlayerStatusOverlayCount)
        return false;
    preferences().statusOverlayMode = mode;
    return savePreferences();
}

const char* playbackStatusOverlayModeLabel(int mode) {
    switch (mode) {
        case XPlayerStatusOverlayOff:      return "Off";
        case XPlayerStatusOverlayAlwaysOn:  return "Always on";
        case XPlayerStatusOverlayAutoHide:
        default:                          return "Auto-hide";
    }
}

bool playbackSetHudWidth(int width) {
    if (width < 0 || width >= XPlayerHudWidthCount)
        return false;
    preferences().hudWidth = width;
    return savePreferences();
}

const char* playbackHudWidthLabel(int width) {
    switch (width) {
        case XPlayerHudWidthCompact: return "Compact";
        case XPlayerHudWidthWide:   return "Wide";
        case XPlayerHudWidthNormal:
        default:                   return "Normal";
    }
}

bool playbackSetVideoRotation(int rotation) {
    if (rotation < 0 || rotation >= XPlayerVideoRotationCount)
        return false;
    preferences().videoRotation = rotation;
    return savePreferences();
}

const char* playbackVideoRotationLabel(int rotation) {
    switch (rotation) {
        case XPlayerVideoRotation90:  return "90°";
        case XPlayerVideoRotation180: return "180°";
        case XPlayerVideoRotation270: return "270°";
        case XPlayerVideoRotationOff:
        default:                      return "Off";
    }
}

bool playbackSetInitialVolume(int percent) {
    const int maxVol = preferences().audioMaxVolume;
    if (percent < 0 || percent > maxVol)
        return false;
    preferences().volume = percent;
    return savePreferences();
}

bool playbackSetAutoHideOption(int option) {
    if (option < 0 || option >= XPlayerAutoHideCount)
        return false;

    preferences().hide = option;
    return savePreferences();
}

Uint32 playbackAutoHideDelayMs() {
    switch (playbackAutoHideOption()) {
        case XPlayerAutoHideOff:  return 0;
        case XPlayerAutoHide3Sec: return 3000;
        case XPlayerAutoHide4Sec: return 4000;
        case XPlayerAutoHide6Sec: return 6000;
        case XPlayerAutoHide8Sec: return 8000;
        default:                  return 4000;
    }
}

const char* playbackAutoHideLabel(int option) {
    switch (option) {
        case XPlayerAutoHideOff:  return "Off (Manual)";
        case XPlayerAutoHide3Sec: return "3 s";
        case XPlayerAutoHide4Sec: return "4 s";
        case XPlayerAutoHide6Sec: return "6 s";
        case XPlayerAutoHide8Sec: return "8 s";
        default:                  return "4 s";
    }
}

const char* playbackEndActionLabel(int action) {
    switch (action) {
        case XPlayerEndActionNextVideo:   return "Next video";
        case XPlayerEndActionRepeatVideo: return "Repeat current";
        case XPlayerEndActionPauseAtEnd:  return "Pause at end";
        case XPlayerEndActionReturnBrowser:
        default:                          return "Return to browser";
    }
}