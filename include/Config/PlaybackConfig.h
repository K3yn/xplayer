#ifndef XPLAYER_PLAYBACK_CONFIG_H
#define XPLAYER_PLAYBACK_CONFIG_H

#include <switch.h>
#include <SDL2/SDL.h>

enum XPlayerAutoHideOption {
    XPlayerAutoHideOff = 0,
    XPlayerAutoHide3Sec = 1,
    XPlayerAutoHide4Sec = 2,
    XPlayerAutoHide6Sec = 3,
    XPlayerAutoHide8Sec = 4,
    XPlayerAutoHideCount = 5
};

enum XPlayerEndAction {
    XPlayerEndActionReturnBrowser = 0,
    XPlayerEndActionNextVideo = 1,
    XPlayerEndActionRepeatVideo = 2,
    XPlayerEndActionPauseAtEnd = 3,
    XPlayerEndActionCount = 4
};

enum XPlayerSubtitleStartupMode {
    XPlayerSubtitleStartupOff = 0,
    XPlayerSubtitleStartupFirst = 1,
    XPlayerSubtitleStartupPreferLanguage = 2,
    XPlayerSubtitleStartupModeCount = 3
};

enum XPlayerSubtitleLanguage {
    XPlayerSubtitleLanguageSpanish = 0,
    XPlayerSubtitleLanguageEnglish = 1,
    XPlayerSubtitleLanguageFrench = 2,
    XPlayerSubtitleLanguageGerman = 3,
    XPlayerSubtitleLanguageItalian = 4,
    XPlayerSubtitleLanguagePortuguese = 5,
    XPlayerSubtitleLanguageJapanese = 6,
    XPlayerSubtitleLanguageChinese = 7,
    XPlayerSubtitleLanguageKorean = 8,
    XPlayerSubtitleLanguageRussian = 9,
    XPlayerSubtitleLanguageDutch = 10,
    XPlayerSubtitleLanguageCount = 11
};

enum XPlayerAudioLanguage {
    XPlayerAudioLanguageDefault = 0,
    XPlayerAudioLanguageSpanish = 1,
    XPlayerAudioLanguageEnglish = 2,
    XPlayerAudioLanguageFrench = 3,
    XPlayerAudioLanguageGerman = 4,
    XPlayerAudioLanguageItalian = 5,
    XPlayerAudioLanguagePortuguese = 6,
    XPlayerAudioLanguageJapanese = 7,
    XPlayerAudioLanguageChinese = 8,
    XPlayerAudioLanguageKorean = 9,
    XPlayerAudioLanguageRussian = 10,
    XPlayerAudioLanguageDutch = 11,
    XPlayerAudioLanguageCount = 12
};

enum XPlayerAudioStartupMode {
    XPlayerAudioStartupAuto = 0,
    XPlayerAudioStartupPreferredLanguage = 1,
    XPlayerAudioStartupFirst = 2,
    XPlayerAudioStartupModeCount = 3
};

enum XPlayerAudioChannels {
    XPlayerAudioChannelsStereo = 0,
    XPlayerAudioChannelsMono = 1,
    XPlayerAudioChannelsCount = 2
};

enum XPlayerAspectRatio {
    XPlayerAspectAuto = 0,
    XPlayerAspectFit,
    XPlayerAspectStretch,
    XPlayerAspect16_9,
    XPlayerAspect4_3,
    XPlayerAspectRatioCount
};

int playbackAutoHideOption();
bool playbackSetAutoHideOption(int option);
Uint32 playbackAutoHideDelayMs();
const char* playbackAutoHideLabel(int option);
int playbackEndAction();
bool playbackSetEndAction(int action);
const char* playbackEndActionLabel(int action);
bool playbackResumeEnabled();
bool playbackSetResumeEnabled(bool enabled);
int playbackAspectRatio();
bool playbackSetAspectRatio(int mode);
const char* playbackAspectRatioLabel(int mode);
int playbackInitialVolume();
bool playbackSetInitialVolume(int percent);
int playbackAudioLanguage();
bool playbackSetAudioLanguage(int language);
const char* playbackAudioLanguageLabel(int language);
const char* playbackAudioLanguageCode(int language);

int playbackAudioStartupMode();
bool playbackSetAudioStartupMode(int mode);
const char* playbackAudioStartupModeLabel(int mode);

int playbackAudioDelayMs();
bool playbackSetAudioDelayMs(int delayMs);

int playbackAudioMaxVolume();
bool playbackSetAudioMaxVolume(int percent);

bool playbackAudioNormalizationEnabled();
bool playbackSetAudioNormalizationEnabled(bool enabled);

int playbackAudioChannels();
bool playbackSetAudioChannels(int channels);
const char* playbackAudioChannelsLabel(int mode);
int playbackSubtitleStartupMode();
int playbackSubtitlePreferredLanguage();
bool playbackSetSubtitlePreferences(int mode, int language);
int playbackSubtitleSize();
int playbackSubtitleDelayMs();
int playbackSubtitlePosition();
int playbackSubtitleMpvPosition();
bool playbackSetSubtitleDisplaySettings(int sizePercent, int delayMs, int positionPercent);
const char* playbackSubtitleStartupModeLabel(int mode);
const char* playbackSubtitleLanguageLabel(int language);
const char* playbackSubtitleLanguageCode(int language);


enum XPlayerStatusOverlayMode {
    XPlayerStatusOverlayOff = 0,
    XPlayerStatusOverlayAutoHide,
    XPlayerStatusOverlayAlwaysOn,
    XPlayerStatusOverlayCount
};

enum XPlayerHudWidth {
    XPlayerHudWidthCompact = 0,
    XPlayerHudWidthNormal,
    XPlayerHudWidthWide,
    XPlayerHudWidthCount
};

enum XPlayerVideoRotation {
    XPlayerVideoRotationOff = 0,
    XPlayerVideoRotation90,
    XPlayerVideoRotation180,
    XPlayerVideoRotation270,
    XPlayerVideoRotationCount
};

int playbackStatusOverlayMode();
bool playbackSetStatusOverlayMode(int mode);
const char* playbackStatusOverlayModeLabel(int mode);

int playbackHudWidth();
bool playbackSetHudWidth(int width);
const char* playbackHudWidthLabel(int width);
int playbackHudWidthFactor();

int playbackVideoRotation();
int playbackVideoRotationDegrees();
bool playbackSetVideoRotation(int rotation);
const char* playbackVideoRotationLabel(int rotation);

#endif
