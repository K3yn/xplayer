#include "PlaybackResume.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <utility>
#include <vector>

namespace {

constexpr char kResumeFile[] =
    "sdmc:/switch/xplayer/configuration/resume.cfg";
constexpr char kResumeBackupFile[] =
    "sdmc:/switch/xplayer/configuration/resume.cfg.bak";
constexpr char kResumeTempFile[] =
    "sdmc:/switch/xplayer/configuration/resume.cfg.tmp";
constexpr char kHexDigits[] = "0123456789abcdef";

using ResumeEntry = std::pair<std::string, double>;

std::string encodePath(const std::string& path) {
    std::string encoded;
    encoded.reserve(path.size() * 2);
    for (unsigned char byte : path) {
        encoded.push_back(kHexDigits[byte >> 4]);
        encoded.push_back(kHexDigits[byte & 0x0f]);
    }
    return encoded;
}

bool parseEntry(const std::string& line, ResumeEntry& entry) {
    const size_t separator = line.find('\t');
    if (separator == std::string::npos || separator == 0)
        return false;

    char* end = nullptr;
    const std::string positionText = line.substr(separator + 1);
    const double position = std::strtod(positionText.c_str(), &end);
    if (end == positionText.c_str() || *end != '\0' ||
        !std::isfinite(position) || position < 0.0) {
        return false;
    }

    entry = {line.substr(0, separator), position};
    return true;
}

bool readEntries(std::vector<ResumeEntry>& entries) {
    struct stat status{};
    if (stat(kResumeFile, &status) != 0) {
        if (errno != ENOENT)
            return false;

        if (stat(kResumeBackupFile, &status) == 0) {
            if (std::rename(kResumeBackupFile, kResumeFile) != 0)
                return false;
        } else if (errno == ENOENT) {
            return true;
        } else {
            return false;
        }
    }

    std::ifstream file(kResumeFile);
    if (!file)
        return false;

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty())
            continue;
        ResumeEntry entry;
        if (!parseEntry(line, entry))
            return false;
        entries.push_back(std::move(entry));
    }
    return file.eof();
}

bool writeEntries(const std::vector<ResumeEntry>& entries) {
    mkdir("sdmc:/switch", 0777);
    mkdir("sdmc:/switch/xplayer", 0777);
    mkdir("sdmc:/switch/xplayer/configuration", 0777);

    FILE* file = std::fopen(kResumeTempFile, "wb");
    if (!file)
        return false;

    bool writeOk = true;
    for (const ResumeEntry& entry : entries) {
        char positionText[48] = {};
        const int length = std::snprintf(
            positionText, sizeof(positionText), "%.6f", entry.second);
        if (length <= 0 || static_cast<size_t>(length) >= sizeof(positionText) ||
            std::fwrite(entry.first.data(), 1, entry.first.size(), file) != entry.first.size() ||
            std::fwrite("\t", 1, 1, file) != 1 ||
            std::fwrite(positionText, 1, static_cast<size_t>(length), file) !=
                static_cast<size_t>(length) ||
            std::fwrite("\n", 1, 1, file) != 1) {
            writeOk = false;
            break;
        }
    }

    if (std::fclose(file) != 0 || !writeOk) {
        std::remove(kResumeTempFile);
        return false;
    }

    struct stat status{};
    const int statResult = stat(kResumeFile, &status);
    const bool original = statResult == 0;
    if (!original && errno != ENOENT) {
        std::remove(kResumeTempFile);
        return false;
    }
    if (original) {
        if (std::remove(kResumeBackupFile) != 0 && errno != ENOENT) {
            std::remove(kResumeTempFile);
            return false;
        }
        if (std::rename(kResumeFile, kResumeBackupFile) != 0) {
            std::remove(kResumeTempFile);
            return false;
        }
    }

    if (std::rename(kResumeTempFile, kResumeFile) != 0) {
        if (original)
            std::rename(kResumeBackupFile, kResumeFile);
        std::remove(kResumeTempFile);
        return false;
    }

    if (original)
        std::remove(kResumeBackupFile);
    return true;
}

} // namespace

bool loadPlaybackResumePosition(const std::string& path,
                                double& positionSeconds,
                                bool& found) {
    found = false;
    if (path.empty())
        return false;

    std::vector<ResumeEntry> entries;
    if (!readEntries(entries))
        return false;

    const std::string key = encodePath(path);
    for (const ResumeEntry& entry : entries) {
        if (entry.first == key) {
            positionSeconds = entry.second;
            found = true;
        }
    }
    return true;
}

bool savePlaybackResumePosition(const std::string& path,
                                double positionSeconds) {
    if (path.empty() || !std::isfinite(positionSeconds) || positionSeconds < 0.0)
        return false;

    std::vector<ResumeEntry> entries;
    if (!readEntries(entries))
        return false;

    const std::string key = encodePath(path);
    entries.erase(
        std::remove_if(entries.begin(), entries.end(),
                       [&key](const ResumeEntry& entry) {
                           return entry.first == key;
                       }),
        entries.end());
    entries.emplace_back(key, positionSeconds);
    return writeEntries(entries);
}

bool clearPlaybackResumePosition(const std::string& path) {
    if (path.empty())
        return false;

    std::vector<ResumeEntry> entries;
    if (!readEntries(entries))
        return false;

    const std::string key = encodePath(path);
    const size_t originalSize = entries.size();
    entries.erase(
        std::remove_if(entries.begin(), entries.end(),
                       [&key](const ResumeEntry& entry) {
                           return entry.first == key;
                       }),
        entries.end());

    return entries.size() == originalSize || writeEntries(entries);
}
