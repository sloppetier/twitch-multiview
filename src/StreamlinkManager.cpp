#include "StreamlinkManager.h"
#include "AppPaths.h"

#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>

StreamlinkManager::StreamlinkManager(AppSettings *settings, QObject *parent)
    : QObject(parent), m_settings(settings)
{
}

bool StreamlinkManager::usesCustomPath() const
{
    return !m_settings->customStreamlinkPath.trimmed().isEmpty();
}

QString StreamlinkManager::executable() const
{
    if (usesCustomPath()) {
        const QFileInfo fi(m_settings->customStreamlinkPath.trimmed());
        return fi.isFile() ? fi.absoluteFilePath() : QString();
    }
    return managedExecutable();
}

QString StreamlinkManager::managedExecutable() const
{
    const QString dir = AppPaths::streamlinkDir();
    QSettings info(dir + QStringLiteral("/install.ini"), QSettings::IniFormat);
    const QString rel = info.value(QStringLiteral("executable")).toString();
    if (rel.isEmpty())
        return {};
    const QFileInfo fi(dir + QLatin1Char('/') + rel);
    return fi.isFile() ? fi.absoluteFilePath() : QString();
}

QString StreamlinkManager::managedVersion() const
{
    QSettings info(AppPaths::streamlinkDir() + QStringLiteral("/install.ini"), QSettings::IniFormat);
    return info.value(QStringLiteral("version")).toString();
}

QString StreamlinkManager::findFfmpeg() const
{
    auto valid = [](const QString &p) { return !p.isEmpty() && QFileInfo(p).isFile() ? QFileInfo(p).absoluteFilePath() : QString(); };
    if (!m_settings->customFfmpegPath.trimmed().isEmpty())
        return valid(m_settings->customFfmpegPath.trimmed());
#ifdef Q_OS_WIN
    const QString exeName = QStringLiteral("ffmpeg.exe");
#else
    const QString exeName = QStringLiteral("ffmpeg");
#endif
    if (!usesCustomPath()) {
        // Recorded by the installer (Windows: <build>/ffmpeg/ffmpeg.exe, Linux: squashfs-root/usr/bin/ffmpeg)
        const QString dir = AppPaths::streamlinkDir();
        QSettings info(dir + QStringLiteral("/install.ini"), QSettings::IniFormat);
        const QString rel = info.value(QStringLiteral("ffmpeg")).toString();
        if (!rel.isEmpty())
            if (const QString f = valid(dir + QLatin1Char('/') + rel); !f.isEmpty())
                return f;
    } else {
        // Next to a custom streamlink: portable Windows build / extracted AppImage layouts
        const QString slDir = QFileInfo(m_settings->customStreamlinkPath.trimmed()).absolutePath();
        for (const QString &rel : {QStringLiteral("/../ffmpeg/") + exeName, QStringLiteral("/") + exeName,
                                   QStringLiteral("/usr/bin/") + exeName})
            if (const QString f = valid(slDir + rel); !f.isEmpty())
                return f;
    }
    return QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
}

QString StreamlinkManager::ffmpegExecutable() const
{
    return m_settings->remuxWithFfmpeg ? findFfmpeg() : QString();
}

QStringList StreamlinkManager::remuxArgs()
{
    // Copy (no re-encoding) whatever Twitch sends (MPEG-TS or fragmented MP4) into a
    // continuous MPEG-TS stream, dropping the timed-ID3 data track.
    return {QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"), QStringLiteral("error"),
            QStringLiteral("-fflags"), QStringLiteral("+genpts+discardcorrupt"),
            QStringLiteral("-i"), QStringLiteral("pipe:0"),
            QStringLiteral("-map"), QStringLiteral("0:v?"), QStringLiteral("-map"), QStringLiteral("0:a?"),
            QStringLiteral("-c"), QStringLiteral("copy"),
            QStringLiteral("-f"), QStringLiteral("mpegts"), QStringLiteral("pipe:1")};
}

QString StreamlinkManager::quoteCommand(const QString &exe, const QStringList &args)
{
    QStringList shown{QStringLiteral("\"%1\"").arg(exe)};
    for (const QString &a : args)
        shown << (a.contains(QLatin1Char(' ')) ? QStringLiteral("\"%1\"").arg(a) : a);
    return shown.join(QLatin1Char(' '));
}

