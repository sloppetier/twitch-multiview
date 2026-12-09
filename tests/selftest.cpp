// Small non-GUI checks: proxy URL building, quality fallbacks, channel parsing,
// release asset selection and zip extraction (the Windows install path).
#include "I18n.h"
#include "ProxyConfig.h"
#include "StreamlinkInstaller.h"
#include "ZipExtractor.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QDirIterator>
#include <QTextStream>

// StreamlinkManager pulls in AppPaths/QSettings only; replicate the pure helpers here
// by including the implementation's public statics.
#include "StreamlinkManager.h"

static int g_fail = 0;
static void check(bool ok, const QString &what)
{
    QTextStream(stdout) << (ok ? "PASS " : "FAIL ") << what << Qt::endl;
    if (!ok)
        ++g_fail;
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    ProxyConfig p;
    check(p.toUrl().isEmpty(), "no proxy -> empty url");
    p.type = ProxyConfig::Type::Http; p.host = "10.0.0.1"; p.port = 3128;
    check(p.toUrl() == "http://10.0.0.1:3128", "http url: " + p.toUrl());
    p.type = ProxyConfig::Type::Socks5; p.user = "us er"; p.password = "p@ss:w"; p.remoteDns = true;
    check(p.toUrl() == "socks5h://us%20er:p%40ss%3Aw@10.0.0.1:3128", "socks5h url: " + p.toUrl());
    check(p.toUrl(true) == "socks5h://us%20er:***@10.0.0.1:3128", "masked: " + p.toUrl(true));
    p.remoteDns = false; p.user.clear(); p.password.clear(); p.host = "::1"; p.port = 1080;
    check(p.toUrl() == "socks5://[::1]:1080", "ipv6 socks5: " + p.toUrl());
    check(p.toNetworkProxy().type() == QNetworkProxy::Socks5Proxy, "QNetworkProxy type");

    const QStringList langs{"en", "de", "pt_BR", "ru"};
    check(I18n::matchLanguage({"ru-RU", "en-US"}, langs) == "ru", "language ru-RU -> ru");
    check(I18n::matchLanguage({"pt-BR"}, langs) == "pt_BR", "language pt-BR -> pt_BR");
    check(I18n::matchLanguage({"pt-PT", "en"}, QStringList{"en", "pt_BR"}) == "en", "language pt-PT unknown -> en");
    check(I18n::matchLanguage({"fr-FR", "de-AT"}, langs) == "de", "language list order: fr unknown, de-AT -> de");
    check(I18n::matchLanguage({"zh-Hans-CN"}, langs) == "en", "unknown locale -> English");
    check(I18n::matchLanguage({}, langs) == "en", "empty list -> English");
    check(I18n::displayName("en") == "English", "display name en");

    check(StreamlinkManager::normalizeChannel(" https://www.twitch.tv/Shroud?ref=x ") == "shroud", "channel from url");
    check(StreamlinkManager::normalizeChannel("twitch.tv/xqc/videos") == "xqc", "channel from short url");
    check(StreamlinkManager::qualityWithFallbacks("720p") == "720p,720p60,720p30,best", "quality fallback: " + StreamlinkManager::qualityWithFallbacks("720p"));
    check(StreamlinkManager::qualityWithFallbacks("1080p60") == "1080p60,1080p,1080p30,best", "quality fallback 1080p60");
    check(StreamlinkManager::qualityWithFallbacks("audio_only") == "audio_only", "audio_only stays");

    const QStringList assets = {
        "streamlink+ffmpeg-8.6.3-1-cp315-cp315-manylinux_2_28_x86_64.AppImage",
        "streamlink-8.6.3-1-cp315-cp315-manylinux_2_28_aarch64.AppImage",
        "streamlink-8.6.3-1-cp315-cp315-manylinux_2_28_x86_64.AppImage",
        "streamlink-8.6.3-1-cp315-cp315-manylinux_2_28_x86_64.AppImage.zsync",
        "streamlink-8.6.3-1-py315-x86_64.exe",
        "streamlink-8.6.3-1-py315-x86_64.zip",
    };
#if defined(Q_OS_WIN)
    check(StreamlinkInstaller::pickAsset(assets) == "streamlink-8.6.3-1-py315-x86_64.zip", "windows asset");
#elif defined(Q_OS_LINUX)
    check(StreamlinkInstaller::pickAsset(assets) == "streamlink+ffmpeg-8.6.3-1-cp315-cp315-manylinux_2_28_x86_64.AppImage",
          "linux asset: " + StreamlinkInstaller::pickAsset(assets));
#endif

    // zip extraction: argv[1] = zip file to extract (optional)
    if (argc > 1) {
        QTemporaryDir tmp;
        QString err;
        const bool ok = ZipExtractor::extractAll(QString::fromLocal8Bit(argv[1]), tmp.path(), &err);
        int files = 0;
        QString exe;
        QDirIterator it(tmp.path(), QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString f = it.next();
            ++files;
            if (f.endsWith("/bin/streamlink.exe"))
                exe = QDir(tmp.path()).relativeFilePath(f);
        }
        check(ok, QString("zip extracted (%1 files) %2").arg(files).arg(err));
        if (argc > 2 && QString(argv[2]) == "--expect-streamlink-exe")
            check(!exe.isEmpty(), "found " + exe);
    }

    QTextStream(stdout) << (g_fail ? "SOME TESTS FAILED" : "ALL TESTS PASSED") << Qt::endl;
    return g_fail ? 1 : 0;
}
