#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "FileBrowser/FileBrowserItem.h"

namespace browser_common {

std::string formatSize(uint64_t bytes);
bool isVideoFile(const std::string& name);
std::string lowercase(const std::string& text);
std::string joinPath(const std::string& parent, const std::string& child);
void sortItems(std::vector<FileBrowserItem>& items);

} // namespace browser_common