QString StreamlinkManager::normalizeChannel(const QString &input)
{
    QString s = input.trimmed();
    static const QRegularExpression re(QStringLiteral("^(?:https?://)?(?:www\\.|m\\.)?twitch\\.tv/"),
                                       QRegularExpression::CaseInsensitiveOption);
    s.remove(re);
    const int cut = s.indexOf(QRegularExpression(QStringLiteral("[/?#]")));
    if (cut >= 0)
        s.truncate(cut);
    return s.toLower();
}

QString StreamlinkManager::qualityWithFallbacks(const QString &quality)
{
    const QString q = quality.trimmed().isEmpty() ? QStringLiteral("best") : quality.trimmed();
    if (q.contains(QLatin1Char(',')) || q == QLatin1String("best") || q == QLatin1String("worst")
        || q == QLatin1String("audio_only"))
        return q;
    static const QRegularExpression re(QStringLiteral("^(\\d+)p(\\d*)$"));
    const auto m = re.match(q);
    if (!m.hasMatch())
        return q + QStringLiteral(",best");
    const QString base = m.captured(1) + QLatin1Char('p');
    QStringList list{q};
    for (const QString &v : {base + QStringLiteral("60"), base, base + QStringLiteral("30")})
        if (!list.contains(v))
            list << v;
    list << QStringLiteral("best");
    return list.join(QLatin1Char(','));
}

QStringList StreamlinkManager::buildStreamArgs(const QString &channel, const QString &quality,
                                               const QString &authConfig) const
{
    QStringList args;
    // Video goes to stdout (read by the app), log messages to stderr.
    args << QStringLiteral("--stdout")
         << QStringLiteral("--loglevel") << QStringLiteral("info")
         << QStringLiteral("--retry-open") << QStringLiteral("2");
    // The Twitch token never goes on the command line (visible in ps / Task Manager):
    // it is read from a private temporary config file.
    if (!authConfig.isEmpty())
        args << QStringLiteral("--config") << authConfig;
    if (m_settings->twitchLowLatency)
        args << QStringLiteral("--twitch-low-latency");
    if (m_settings->proxy.isEnabled())
        args << QStringLiteral("--http-proxy") << m_settings->proxy.toUrl();
    if (!m_settings->extraArgs.trimmed().isEmpty())
        args << QProcess::splitCommand(m_settings->extraArgs);
    args << QStringLiteral("https://www.twitch.tv/") + normalizeChannel(channel)
         << qualityWithFallbacks(quality);
    return args;
}

QProcessEnvironment StreamlinkManager::environment() const
{
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    // Unbuffered Python output so we see the server URL immediately.
    env.insert(QStringLiteral("PYTHONUNBUFFERED"), QStringLiteral("1"));
    env.insert(QStringLiteral("PYTHONIOENCODING"), QStringLiteral("utf-8"));
#ifdef Q_OS_LINUX
    // A raw .AppImage chosen as custom path must also run without FUSE.
    if (executable().endsWith(QLatin1String(".AppImage"), Qt::CaseInsensitive)
        && !QFileInfo::exists(QStringLiteral("/dev/fuse")))
        env.insert(QStringLiteral("APPIMAGE_EXTRACT_AND_RUN"), QStringLiteral("1"));
    // When we ourselves run as an AppImage, don't leak our Qt/lib paths into the child.
    env.remove(QStringLiteral("LD_LIBRARY_PATH"));
    env.remove(QStringLiteral("QT_PLUGIN_PATH"));
    env.remove(QStringLiteral("PYTHONHOME"));
    env.remove(QStringLiteral("PYTHONPATH"));
#endif
    return env;
}

QString StreamlinkManager::describeCommand(const QStringList &args) const
{
    const QString realProxy = m_settings->proxy.toUrl();
    const QString masked = m_settings->proxy.toUrl(true);
    QStringList shown;
    for (const QString &a : args)
        shown << ((!realProxy.isEmpty() && a == realProxy) ? masked : a);
    return quoteCommand(executable(), shown);
}
