#pragma once
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QString>

class QNetworkAccessManager;

// One followed channel (from Twitch's GQL API; `live` = it has a stream right now).
struct FollowedChannel {
    QString id;
    QString login;        // lower-case channel name
    QString displayName;
    QString avatarUrl;
    QString title;        // stream title (live only)
    QString game;         // category (live only)
    QString previewUrl;   // 320x180 thumbnail (live only)
    int viewers = 0;
    bool live = false;
};

enum class FollowsError {
    None,
    NoToken,       // no token configured
    Unauthorized,  // token rejected / expired
    Integrity,     // Twitch demands a client-integrity check
    SchemaChanged, // Twitch changed the GraphQL schema (our query no longer validates)
    Network,       // cannot reach Twitch
    Http,          // HTTP error / rate limit / server error
    Unexpected,    // reply is not what we expect
};

// Parsed result of one GQL reply (one page of up to 100 follows).
struct FollowsPage {
    QList<FollowedChannel> channels;
    bool hasNext = false;
    QString cursor;       // pass as `after` for the next page
    QString viewerLogin;  // account that owns the token
    int totalCount = -1;
    FollowsError error = FollowsError::None;
    QString detail;       // technical detail for the log (never contains the token)
};

// Result of loading the whole list (all pages).
struct FollowsResult {
    QList<FollowedChannel> channels; // unsorted, de-duplicated
    QString viewerLogin;
    FollowsError error = FollowsError::None;
    QString detail;
    bool liveOnly = false;           // fallback query: offline channels are unknown
};

namespace TwitchFollows {

constexpr int kPageSize = 100;
constexpr int kMaxPages = 60; // 6000 follows; Twitch itself caps follows far lower

QString endpoint();
QByteArray clientId();

// POST body for one page. liveOnly=true selects the fallback query (followedLiveUsers).
QByteArray buildRequestBody(const QString &cursor, bool liveOnly = false);

FollowsPage parseReply(int httpStatus, const QByteArray &body, QNetworkReply::NetworkError netError,
                       const QString &netErrorText, bool liveOnly = false);

// Appends `add` to `into` skipping channels that are already there (by id, then login).
void mergeInto(QList<FollowedChannel> &into, const QList<FollowedChannel> &add);

// Live: most viewers first (ties by name); offline: by display name, case-insensitive.
void sortLive(QList<FollowedChannel> &list);
void sortOffline(QList<FollowedChannel> &list);

QString errorText(FollowsError e);           // translated, for the user
QString formatViewers(int viewers);          // 950 / 12.3K / 1.2M
QString channelUrl(const QString &login);    // https://www.twitch.tv/<login>

// Reads a result from a JSON file with the same shape as a GQL reply (debug / fixtures).
FollowsPage parseFixtureFile(const QString &path, QString *error = nullptr);

} // namespace TwitchFollows

// Loads all pages of the followed list. One request at a time, through the given proxy.
class FollowsFetcher : public QObject
{
    Q_OBJECT
public:
    explicit FollowsFetcher(QObject *parent = nullptr);
    ~FollowsFetcher() override;

    void setProxy(const QNetworkProxy &proxy);
    bool isBusy() const { return m_busy; }
    void fetch(const QString &token);
    void cancel();

signals:
    void finished(const FollowsResult &result);

private:
    void requestPage();
    void finish(FollowsError e, const QString &detail);

    QNetworkAccessManager *m_nam = nullptr;
    QPointer<QNetworkReply> m_reply;
    QString m_token;
    bool m_busy = false;
    bool m_liveOnly = false;
    int m_pages = 0;
    QString m_cursor;
    FollowsResult m_result;
};
