#include "Subtitles.h"
#include <algorithm>
#include <cctype>

static std::string subtitleRawText;
static std::string subtitleRawAss;

const std::string& getSubtitleRawText() { return subtitleRawText; }
const std::string& getSubtitleRawAss() { return subtitleRawAss; }

std::string cleanAssSubtitle(const char* ass) {
    if (!ass) return {};
    std::string text(ass);

    if (text.rfind("Dialogue:", 0) == 0) text.erase(0, 9);

    size_t comma = 0;
    int commasFound = 0;
    while ((comma = text.find(',', comma)) != std::string::npos) {
        std::string prefix = text.substr(0, comma);
        if (prefix.find("Default") != std::string::npos || 
            prefix.find("Style") != std::string::npos || 
            (commasFound >= 3 && std::all_of(prefix.begin(), prefix.end(), [](char c){ return std::isdigit(c) || c == ',' || c == ' ' || c == '-'; }))) {
            text.erase(0, comma + 1);
            comma = 0;
            commasFound = 0;
            continue;
        }
        ++comma;
        ++commasFound;
        if (commasFound >= 9) {
            text.erase(0, comma);
            break;
        }
    }

    std::string clean;
    bool inTag = false;
    for (size_t i = 0; i < text.length(); ++i) {
        char ch = text[i];
        if (ch == '{') { inTag = true; continue; }
        if (ch == '}') { inTag = false; continue; }
        if (inTag) continue;

        if (ch == '\\') {
            if (i + 1 < text.length()) {
                char nextCh = text[i + 1];
                if (nextCh == 'N' || nextCh == 'n') {
                    clean.push_back('\n');
                    ++i;
                    continue;
                } else if (nextCh == 'h') {
                    clean.push_back(' ');
                    ++i;
                    continue;
                }
            }
        } else {
            clean.push_back(ch);
        }
    }

    size_t start = clean.find_first_not_of(" \t\r\n,");
    size_t end = clean.find_last_not_of(" \t\r\n");
    if (start == std::string::npos || end == std::string::npos) return {};

    return clean.substr(start, end - start + 1);
}

void decodeSubtitlePacket(PlayerResources& p, AVPacket* packet) {
    if (!p.subtitleDecoder || !packet || packet->stream_index != p.selectedSubtitleTrack) return;

    AVSubtitle subtitle{};
    int gotSubtitle = 0;
    int ret = avcodec_decode_subtitle2(p.subtitleDecoder, &subtitle, &gotSubtitle, packet);
    if (ret < 0 || !gotSubtitle) return;

    std::string text;
    subtitleRawText.clear();
    subtitleRawAss.clear();

    for (unsigned int i = 0; i < subtitle.num_rects; ++i) {
        AVSubtitleRect* rect = subtitle.rects[i];
        if (!rect) continue;

        std::string rawInput = "";
        if (rect->ass && *rect->ass) rawInput = rect->ass;
        else if (rect->text && *rect->text) rawInput = rect->text;

        if (!rawInput.empty()) {
            std::string cleaned = cleanAssSubtitle(rawInput.c_str());
            if (cleaned.empty()) cleaned = rawInput;

            subtitleRawAss = rawInput;
            subtitleRawText = cleaned;

            if (!text.empty()) text += " ";
            text += cleaned;
        }
    }

    if (!text.empty()) {
        AVStream* stream = p.format->streams[p.selectedSubtitleTrack];
        int64_t pts = packet->pts != AV_NOPTS_VALUE ? packet->pts : packet->dts;
        double packetTime = 0.0;

        if (pts != AV_NOPTS_VALUE) {
            packetTime = pts * av_q2d(stream->time_base);

            AVStream* videoStream = p.format->streams[p.videoIndex];
            double videoStart = 0.0;

            if (videoStream && videoStream->start_time != AV_NOPTS_VALUE) {
                videoStart = videoStream->start_time * av_q2d(videoStream->time_base);
            } else if (p.format->start_time != AV_NOPTS_VALUE) {
                videoStart = (double)p.format->start_time / AV_TIME_BASE;
            }

            packetTime -= videoStart;
        }

        double start = packetTime + (double)subtitle.start_display_time / 1000.0;
        double end = packetTime + (double)subtitle.end_display_time / 1000.0;

        if (end <= start) end = start + 5.0;

        p.activeSubtitleText = text;
        p.subtitleStartSec = start;
        p.subtitleEndSec = end;
    }

    avsubtitle_free(&subtitle);
}