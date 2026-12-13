#pragma once
#include "AppSettings.h"

#include <QObject>
#include <QProcessEnvironment>
#include <QStringList>

// Knows where the Streamlink executable is and how to build its command line.
class StreamlinkManager : public QObject
{
    Q_OBJECT
public:
    explicit StreamlinkManager(AppSettings *settings, QObject *parent = nullptr);

    // Executable that will be used: custom path (if set) or the managed copy.
    QString executable() const;
    QString managedExecutable() const;     // empty if not installed
    QString managedVersion() const;        // release tag written by the installer
    bool isAvailable() const { return !executable().isEmpty(); }
    bool usesCustomPath() const;

    // ffmpeg used to remux the stream to MPEG-TS (empty = not available / disabled).
    QString ffmpegExecutable() const;
    QString findFfmpeg() const; // ignores the "remux" switch
    static QStringList remuxArgs();

    // Arguments to write <channel> at <quality> to stdout.
    // authConfig: optional per-process config file (TwitchAuth::createStreamConfig) passed as --config.
    QStringList buildStreamArgs(const QString &channel, const QString &quality,
                                const QString &authConfig = {}) const;
    QProcessEnvironment environment() const;

    // Command line as a printable string with the proxy password masked.
    QString describeCommand(const QStringList &args) const;
    static QString quoteCommand(const QString &exe, const QStringList &args);

    // Accepts "name", "twitch.tv/name", "https://www.twitch.tv/name" -> "name".
    static QString normalizeChannel(const QString &input);
    // "720p" -> "720p,720p60,720p30,best" so the stream starts even if the exact
    // variant does not exist.
    static QString qualityWithFallbacks(const QString &quality);

    void notifyInstalled() { emit installationChanged(); }

signals:
    void installationChanged();

private:
    AppSettings *m_settings;
};
