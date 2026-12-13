#pragma once
#include <QByteArray>
#include <QString>

// Twitch "level 1" authorization: the user pastes the twitch.tv `auth-token` cookie.
// Streamlink gets it as `twitch-api-header=Authorization=OAuth <token>` from a private,
// short-lived config file (never on the command line, never in the INI settings).
namespace TwitchAuth {

// Accepts a raw token, "OAuth xxx", "oauth:xxx", "auth-token=xxx;", a DevTools row
// "auth-token<TAB>xxx<TAB>.twitch.tv...", with quotes/whitespace around -> bare token.
QString normalizeToken(const QString &input);
// Twitch web tokens are ~30 chars of [a-z0-9]; be a bit lenient.
bool looksLikeToken(const QString &token);

// Replaces the token and "OAuth <something>" with *** (for logs).
QString redact(QString text, const QString &token);

// ---- persistent storage (not QSettings plain text) ----
// Windows: DPAPI blob (base64) in the settings file. Other systems: <dataDir>/twitch-token, mode 0600.
QString loadToken();
bool saveToken(const QString &token); // empty token = delete
QString tokenStorageDescription();    // for the UI / docs

// File based store used on non-Windows systems (exposed for tests).
bool writeSecretFile(const QString &path, const QByteArray &data); // atomic, owner-only
QByteArray readSecretFile(const QString &path);

#ifdef Q_OS_WIN
QByteArray dpapiProtect(const QByteArray &plain);   // empty on failure
QByteArray dpapiUnprotect(const QByteArray &blob);  // empty on failure
#endif

// ---- per-process streamlink config ----
// Creates a private (owner-only) config file with the Twitch API header and returns its
// path; empty on failure. The caller deletes it as soon as streamlink has read it.
QString createStreamConfig(const QString &token, const QString &dir = {});
QString configDirectory();                 // private directory for the temp files
void removeStreamConfig(const QString &path);
void cleanupStaleConfigs(const QString &dir = {}); // leftovers of a crashed run

// ---- token validation (GET https://id.twitch.tv/oauth2/validate) ----
struct ValidateResult {
    bool ok = false;
    QString login;
    qint64 expiresInSeconds = -1; // -1 = not returned
    QString error;                // human readable (English source string)
};
ValidateResult parseValidateReply(int httpStatus, const QByteArray &body, const QString &networkError = {});
QString describeExpiry(qint64 seconds);

} // namespace TwitchAuth
