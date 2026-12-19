#include "FileBrowser/BrowserCommon.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace browser_common {

std::string formatSize(uint64_t bytes) {
    char text[32];
    if (bytes >= 1024ULL * 1024ULL * 1024ULL)
        std::snprintf(text, sizeof(text), "%.2f GB",
                      static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
    else if (bytes >= 1024ULL * 1024ULL)
        std::snprintf(text, sizeof(text), "%.1f MB",
                      static_cast<double>(bytes) / (1024.0 * 1024.0));
    else if (bytes >= 1024ULL)
        std::snprintf(text, sizeof(text), "%.1f KB",
                      static_cast<double>(bytes) / 1024.0);
    else
        std::snprintf(text, sizeof(text), "%llu B",
                      static_cast<unsigned long long>(bytes));
    return text;
}

bool isVideoFile(const std::string& name) {
    const size_t dot = name.find_last_of('.');
    if (dot == std::string::npos)
        return false;

    const std::string ext = lowercase(name.substr(dot));
    static constexpr const char* videoExtensions[] = {
        ".mp4", ".mkv", ".avi", ".mov", ".m4v", ".webm", ".mpg", ".mpeg",
        ".ts", ".mts", ".m2ts", ".vob", ".ogv", ".flv", ".wmv", ".3gp"
    };
    for (const char* candidate : videoExtensions)
        if (ext == candidate)
            return true;
    return false;
}

std::string lowercase(const std::string& text) {
    std::string result = text;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

std::string joinPath(const std::string& parent, const std::string& child) {
    if (parent.empty() || parent == "/")
        return "/" + child;
    if (parent.back() == '/')
        return parent + child;
    return parent + "/" + child;
}

void sortItems(std::vector<FileBrowserItem>& items) {
    std::sort(items.begin(), items.end(), [](const FileBrowserItem& a, const FileBrowserItem& b) {
        if (a.isParentLink != b.isParentLink)
            return a.isParentLink > b.isParentLink;
        if (a.isDirectory != b.isDirectory)
            return a.isDirectory > b.isDirectory;

        const std::string an = lowercase(a.name);
        const std::string bn = lowercase(b.name);
        if (an != bn)
            return an < bn;
        return a.name < b.name;
    });
}

} // namespace browser_common