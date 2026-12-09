#pragma once
#include "ProxyConfig.h"
#include <QString>

// Global application options (persisted with QSettings).
struct AppSettings {
    ProxyConfig proxy;

    QString customStreamlinkPath;   // empty = use the copy managed by the app
    QString defaultQuality = QStringLiteral("720p60");
    bool twitchLowLatency = false;
    QString extraArgs;              // additional raw streamlink arguments
    bool remuxWithFfmpeg = true;    // pipe through ffmpeg -> MPEG-TS (needed for fMP4 streams)
    QString customFfmpegPath;       // empty = ffmpeg shipped with Streamlink, then PATH

    bool exclusiveAudio = true;     // only one tile plays sound
    bool autoReconnect = true;      // retry offline / failed streams
    int reconnectSeconds = 30;
    bool autostartStreams = true;   // start saved channels on launch
    bool showTileControls = true;
    QString language = QStringLiteral("system"); // "system" or a language code (en, ru, ...)

    void load();
    void save() const;
};
