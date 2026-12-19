#include "Config/PlaybackConfig.h"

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
    int volume = 100;
    int subtitles = 0;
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

int parseVolumeIniValue(const std::string& rawValue) {
    std::string clean = trimWhitespace(rawValue);
    if (!clean.empty() && clean.back() == '%')
        clean.pop_back();
    clean = trimWhitespace(clean);
    if (clean.empty())
        return 100;
    char* endPtr = nullptr;
    const long val = std::strtol(clean.c_str(), &endPtr, 10);
    if (endPtr == clean.c_str() || val < 0 || val > 100)
        return 100;
    return static_cast<int>(val);
}

int parseSubtitlesIniValue(const std::string& rawValue) {
    const std::string lower = toLowerAscii(trimWhitespace(rawValue));
    if (lower == "first" || lower == "on" || lower == "true" || lower == "1")
        return 1;
    if (lower == "off" || lower == "false" || lower == "0")
        return 0;
    return 0;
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
        } else if ((currentSection.empty() || currentSection == "audio") &&
                   (key == "volume" || key == "initial_volume")) {
            prefs.volume = parseVolumeIniValue(value);
        } else if ((currentSection.empty() || currentSection == "subtitles") &&
                   (key == "subtitles" || key == "first_subtitle")) {
            prefs.subtitles = parseSubtitlesIniValue(value);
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
            prefs.subtitles = subtitles;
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
    upsertKeyInSection(lines, "audio", "volume",
                       "volume: " + std::to_string(prefs.volume) + "%\n");
    upsertKeyInSection(lines, "subtitles", "subtitles",
                       std::string("subtitles: ") + (prefs.subtitles != 0 ? "first" : "off") + "\n");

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
bool playbackFirstSubtitle() { return preferences().subtitles != 0; }
int playbackAutoHideOption() { return preferences().hide; }

bool playbackSetInitialVolume(int percent) {
    if (percent < 0 || percent > 100)
        return false;
    preferences().volume = percent;
    return savePreferences();
}

bool playbackSetFirstSubtitle(bool enabled) {
    preferences().subtitles = enabled ? 1 : 0;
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