#include "Config/InterfaceConfig.h"
#include "UIFonts.h"

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

const std::vector<InterfaceFontEntry>& getAvailableFonts();

namespace {

constexpr const char* kInterfaceFallbackFontPath = "romfs:/resources/fonts/Roboto-Black.ttf";

const char* unifiedConfigPath() {
    return "sdmc:/switch/xplayer/configuration/xplayer.cfg";
}

const char* legacyInterfaceConfigPath() {
    return "sdmc:/switch/xplayer/configuration/interface.cfg";
}

void ensureInterfaceConfigDir() {
    mkdir("sdmc:/switch", 0777);
    mkdir("sdmc:/switch/xplayer", 0777);
    mkdir("sdmc:/switch/xplayer/configuration", 0777);
}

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

std::string parseSectionHeader(const std::string& trimmedLine) {
    if (trimmedLine.size() >= 3 &&
        trimmedLine.front() == '[' &&
        trimmedLine.back() == ']') {
        return toLowerAscii(trimWhitespace(
            trimmedLine.substr(1, trimmedLine.size() - 2)));
    }
    return std::string();
}

std::string normalizeSlug(const std::string& input) {
    std::string out;
    out.reserve(input.size());

    for (char ch : input) {
        const unsigned char uch = static_cast<unsigned char>(ch);
        if (std::isalnum(uch)) {
            out.push_back(static_cast<char>(std::tolower(uch)));
        }
    }

    return out;
}

std::string extractFontStem(const std::string& romfsPath) {
    size_t slash = romfsPath.find_last_of('/');
    std::string filename = (slash != std::string::npos)
        ? romfsPath.substr(slash + 1)
        : romfsPath;

    const std::string lowerName = toLowerAscii(filename);
    if (lowerName.size() > 4 &&
        lowerName.compare(lowerName.size() - 4, 4, ".ttf") == 0) {
        filename.erase(filename.size() - 4);
    }

    const size_t varPos = filename.find("-VariableFont");
    if (varPos != std::string::npos) {
        filename = filename.substr(0, varPos);
    }

    return toLowerAscii(filename);
}

std::string formatFontDisplayName(const std::string& filename) {
    std::string stem = filename.size() > 4
        ? filename.substr(0, filename.size() - 4)
        : filename;

    const size_t varPos = stem.find("-VariableFont");
    if (varPos != std::string::npos) {
        stem = stem.substr(0, varPos);
    }

    for (char& ch : stem) {
        if (ch == '_' || ch == '-') {
            ch = ' ';
        }
    }

    return stem;
}

std::string resolveFontValueToPath(const std::string& rawValue) {
    const std::string trimmed = trimWhitespace(rawValue);
    if (trimmed.empty())
        return std::string();

    if (trimmed.compare(0, 7, "romfs:/") == 0)
        return trimmed;

    const std::string targetSlug = normalizeSlug(trimmed);
    const auto& fonts = getAvailableFonts();
    for (const auto& entry : fonts) {
        if (normalizeSlug(extractFontStem(entry.romfsPath)) == targetSlug ||
            normalizeSlug(entry.displayName) == targetSlug) {
            return entry.romfsPath;
        }
    }

    std::string filename = trimmed;
    const std::string lowerFilename = toLowerAscii(filename);
    if (lowerFilename.size() <= 4 ||
        lowerFilename.compare(lowerFilename.size() - 4, 4, ".ttf") != 0) {
        filename += ".ttf";
    }

    return std::string("romfs:/resources/fonts/") + filename;
}

int parseFontSizeIniValue(const std::string& rawValue) {
    const std::string lower = toLowerAscii(trimWhitespace(rawValue));
    if (lower == "small")
        return InterfaceFontSizeSmall;
    if (lower == "medium")
        return InterfaceFontSizeMedium;
    if (lower == "large")
        return InterfaceFontSizeLarge;

    if (!lower.empty() &&
        std::isdigit(static_cast<unsigned char>(lower[0]))) {
        const int parsed = std::atoi(lower.c_str());
        if (parsed >= 0 && parsed < InterfaceFontSizeCount)
            return parsed;
    }

    return InterfaceFontSizeMedium;
}

struct SavedInterfacePrefs {
    int fontSizePreset = InterfaceFontSizeMedium;
    std::string fontPath;
};

void parseInterfaceFromFile(const char* path, SavedInterfacePrefs& prefs, bool& foundAny) {
    FILE* file = std::fopen(path, "rb");
    if (!file)
        return;

    char line[512] = {};
    std::string currentSection;
    while (std::fgets(line, sizeof(line), file)) {
        const std::string trimmedLine = trimWhitespace(line);
        if (trimmedLine.empty() ||
            trimmedLine[0] == ';' || trimmedLine[0] == '#') {
            continue;
        }

        const std::string section = parseSectionHeader(trimmedLine);
        if (!section.empty()) {
            currentSection = section;
            continue;
        }

        if (!currentSection.empty() && currentSection != "interface")
            continue;

        const size_t colonPos = trimmedLine.find(':');
        if (colonPos == std::string::npos)
            continue;

        const std::string key = toLowerAscii(
            trimWhitespace(trimmedLine.substr(0, colonPos)));
        const std::string value = trimWhitespace(
            trimmedLine.substr(colonPos + 1));

        if (key == "font") {
            const std::string resolved = resolveFontValueToPath(value);
            if (!resolved.empty()) {
                prefs.fontPath = resolved;
                foundAny = true;
            }
        } else if (key == "tamaño" || key == "tamano" || key == "fontsize") {
            prefs.fontSizePreset = parseFontSizeIniValue(value);
            foundAny = true;
        }
    }

    std::fclose(file);
}

SavedInterfacePrefs loadSavedInterfacePrefs() {
    SavedInterfacePrefs prefs;
    bool foundUnified = false;
    parseInterfaceFromFile(unifiedConfigPath(), prefs, foundUnified);
    if (!foundUnified) {
        bool foundLegacy = false;
        parseInterfaceFromFile(legacyInterfaceConfigPath(), prefs, foundLegacy);
    }
    return prefs;
}

const char* fontSizeIniName(int preset) {
    static const char* names[InterfaceFontSizeCount] = {
        "small", "medium", "large"
    };

    if (preset < 0 || preset >= InterfaceFontSizeCount)
        return "medium";
    return names[preset];
}

int& activeFontSizeStorage() {
    static int preset = InterfaceFontSizeMedium;
    static bool loaded = false;

    if (!loaded) {
        loaded = true;
        preset = loadSavedInterfacePrefs().fontSizePreset;
    }

    return preset;
}

void upsertInterfaceKey(std::vector<std::string>& lines,
                        const std::string& keyName,
                        const std::string& formattedLine) {
    std::string currentSection;
    int sectionStart = -1;
    int sectionEnd = static_cast<int>(lines.size());

    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        const std::string trimmed = trimWhitespace(lines[i]);
        const std::string sec = parseSectionHeader(trimmed);
        if (!sec.empty()) {
            if (sectionStart != -1 && sectionEnd == static_cast<int>(lines.size())) {
                sectionEnd = i;
            }
            currentSection = sec;
            if (currentSection == "interface" && sectionStart == -1) {
                sectionStart = i;
            }
            continue;
        }

        if (currentSection == "interface") {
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

    if (sectionStart == -1) {
        if (!lines.empty() && !lines.back().empty() && lines.back().back() != '\n') {
            lines.back().push_back('\n');
        }
        if (!lines.empty() && !trimWhitespace(lines.back()).empty()) {
            lines.push_back("\n");
        }
        lines.push_back("[interface]\n");
        lines.push_back(formattedLine);
        return;
    }

    int insertPos = sectionEnd;
    while (insertPos > sectionStart + 1 &&
           trimWhitespace(lines[insertPos - 1]).empty()) {
        --insertPos;
    }
    lines.insert(lines.begin() + insertPos, formattedLine);
}

} // namespace

const std::vector<InterfaceFontEntry>& getAvailableFonts() {
    static std::vector<InterfaceFontEntry> fonts;
    static bool loaded = false;
    if (loaded)
        return fonts;
    loaded = true;

    const char* kFontsDir = "romfs:/resources/fonts";
    DIR* dir = opendir(kFontsDir);
    if (dir) {
        struct dirent* entry;
        while ((entry = readdir(dir)) != nullptr) {
            if (entry->d_type != DT_REG)
                continue;

            const std::string name = entry->d_name;
            if (name.size() > 4 &&
                strcasecmp(name.c_str() + name.size() - 4, ".ttf") == 0) {
                fonts.push_back({
                    formatFontDisplayName(name),
                    std::string(kFontsDir) + "/" + name
                });
            }
        }
        closedir(dir);
    }

    std::sort(fonts.begin(), fonts.end(),
              [](const InterfaceFontEntry& a, const InterfaceFontEntry& b) {
                  return a.displayName < b.displayName;
              });

    if (fonts.empty()) {
        fonts = {
            {"Fira Code",       "romfs:/resources/fonts/FiraCode-VariableFont_wght.ttf"},
            {"Racing Observer", "romfs:/resources/fonts/RacingObserverDemoRegular.ttf"},
            {"Roboto Bold",     "romfs:/resources/fonts/Roboto-Bold.ttf"},
            {"Roboto Regular",  "romfs:/resources/fonts/Roboto-Regular.ttf"}
        };
    }

    return fonts;
}

const std::vector<InterfaceFontEntry>& interfaceAvailableFonts() {
    return getAvailableFonts();
}

bool writeInterfaceConfig(int sizePreset, const std::string& fontPath) {
    const int safePreset = std::clamp(sizePreset, 0, InterfaceFontSizeCount - 1);
    ensureInterfaceConfigDir();

    std::vector<std::string> lines;
    FILE* existing = std::fopen(unifiedConfigPath(), "rb");
    if (existing) {
        char buf[512] = {};
        while (std::fgets(buf, sizeof(buf), existing)) {
            lines.emplace_back(buf);
        }
        std::fclose(existing);
    }

    const std::string fontLabel = !fontPath.empty()
        ? extractFontStem(fontPath)
        : std::string("roboto-regular");

    upsertInterfaceKey(lines, "font", "font: " + fontLabel + "\n");
    upsertInterfaceKey(lines, "tamaño",
                       std::string("tamaño: ") + fontSizeIniName(safePreset) + "\n");

    const std::string tempPath = std::string(unifiedConfigPath()) + ".tmp";
    FILE* file = std::fopen(tempPath.c_str(), "wb");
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
        std::remove(tempPath.c_str());
        return false;
    }

