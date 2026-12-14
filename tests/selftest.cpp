// Small non-GUI checks: proxy URL building, quality fallbacks, channel parsing,
// release asset selection and zip extraction (the Windows install path).
#include "I18n.h"
#include "ProxyConfig.h"
#include "StreamlinkInstaller.h"
#include "TwitchAuth.h"
#include "TwitchFollows.h"
#include "follows_fixtures.h"
#include "ZipExtractor.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QDirIterator>
#include <QTextStream>

// StreamlinkManager pulls in AppPaths/QSettings only; replicate the pure helpers here
// by including the implementation's public statics.
#include "StreamlinkManager.h"

#ifndef Q_OS_WIN
#include <sys/stat.h>
static int fileMode(const QString &path)
{
    struct stat st;
    return ::stat(QFile::encodeName(path).constData(), &st) == 0 ? int(st.st_mode & 0777) : -1;
}
#endif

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

    // `tmv_selftest --follows-body [cursor] [live]` prints the exact request body (to check it against the live API)
    if (argc > 1 && QString::fromLocal8Bit(argv[1]) == QLatin1String("--follows-body")) {
        QTextStream(stdout) << TwitchFollows::buildRequestBody(argc > 2 && QString::fromLocal8Bit(argv[2]) != "-" ? QString::fromLocal8Bit(argv[2]) : QString(),
                                                              argc > 3) << Qt::endl;
        return 0;
    }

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


    // ---- Twitch auth token -------------------------------------------------------
    {
        const QString tok = "abcdefghij0123456789klmnopqrst"; // fake, 30 chars
        check(TwitchAuth::normalizeToken(tok) == tok, "token: raw");
        check(TwitchAuth::normalizeToken("  " + tok + "\n") == tok, "token: whitespace");
        check(TwitchAuth::normalizeToken("OAuth " + tok) == tok, "token: OAuth prefix");
        check(TwitchAuth::normalizeToken("oauth:" + tok) == tok, "token: oauth: prefix");
        check(TwitchAuth::normalizeToken("\"" + tok + "\"") == tok, "token: double quotes");
        check(TwitchAuth::normalizeToken("'OAuth " + tok + "'") == tok, "token: quoted OAuth");
        check(TwitchAuth::normalizeToken("auth-token=" + tok + ";") == tok, "token: cookie pair");
        check(TwitchAuth::normalizeToken("auth-token\t" + tok + "\t.twitch.tv\t/\tSession") == tok, "token: DevTools row");
        check(TwitchAuth::normalizeToken("Authorization: OAuth " + tok).isEmpty() == false, "token: header-ish stays non-empty");
        check(TwitchAuth::normalizeToken("   ").isEmpty(), "token: blank -> empty");
        check(TwitchAuth::looksLikeToken(tok), "token: plausible");
        check(!TwitchAuth::looksLikeToken("short"), "token: too short rejected");
        check(!TwitchAuth::looksLikeToken("abc def ghi jkl mno pqr stu"), "token: spaces rejected");
        check(!TwitchAuth::looksLikeToken("abcdefghij0123456789klmnopqrs$"), "token: bad char rejected");
        const QString red = TwitchAuth::redact("header Authorization=OAuth " + tok + " and " + tok, tok);
        check(!red.contains(tok) && red.contains("***"), "token: redact -> " + red);
        check(!TwitchAuth::redact("x OAuth zzzzzzzzzzzzzzzzzzzz", {}).contains("zzzz"), "token: redact OAuth pattern without known token");

        QTemporaryDir td;
        // secret file: owner-only, atomic overwrite
        const QString sf = td.path() + "/sub/twitch-token";
        check(TwitchAuth::writeSecretFile(sf, "one\n"), "secret file written");
        check(TwitchAuth::writeSecretFile(sf, tok.toUtf8()), "secret file overwritten");
        check(TwitchAuth::readSecretFile(sf) == tok.toUtf8(), "secret file roundtrip");
#ifndef Q_OS_WIN
        check(fileMode(sf) == 0600, QString("secret file mode is 0600 (got %1)").arg(fileMode(sf), 0, 8));
        check(QDir(td.path() + "/sub").entryList(QDir::Files).size() == 1, "no temp files left behind");
#endif
        // per-process streamlink config
        const QString cfg = TwitchAuth::createStreamConfig("OAuth " + tok, td.path() + "/cfg");
        check(!cfg.isEmpty() && QFile::exists(cfg), "stream config created");
        check(TwitchAuth::readSecretFile(cfg) == QByteArray("twitch-api-header=Authorization=OAuth " + tok.toUtf8() + "\nwebbrowser=false\n"),
              "stream config content");
#ifndef Q_OS_WIN
        check(fileMode(cfg) == 0600, QString("stream config mode is 0600 (got %1)").arg(fileMode(cfg), 0, 8));
#endif
        check(TwitchAuth::createStreamConfig("bad token!", td.path() + "/cfg").isEmpty(), "stream config refuses a malformed token");
        TwitchAuth::cleanupStaleConfigs(td.path() + "/cfg");
        check(!QFile::exists(cfg), "stale config removed");
        const QString cfg2 = TwitchAuth::createStreamConfig(tok, td.path() + "/cfg");
        TwitchAuth::removeStreamConfig(cfg2);
        check(!QFile::exists(cfg2), "stream config removed");

        // validate reply parsing
        auto okr = TwitchAuth::parseValidateReply(200, R"({"client_id":"x","login":"someone","scopes":[],"user_id":"1","expires_in":5011271})");
        check(okr.ok && okr.login == "someone" && okr.expiresInSeconds == 5011271, "validate: ok reply");
        check(!TwitchAuth::parseValidateReply(401, R"({"status":401,"message":"invalid access token"})").ok, "validate: 401 -> error");
        check(!TwitchAuth::parseValidateReply(0, {}, "Host not found").ok, "validate: network error");
        check(!TwitchAuth::parseValidateReply(200, "<html>").ok, "validate: garbage -> error");
        check(TwitchAuth::parseValidateReply(200, R"({"login":"a"})").expiresInSeconds == -1, "validate: no expiry");
#ifdef Q_OS_WIN
        const QByteArray blob = TwitchAuth::dpapiProtect(tok.toUtf8());
        check(!blob.isEmpty() && !blob.contains(tok.toUtf8()), "DPAPI protect (blob does not contain the token)");
        check(TwitchAuth::dpapiUnprotect(blob) == tok.toUtf8(), "DPAPI roundtrip");
        check(TwitchAuth::dpapiUnprotect("garbage").isEmpty(), "DPAPI rejects garbage");
#endif
    }

    // followed channels: GQL reply parsing, pagination merge, sorting, errors
    {
        using namespace TwitchFollows;
        const QByteArray b = buildRequestBody("abc");
        check(b.contains("\"cursor\":\"abc\"") && b.contains("follows(first: 100") && !b.contains("sha256Hash"), "follows: request body (plain query, cursor variable)");
        check(buildRequestBody({}).contains("\"cursor\":null"), "follows: first page has a null cursor");
        check(buildRequestBody({}, true).contains("followedLiveUsers"), "follows: fallback query");

        const FollowsPage p1 = parseReply(200, kFollowsPage1, QNetworkReply::NoError, {});
        check(p1.error == FollowsError::None && p1.viewerLogin == "viewerone" && p1.totalCount == 5, "follows: page 1 header");
        check(p1.channels.size() == 2, QString("follows: null node skipped (got %1)").arg(p1.channels.size()));
        check(p1.hasNext && p1.cursor == "c3", "follows: page 1 has next, cursor = last edge cursor (" + p1.cursor + ")");
        check(p1.channels[0].live && p1.channels[0].viewers == 1234 && p1.channels[0].game == "Celeste"
                  && p1.channels[0].title == "Speedrun practice" && p1.channels[0].previewUrl.endsWith("320x180.jpg"),
              "follows: live channel fields");
        check(!p1.channels[1].live && p1.channels[1].login == "bravo" && p1.channels[1].displayName == "bravo", "follows: offline channel, login lower-cased");

        const FollowsPage p2 = parseReply(200, kFollowsPage2, QNetworkReply::NoError, {});
        check(p2.error == FollowsError::None && !p2.hasNext, "follows: last page");
        check(p2.channels[0].live && p2.channels[0].game.isEmpty() && p2.channels[0].viewers == 20500, "follows: live without a game");

        QList<FollowedChannel> all;
        mergeInto(all, p1.channels);
        mergeInto(all, p2.channels);
        check(all.size() == 4, QString("follows: merge de-duplicates by id (got %1)").arg(all.size()));
        QList<FollowedChannel> live, off;
        for (const auto &c : std::as_const(all)) (c.live ? live : off) << c;
        sortLive(live);
        sortOffline(off);
        QStringList lo; for (const auto &c : std::as_const(live)) lo << c.login;
        check(lo == QStringList({"delta", "alpha", "echo"}), "follows: live sorted by viewers then name (" + lo.join(',') + ")");
        check(off.size() == 1 && off[0].login == "bravo", "follows: offline list");
        QList<FollowedChannel> names{{"1","z","Zed"},{"2","a","alice"},{"3","b","Bob"}};
        sortOffline(names);
        check(names[0].login == "a" && names[1].login == "b" && names[2].login == "z", "follows: offline sorted by name, case-insensitive");

        check(parseReply(200, kFollowsNotLoggedIn, QNetworkReply::NoError, {}).error == FollowsError::Unauthorized, "follows: currentUser null -> Unauthorized");
        check(parseReply(401, kFollowsUnauthorized, QNetworkReply::NoError, {}).error == FollowsError::Unauthorized, "follows: HTTP 401 -> Unauthorized");
        check(parseReply(200, kFollowsUnauthorized, QNetworkReply::NoError, {}).error == FollowsError::Unauthorized, "follows: 401 body -> Unauthorized");
        check(parseReply(200, kFollowsIntegrityObj, QNetworkReply::NoError, {}).error == FollowsError::Integrity, "follows: integrity error");
        check(parseReply(200, kFollowsSchema, QNetworkReply::NoError, {}).error == FollowsError::SchemaChanged, "follows: schema change detected");
        check(parseReply(200, kFollowsServiceError, QNetworkReply::NoError, {}).error == FollowsError::Http, "follows: service error is transient");
        check(parseReply(0, {}, QNetworkReply::HostNotFoundError, "Host not found").error == FollowsError::Network, "follows: network error");
        check(parseReply(503, "<html>", QNetworkReply::NoError, {}).error == FollowsError::Http, "follows: HTTP 503");
        check(parseReply(200, "<html>nope", QNetworkReply::NoError, {}).error == FollowsError::Unexpected, "follows: garbage -> Unexpected (no crash)");
        check(parseReply(200, "[]", QNetworkReply::NoError, {}).error != FollowsError::None, "follows: JSON array -> error");
        check(parseReply(200, R"({"data":{"currentUser":{"login":"x"}}})", QNetworkReply::NoError, {}).error == FollowsError::SchemaChanged, "follows: missing connection -> SchemaChanged");
        const FollowsPage nc = parseReply(200, R"({"data":{"currentUser":{"login":"x","follows":{"edges":[],"pageInfo":{"hasNextPage":true}}}}})", QNetworkReply::NoError, {});
        check(nc.error == FollowsError::None && !nc.hasNext, "follows: hasNext without a cursor stops paging");
        check(!errorText(FollowsError::Unauthorized).isEmpty() && errorText(FollowsError::None).isEmpty(), "follows: error texts");
        check(formatViewers(950) == "950" && formatViewers(1234) == "1.2K" && formatViewers(20500) == "20K" && formatViewers(1500000) == "1.5M", "follows: viewer formatting");
        check(channelUrl("alpha") == "https://www.twitch.tv/alpha", "follows: channel url");

        // fixture file (debug env var path) round trip
        QTemporaryDir fd;
        QFile ff(fd.path() + "/f.json");
        check(ff.open(QIODevice::WriteOnly) && ff.write(kFollowsPage2) > 0, "follows: fixture written");
        ff.close();
        check(parseFixtureFile(ff.fileName()).channels.size() == 3, "follows: fixture file parsed");
        check(parseFixtureFile(fd.path() + "/missing.json").error != FollowsError::None, "follows: missing fixture -> error");
    }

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
