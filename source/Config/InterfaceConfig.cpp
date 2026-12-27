#include "Config/InterfaceConfig.h"
#include "UIFonts.h"
#include "XPlayerStyle.h"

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

constexpr const char* kInterfaceFallbackFontPath = "romfs:/resources/fonts/Roboto-Bold.ttf";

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


static std::string fontFamilyNameFromFilename(const std::string& filename) {
    std::string stem = filename;
    if (stem.size() > 4 && toLowerAscii(stem.substr(stem.size() - 4)) == ".ttf")
        stem = stem.substr(0, stem.size() - 4);

    const size_t varPos = stem.find("-VariableFont");
    if (varPos != std::string::npos)
        stem = stem.substr(0, varPos);

    // strip style suffixes
    const char* suffixes[] = {"-BoldItalic", "-Bold", "-Regular", "-Italic"};
    for (const char* suf : suffixes) {
        const size_t sl = std::strlen(suf);
        if (stem.size() >= sl && toLowerAscii(stem.substr(stem.size() - sl)) == toLowerAscii(suf)) {
            stem = stem.substr(0, stem.size() - sl);
            break;
        }
    }

    for (char& ch : stem) {
        if (ch == '_' || ch == '-') ch = ' ';
    }
    return trimWhitespace(stem);
}

static const InterfaceFontEntry* findFontFamilyByAnyName(const std::string& rawValue) {
    const std::string trimmed = trimWhitespace(rawValue);
    if (trimmed.empty()) return nullptr;
    const std::string slug = normalizeSlug(trimmed);
    const auto& fonts = getAvailableFonts();
    for (const auto& entry : fonts) {
        if (normalizeSlug(entry.displayName) == slug) return &entry;
        // match old stem/full path style
        if (!entry.regularPath.empty() && normalizeSlug(extractFontStem(entry.regularPath)) == slug) return &entry;
        if (!entry.boldPath.empty() && normalizeSlug(extractFontStem(entry.boldPath)) == slug) return &entry;
        if (!entry.regularPath.empty() && toLowerAscii(entry.regularPath) == toLowerAscii(trimmed)) return &entry;
        if (!entry.boldPath.empty() && toLowerAscii(entry.boldPath) == toLowerAscii(trimmed)) return &entry;
    }
    // try matching family name extracted from old value
    const std::string familySlug = normalizeSlug(fontFamilyNameFromFilename(trimmed));
    for (const auto& entry : fonts) {
        if (normalizeSlug(entry.displayName) == familySlug) return &entry;
    }
    return nullptr;
}

static std::string resolveFontPathForFamily(const InterfaceFontEntry& entry, bool bold) {
    if (bold) return !entry.boldPath.empty() ? entry.boldPath : entry.regularPath;
    return !entry.regularPath.empty() ? entry.regularPath : entry.boldPath;
}

std::string resolveFontValueToPath(const std::string& rawValue, bool bold) {
    const std::string trimmed = trimWhitespace(rawValue);
    if (trimmed.empty())
        return std::string();

    const InterfaceFontEntry* fam = findFontFamilyByAnyName(trimmed);
    if (fam) return resolveFontPathForFamily(*fam, bold);

    // fallback: direct path
    if (trimmed.compare(0, 7, "romfs:/") == 0)
        return trimmed;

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

    return InterfaceFontSizeLarge;
}

int clampPanelOpacity(int value) {
    return (value == InterfacePanelOpacitySolid) ? InterfacePanelOpacitySolid
                                                 : InterfacePanelOpacityTransparent;
}

int parsePanelOpacityValue(const std::string& rawValue) {
    const std::string lower = toLowerAscii(trimWhitespace(rawValue));
    if (lower == "off" || lower == "0" || lower == "solid" || lower == "false" || lower == "no")
        return InterfacePanelOpacitySolid;
    // "semi"/"1" kept for backward compat -> ON
    if (lower == "semi" || lower == "1" || lower == "semitransparent" || lower == "semi-transparent" ||
        lower == "on" || lower == "2" || lower == "transparent" || lower == "true" || lower == "yes")
        return InterfacePanelOpacityTransparent;
    return InterfacePanelOpacityTransparent;
}

