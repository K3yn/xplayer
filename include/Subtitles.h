#pragma once

#include "MediaPlayer.h"
#include <string>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
}

// Limpia las etiquetas de formato ASS de los subtítulos de FFmpeg
std::string cleanAssSubtitle(const char* ass);

// Procesa y decodifica un paquete de subtítulos
void decodeSubtitlePacket(PlayerResources& p, AVPacket* packet);

// Getters para acceder al texto bruto de los subtítulos
const std::string& getSubtitleRawText();
const std::string& getSubtitleRawAss();