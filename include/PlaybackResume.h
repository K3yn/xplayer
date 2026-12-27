#pragma once

#include <string>

bool loadPlaybackResumePosition(const std::string& path,
                                double& positionSeconds,
                                bool& found);
bool savePlaybackResumePosition(const std::string& path,
                                double positionSeconds);
bool clearPlaybackResumePosition(const std::string& path);