const char* panelOpacityIniName(int mode) {
    switch (clampPanelOpacity(mode)) {
        case InterfacePanelOpacityTransparent: return "on";
        case InterfacePanelOpacitySolid:
        default: return "off";
    }
}

struct SavedInterfacePrefs {
    int fontSizePreset = InterfaceFontSizeLarge;
    std::string fontPath;
    std::string _fontRawValue;
    bool fontBold = true; // default bold
    int panelOpacity = InterfacePanelOpacityTransparent;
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
            const std::string lowerVal = toLowerAscii(value);
            if (lowerVal.find("bold") != std::string::npos) prefs.fontBold = true;
            else if (lowerVal.find("regular") != std::string::npos) prefs.fontBold = false;
            const std::string resolved = resolveFontValueToPath(value, prefs.fontBold);
            if (!resolved.empty()) {
                prefs.fontPath = resolved;
                foundAny = true;
            }
            // store raw for potential font_bold re-resolve
            // (handled below by reparsing font key effect via font_bold)
            // Save raw in fontPath as marker? no. keep simple:
            prefs._fontRawValue = value;
            foundAny = true;
        } else if (key == "font_bold" || key == "fontbold" || key == "bold") {
            const std::string v = toLowerAscii(trimWhitespace(value));
            prefs.fontBold = !(v == "off" || v == "0" || v == "false" || v == "no" || v == "regular");
            if (!prefs._fontRawValue.empty()) {
                const std::string resolved = resolveFontValueToPath(prefs._fontRawValue, prefs.fontBold);
                if (!resolved.empty()) prefs.fontPath = resolved;
            }
            foundAny = true;
        } else if (key == "tamaño" || key == "tamano" || key == "fontsize") {
            prefs.fontSizePreset = parseFontSizeIniValue(value);
            foundAny = true;
        } else if (key == "panelopacity" || key == "transparentpanels" || key == "panelestransparentes") {
            prefs.panelOpacity = parsePanelOpacityValue(value);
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
    static int preset = InterfaceFontSizeLarge;
    static bool loaded = false;

    if (!loaded) {
        loaded = true;
        preset = loadSavedInterfacePrefs().fontSizePreset;
    }

    return preset;
}

int& activePanelOpacityStorage() {
    static int mode = InterfacePanelOpacityTransparent;
    static bool loaded = false;

    if (!loaded) {
        loaded = true;
        mode = clampPanelOpacity(loadSavedInterfacePrefs().panelOpacity);
    }

    return mode;
}

bool& activeFontBoldStorage() {
    static bool bold = true;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        bold = loadSavedInterfacePrefs().fontBold;
    }
    return bold;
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

static bool fontFilenameIsBold(const std::string& filename) {
    const std::string lower = toLowerAscii(filename);
    return lower.find("bold") != std::string::npos;
}

static bool fontFilenameIsRegular(const std::string& filename) {
    const std::string lower = toLowerAscii(filename);
    return lower.find("regular") != std::string::npos;
}

