#include "TwitchAuth.h"
#include "AppPaths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryFile>

#ifdef Q_OS_WIN
#include <windows.h>
#include <wincrypt.h>
#else
#include <cstdio>
#include <unistd.h>
#endif

namespace {
const char kEntropy[] = "TwitchMultiview/auth-token";
const QString kConfigPattern = QStringLiteral("tmv-sl-*.conf");

QString tokenFilePath() { return AppPaths::dataDir() + QStringLiteral("/twitch-token"); }
} // namespace

QString TwitchAuth::normalizeToken(const QString &input)
{
    QString s = input;
    // line breaks / tabs / spaces separate words; quotes and ';' are noise around them
    const QStringList words = s.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    static const QRegularExpression strip(QStringLiteral("^[\"'`<(\\[]+|[\"'`>)\\],;]+$"));
    QStringList cleaned;
    for (QString w : words) {
        w.remove(strip);
        if (!w.isEmpty())
            cleaned << w;
    }
    for (QString &w : cleaned) {
        // "auth-token=xxx", "oauth:xxx", "OAuth:xxx"
        static const QRegularExpression prefix(QStringLiteral("^(?:auth-token=|oauth[:=])"),
                                               QRegularExpression::CaseInsensitiveOption);
        w.remove(prefix);
    }
    // drop leading label words: "OAuth", "auth-token", "Bearer"
    while (!cleaned.isEmpty()) {
        const QString l = cleaned.first().toLower();
        if (l.isEmpty() || l == QLatin1String("oauth") || l == QLatin1String("auth-token")
            || l == QLatin1String("bearer"))
            cleaned.removeFirst();
        else
            break;
    }
    return cleaned.isEmpty() ? QString() : cleaned.first();
}

bool TwitchAuth::looksLikeToken(const QString &token)
{
    static const QRegularExpression re(QStringLiteral("^[A-Za-z0-9_-]{20,128}$"));
    return re.match(token).hasMatch();
}

QString TwitchAuth::redact(QString text, const QString &token)
{
    if (!token.isEmpty())
        text.replace(token, QStringLiteral("***"));
    static const QRegularExpression re(QStringLiteral("(OAuth\\s+)[A-Za-z0-9_-]{8,}"),
                                       QRegularExpression::CaseInsensitiveOption);
    text.replace(re, QStringLiteral("\\1***"));
    return text;
}

// ---------------------------------------------------------------- secret files
bool TwitchAuth::writeSecretFile(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QString tmpName;
    { // the temporary file object is gone before the rename (Windows refuses to move an open file)
        QTemporaryFile tmp(path + QStringLiteral(".XXXXXX")); // created with mode 0600 on Unix
        tmp.setAutoRemove(false);
        if (!tmp.open())
            return false;
        tmpName = tmp.fileName();
        tmp.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
        if (tmp.write(data) != data.size() || !tmp.flush()) {
            tmp.close();
            QFile::remove(tmpName);
            return false;
        }
        tmp.close();
    }
#ifdef Q_OS_WIN
    const bool ok = MoveFileExW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(tmpName).utf16()),
                                reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(path).utf16()),
                                MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    const bool ok = ::rename(QFile::encodeName(tmpName).constData(), QFile::encodeName(path).constData()) == 0;
#endif
    if (!ok)
        QFile::remove(tmpName);
    return ok;
}

QByteArray TwitchAuth::readSecretFile(const QString &path)
{
    QFile f(path);
    if (!f.exists() || !f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
}

// ---------------------------------------------------------------- DPAPI
#ifdef Q_OS_WIN
QByteArray TwitchAuth::dpapiProtect(const QByteArray &plain)
{
    DATA_BLOB in{static_cast<DWORD>(plain.size()), reinterpret_cast<BYTE *>(const_cast<char *>(plain.constData()))};
    DATA_BLOB entropy{static_cast<DWORD>(sizeof(kEntropy) - 1), reinterpret_cast<BYTE *>(const_cast<char *>(kEntropy))};
    DATA_BLOB out{0, nullptr};
    if (!CryptProtectData(&in, L"Twitch Multiview", &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out))
        return {};
    QByteArray r(reinterpret_cast<const char *>(out.pbData), static_cast<int>(out.cbData));
    LocalFree(out.pbData);
    return r;
}

QByteArray TwitchAuth::dpapiUnprotect(const QByteArray &blob)
{
    DATA_BLOB in{static_cast<DWORD>(blob.size()), reinterpret_cast<BYTE *>(const_cast<char *>(blob.constData()))};
    DATA_BLOB entropy{static_cast<DWORD>(sizeof(kEntropy) - 1), reinterpret_cast<BYTE *>(const_cast<char *>(kEntropy))};
    DATA_BLOB out{0, nullptr};
    if (!CryptUnprotectData(&in, nullptr, &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out))
        return {};
    QByteArray r(reinterpret_cast<const char *>(out.pbData), static_cast<int>(out.cbData));
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return r;
}
#endif

// ---------------------------------------------------------------- token store
QString TwitchAuth::loadToken()
{
#ifdef Q_OS_WIN
    QSettings s;
    const QByteArray blob = QByteArray::fromBase64(s.value(QStringLiteral("twitch/tokenDpapi")).toByteArray());
    if (blob.isEmpty())
        return {};
    return normalizeToken(QString::fromUtf8(dpapiUnprotect(blob)));
#else
    const QString path = tokenFilePath();
    const QByteArray raw = readSecretFile(path);
    if (raw.isEmpty())
        return {};
    // somebody loosened the permissions: put them back
    QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner);
    return normalizeToken(QString::fromUtf8(raw));
#endif
}