    std::remove(unifiedConfigPath());
    if (std::rename(tempPath.c_str(), unifiedConfigPath()) != 0) {
        std::remove(tempPath.c_str());
        return false;
    }
    return true;
}

void applySavedInterfaceConfigOnStartup() {
    const SavedInterfacePrefs prefs = loadSavedInterfacePrefs();
    activeFontSizeStorage() = prefs.fontSizePreset;

    if (!prefs.fontPath.empty())
        setActiveUIFont(prefs.fontPath.c_str());
}

int getSavedInterfaceFontSizePreset() {
    return loadSavedInterfacePrefs().fontSizePreset;
}

int getActiveInterfaceFontSizePreset() {
    return activeFontSizeStorage();
}

void setActiveInterfaceFontSizePreset(int preset) {
    activeFontSizeStorage() = std::clamp(preset, 0, InterfaceFontSizeCount - 1);
}

int interfaceFontSizeForPreset(int preset, int smallSize, int mediumSize, int largeSize) {
    switch (preset) {
        case InterfaceFontSizeSmall:
            return smallSize;
        case InterfaceFontSizeLarge:
            return largeSize;
        case InterfaceFontSizeMedium:
        default:
            return mediumSize;
    }
}

namespace {

int interfaceFontSizeDelta(int preset) {
    switch (preset) {
        case InterfaceFontSizeSmall:
            return 2;
        case InterfaceFontSizeLarge:
            return 9;
        case InterfaceFontSizeMedium:
        default:
            return 5;
    }
}

} // namespace

int scaledInterfaceFontSize(int baseSize, int preset, int minSize, int maxSize) {
    const int low = std::min(minSize, maxSize);
    const int high = std::max(minSize, maxSize);
    return std::clamp(baseSize + interfaceFontSizeDelta(preset), low, high);
}

int scaledInterfaceFontSize(int baseSize, int preset) {
    return std::max(16, baseSize + interfaceFontSizeDelta(preset));
}