const std::vector<InterfaceFontEntry>& getAvailableFonts() {
    static std::vector<InterfaceFontEntry> fonts;
    static bool loaded = false;
    if (loaded)
        return fonts;
    loaded = true;

    const char* kFontsDir = "romfs:/resources/fonts";
    struct RawFont { std::string family; std::string path; bool bold; bool regular; };
    std::vector<RawFont> raw;

    DIR* dir = opendir(kFontsDir);
    if (dir) {
        struct dirent* entry;
        while ((entry = readdir(dir)) != nullptr) {
            if (entry->d_type != DT_REG)
                continue;
            const std::string name = entry->d_name;
            if (name.size() > 4 && strcasecmp(name.c_str() + name.size() - 4, ".ttf") == 0) {
                raw.push_back({fontFamilyNameFromFilename(name),
                               std::string(kFontsDir) + "/" + name,
                               fontFilenameIsBold(name),
                               fontFilenameIsRegular(name)});
            }
        }
        closedir(dir);
    }

    std::sort(raw.begin(), raw.end(), [](const RawFont& a, const RawFont& b) {
        if (a.family != b.family) return a.family < b.family;
        return a.path < b.path;
    });

    for (const auto& rf : raw) {
        auto it = std::find_if(fonts.begin(), fonts.end(), [&](const InterfaceFontEntry& e) {
            return toLowerAscii(e.displayName) == toLowerAscii(rf.family);
        });
        if (it == fonts.end()) {
            InterfaceFontEntry e;
            e.displayName = rf.family;
            if (rf.bold) e.boldPath = rf.path;
            else e.regularPath = rf.path;
            // if neither marked, treat as regular
            if (e.regularPath.empty() && e.boldPath.empty()) e.regularPath = rf.path;
            fonts.push_back(e);
        } else {
            if (rf.bold && it->boldPath.empty()) it->boldPath = rf.path;
            if ((rf.regular || (!rf.bold && it->regularPath.empty())) && it->regularPath.empty()) it->regularPath = rf.path;
        }
    }

    // ensure each family has both (fallback)
    for (auto& f : fonts) {
        if (f.regularPath.empty()) f.regularPath = f.boldPath;
        if (f.boldPath.empty()) f.boldPath = f.regularPath;
    }

    if (fonts.empty()) {
        fonts.push_back({"Roboto", "romfs:/resources/fonts/Roboto-Regular.ttf", "romfs:/resources/fonts/Roboto-Bold.ttf"});
    }

    return fonts;
}

const std::vector<InterfaceFontEntry>& interfaceAvailableFonts() {
    return getAvailableFonts();
}

std::string deriveBoldFontPathFromFonts(const std::string& regularPath) {
    const InterfaceFontEntry* fam = findFontFamilyByAnyName(regularPath);
    if (!fam) return std::string();
    return fam->boldPath;
}

void syncActiveBoldFontFromActiveFont() {
    const std::string& active = getActiveUIFont();
    if (active.empty())
        return;
    const InterfaceFontEntry* fam = findFontFamilyByAnyName(active);
    const bool wantBold = getActiveInterfaceFontBold();
    if (fam) {
        const std::string boldPath = (!wantBold)
            ? (fam->regularPath.empty() ? fam->boldPath : fam->regularPath)
            : (fam->boldPath.empty() ? fam->regularPath : fam->boldPath);
        if (!boldPath.empty()) {
            setActiveBoldUIFont(boldPath.c_str());
            return;
        }
    }
    setActiveBoldUIFont(active.c_str());
}

bool writeInterfaceConfig(int sizePreset, const std::string& fontPath, bool fontBold, int panelOpacity) {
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

    std::string fontLabel = "roboto";
    if (!fontPath.empty()) {
        const InterfaceFontEntry* fam = findFontFamilyByAnyName(fontPath);
        if (fam) fontLabel = toLowerAscii(fam->displayName);
        else fontLabel = extractFontStem(fontPath);
    }

    upsertInterfaceKey(lines, "font", "font: " + fontLabel + "\n");
    upsertInterfaceKey(lines, "font_bold", std::string("font_bold: ") + (fontBold ? "on" : "off") + "\n");
    upsertInterfaceKey(lines, "tamaño",
                       std::string("tamaño: ") + fontSizeIniName(safePreset) + "\n");
    upsertInterfaceKey(lines, "panelopacity",
                       std::string("panelopacity: ") + panelOpacityIniName(panelOpacity) + "\n");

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
    activePanelOpacityStorage() = clampPanelOpacity(prefs.panelOpacity);
    activeFontBoldStorage() = prefs.fontBold;

    if (!prefs.fontPath.empty())
        setActiveUIFont(prefs.fontPath.c_str());
    syncActiveBoldFontFromActiveFont();
}

