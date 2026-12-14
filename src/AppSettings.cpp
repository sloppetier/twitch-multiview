#include "AppSettings.h"
#include "TwitchAuth.h"
#include <QSettings>

void AppSettings::load()
{
    QSettings s;
    proxy.load(s);
    customStreamlinkPath = s.value(QStringLiteral("streamlink/customPath")).toString();
    defaultQuality = s.value(QStringLiteral("streamlink/defaultQuality"), QStringLiteral("720p60")).toString();
    twitchLowLatency = s.value(QStringLiteral("streamlink/twitchLowLatency"), false).toBool();
    extraArgs = s.value(QStringLiteral("streamlink/extraArgs")).toString();
    remuxWithFfmpeg = s.value(QStringLiteral("streamlink/remuxWithFfmpeg"), true).toBool();
    customFfmpegPath = s.value(QStringLiteral("streamlink/ffmpegPath")).toString();
    exclusiveAudio = s.value(QStringLiteral("playback/exclusiveAudio"), true).toBool();
    autoReconnect = s.value(QStringLiteral("playback/autoReconnect"), true).toBool();
    reconnectSeconds = qBound(5, s.value(QStringLiteral("playback/reconnectSeconds"), 30).toInt(), 600);
    autostartStreams = s.value(QStringLiteral("playback/autostart"), true).toBool();
    showTileControls = s.value(QStringLiteral("ui/showTileControls"), true).toBool();
    language = s.value(QStringLiteral("ui/language"), QStringLiteral("system")).toString();
    twitchToken = TwitchAuth::loadToken();
    followsRefreshMinutes = qBound(0, s.value(QStringLiteral("follows/refreshMinutes"), 2).toInt(), 60);
    followsNotifyLive = s.value(QStringLiteral("follows/notifyLive"), true).toBool();
    updatesCheckOnStart = s.value(QStringLiteral("updates/checkOnStart"), true).toBool();
    twitchLogin = twitchToken.isEmpty() ? QString() : s.value(QStringLiteral("twitch/login")).toString();
}

void AppSettings::save() const
{
    QSettings s;
    proxy.save(s);
    s.setValue(QStringLiteral("streamlink/customPath"), customStreamlinkPath);
    s.setValue(QStringLiteral("streamlink/defaultQuality"), defaultQuality);
    s.setValue(QStringLiteral("streamlink/twitchLowLatency"), twitchLowLatency);
    s.setValue(QStringLiteral("streamlink/extraArgs"), extraArgs);
    s.setValue(QStringLiteral("streamlink/remuxWithFfmpeg"), remuxWithFfmpeg);
    s.setValue(QStringLiteral("streamlink/ffmpegPath"), customFfmpegPath);
    s.setValue(QStringLiteral("playback/exclusiveAudio"), exclusiveAudio);
    s.setValue(QStringLiteral("playback/autoReconnect"), autoReconnect);
    s.setValue(QStringLiteral("playback/reconnectSeconds"), reconnectSeconds);
    s.setValue(QStringLiteral("playback/autostart"), autostartStreams);
    s.setValue(QStringLiteral("ui/showTileControls"), showTileControls);
    s.setValue(QStringLiteral("ui/language"), language);
    s.setValue(QStringLiteral("follows/refreshMinutes"), followsRefreshMinutes);
    s.setValue(QStringLiteral("follows/notifyLive"), followsNotifyLive);
    s.setValue(QStringLiteral("updates/checkOnStart"), updatesCheckOnStart);
    // the token is stored separately (TwitchAuth::saveToken); never written here
    if (twitchToken.isEmpty() || twitchLogin.isEmpty())
        s.remove(QStringLiteral("twitch/login"));
    else
        s.setValue(QStringLiteral("twitch/login"), twitchLogin);
}