bool TwitchAuth::saveToken(const QString &tokenIn)
{
    const QString token = normalizeToken(tokenIn);
#ifdef Q_OS_WIN
    QSettings s;
    if (token.isEmpty()) {
        s.remove(QStringLiteral("twitch/tokenDpapi"));
        s.sync();
        return s.status() == QSettings::NoError;
    }
    const QByteArray blob = dpapiProtect(token.toUtf8());
    if (blob.isEmpty())
        return false;
    s.setValue(QStringLiteral("twitch/tokenDpapi"), QString::fromLatin1(blob.toBase64()));
    s.sync();
    return s.status() == QSettings::NoError;
#else
    const QString path = tokenFilePath();
    if (token.isEmpty())
        return !QFile::exists(path) || QFile::remove(path);
    return writeSecretFile(path, token.toUtf8() + '\n');
#endif
}

QString TwitchAuth::tokenStorageDescription()
{
#ifdef Q_OS_WIN
    return QCoreApplication::translate("TwitchAuth", "encrypted with Windows DPAPI (only your Windows account can decrypt it)");
#else
    return QCoreApplication::translate("TwitchAuth", "in the file %1 (readable only by you, mode 0600)")
        .arg(QDir::toNativeSeparators(tokenFilePath()));
#endif
}

// ---------------------------------------------------------------- streamlink config
QString TwitchAuth::configDirectory()
{
#ifdef Q_OS_WIN
    QString base = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
#else
    // XDG_RUNTIME_DIR is a per-user 0700 tmpfs; fall back to /tmp with our own 0700 subfolder
    QString base = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (base.isEmpty() || !QFileInfo(base).isDir())
        base = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
#endif
#ifdef Q_OS_WIN
    const QString dir = base + QStringLiteral("/TwitchMultiview");
#else
    const QString dir = base + QStringLiteral("/twitch-multiview-") + QString::number(::geteuid());
#endif
    QDir().mkpath(dir);
    QFile::setPermissions(dir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return dir;
}

QString TwitchAuth::createStreamConfig(const QString &tokenIn, const QString &dirIn)
{
    const QString token = normalizeToken(tokenIn);
    if (!looksLikeToken(token))
        return {};
    const QString dir = dirIn.isEmpty() ? configDirectory() : dirIn;
    QDir().mkpath(dir);
    QTemporaryFile f(dir + QStringLiteral("/tmv-sl-XXXXXX.conf")); // 0600 on Unix
    f.setAutoRemove(false);
    if (!f.open())
        return {};
    f.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    // webbrowser=false: with a rejected token streamlink would otherwise start a visible Chrome
    // to fetch a client-integrity token (once per tile, on every retry). A valid token does
    // not need one.
    const QByteArray line = "twitch-api-header=Authorization=OAuth " + token.toUtf8() + "\nwebbrowser=false\n";
    if (f.write(line) != line.size() || !f.flush()) {
        f.close();
        QFile::remove(f.fileName());
        return {};
    }
    const QString name = f.fileName();
    f.close();
    return name;
}

void TwitchAuth::removeStreamConfig(const QString &path)
{
    if (!path.isEmpty())
        QFile::remove(path);
}

void TwitchAuth::cleanupStaleConfigs(const QString &dirIn)
{
    const QString dir = dirIn.isEmpty() ? configDirectory() : dirIn;
    const QDir d(dir);
    for (const QString &n : d.entryList({kConfigPattern}, QDir::Files))
        QFile::remove(d.filePath(n));
}

// ---------------------------------------------------------------- validate
QString TwitchAuth::describeExpiry(qint64 seconds)
{
    if (seconds <= 0)
        return {};
    const qint64 days = seconds / 86400;
    if (days >= 1)
        return QCoreApplication::translate("TwitchAuth", "%n day(s)", nullptr, int(days));
    const qint64 hours = seconds / 3600;
    if (hours >= 1)
        return QCoreApplication::translate("TwitchAuth", "%n hour(s)", nullptr, int(hours));
    return QCoreApplication::translate("TwitchAuth", "less than an hour");
}

TwitchAuth::ValidateResult TwitchAuth::parseValidateReply(int httpStatus, const QByteArray &body,
                                                          const QString &networkError)
{
    ValidateResult r;
    if (httpStatus == 401 || httpStatus == 403) {
        r.error = QCoreApplication::translate("TwitchAuth", "Twitch rejected the token (invalid or expired). Copy a fresh auth-token cookie.");
        return r;
    }
    if (httpStatus == 0 || httpStatus >= 500) {
        r.error = networkError.isEmpty()
            ? QCoreApplication::translate("TwitchAuth", "Twitch is not reachable (HTTP %1)").arg(httpStatus)
            : QCoreApplication::translate("TwitchAuth", "Network error: %1").arg(networkError);
        return r;
    }
    const QJsonObject o = QJsonDocument::fromJson(body).object();
    const QString login = o.value(QStringLiteral("login")).toString();
    if (httpStatus != 200 || login.isEmpty()) {
        r.error = QCoreApplication::translate("TwitchAuth", "Unexpected reply from Twitch (HTTP %1)").arg(httpStatus);
        return r;
    }
    r.ok = true;
    r.login = login;
    if (o.contains(QStringLiteral("expires_in")))
        r.expiresInSeconds = static_cast<qint64>(o.value(QStringLiteral("expires_in")).toDouble(-1));
    return r;
}