bool refreshInterfaceConfigIfFileChanged() {
    static Uint32 s_lastCheckTicks = 0;
    static Uint32 s_lastForcedReloadTicks = 0;
    static long long s_lastMtime = -1;
    static long long s_lastMtimeNs = -1;
    static long long s_lastSize = -1;

    const Uint32 now = SDL_GetTicks();
    if (s_lastCheckTicks != 0 && (Uint32)(now - s_lastCheckTicks) < 250)
        return false;
    s_lastCheckTicks = now;

    struct stat st;
    const char* path = unifiedConfigPath();
    if (stat(path, &st) != 0)
        return false;

    const long long mtime = static_cast<long long>(st.st_mtime);
    long long mtimeNs = 0;
#if defined(__SWITCH__) || defined(__linux__) || defined(__APPLE__)
# if defined(__APPLE__)
    mtimeNs = static_cast<long long>(st.st_mtimespec.tv_nsec);
# elif defined(_BSD_SOURCE) || defined(_XOPEN_SOURCE) || defined(__SWITCH__) || defined(__linux__)
    mtimeNs = static_cast<long long>(st.st_mtim.tv_nsec);
# endif
#endif
    const long long size = static_cast<long long>(st.st_size);
    const bool changed = !(mtime == s_lastMtime && mtimeNs == s_lastMtimeNs && size == s_lastSize);
    const bool forceReload = (s_lastForcedReloadTicks == 0 || (Uint32)(now - s_lastForcedReloadTicks) >= 2000);
    if (!changed && !forceReload)
        return false;

    s_lastMtime = mtime;
    s_lastMtimeNs = mtimeNs;
    s_lastSize = size;
    if (forceReload) s_lastForcedReloadTicks = now;

    const SavedInterfacePrefs prefs = loadSavedInterfacePrefs();
    activeFontSizeStorage() = prefs.fontSizePreset;
    activePanelOpacityStorage() = clampPanelOpacity(prefs.panelOpacity);
    activeFontBoldStorage() = prefs.fontBold;

    if (!prefs.fontPath.empty())
        setActiveUIFont(prefs.fontPath.c_str());
    else
        setActiveUIFont("");
    syncActiveBoldFontFromActiveFont();
    xPlayerReloadThemeFromConfig();
    return true;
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

bool getSavedInterfaceFontBold() {
    return loadSavedInterfacePrefs().fontBold;
}

bool getActiveInterfaceFontBold() {
    return activeFontBoldStorage();
}

void setActiveInterfaceFontBold(bool bold) {
    activeFontBoldStorage() = bold;
}

int getSavedInterfacePanelOpacity() {
    return clampPanelOpacity(loadSavedInterfacePrefs().panelOpacity);
}

int getInterfacePanelOpacity() {
    return clampPanelOpacity(activePanelOpacityStorage());
}

void setInterfacePanelOpacity(int mode) {
    activePanelOpacityStorage() = clampPanelOpacity(mode);
}

void drawInterfacePanelFill(SDL_Renderer* renderer, const SDL_Rect& rect, Uint8 r, Uint8 g, Uint8 b) {
    if (!renderer) return;
    const int mode = getInterfacePanelOpacity();
    if (mode == InterfacePanelOpacityTransparent) return;
    const Uint8 alpha = 255;
    SDL_SetRenderDrawColor(renderer, r, g, b, alpha);
    SDL_RenderFillRect(renderer, &rect);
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
            return 7;
        case InterfaceFontSizeLarge:
            return 13;
        case InterfaceFontSizeMedium:
        default:
            return 10;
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