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

    // Twitch account (auth-token cookie). The token itself is NOT kept in the INI file:
    // see TwitchAuth (DPAPI on Windows, 0600 file elsewhere). Only the login name is cached.
    QString twitchToken;
    QString twitchLogin;

    // "Followed" panel (needs the account token)
    int followsRefreshMinutes = 2;  // 0 = only on the Refresh button
    bool followsNotifyLive = true;  // status-bar message when a followed channel goes live
    bool updatesCheckOnStart = true; // look for a new release on GitHub at startup (at most every 12 h)

    void load();
    void save() const;
};
