#include "TwitchFollows.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QSet>
#include <QTimer>
#include <QUrl>
#include <algorithm>

namespace {

// Plain query text (no persisted-query hashes: those change). `follows` carries the live stream of
// every followed channel, so one paginated query gives both the live and the offline lists.
// Validated anonymously against gql.twitch.tv (field typos give "Cannot query field", a valid
// query gives `currentUser: null` without a token).
const char kFollowsQuery[] =
    "query TmvFollows($cursor: Cursor) { currentUser { id login displayName "
    "follows(first: 100, after: $cursor) { totalCount edges { cursor node { id login displayName "
    "profileImageURL(width: 70) stream { id title viewersCount previewImageURL(width: 320, height: 180) "
    "game { id displayName } } } } pageInfo { hasNextPage } } } }";

// Fallback if `follows` stops validating: only the live followed channels.
const char kLiveQuery[] =
    "query TmvFollowedLive($cursor: Cursor) { currentUser { id login displayName "
    "followedLiveUsers(first: 100, after: $cursor) { edges { cursor node { id login displayName "
    "profileImageURL(width: 70) stream { id title viewersCount previewImageURL(width: 320, height: 180) "
    "game { id displayName } } } } pageInfo { hasNextPage } } } }";

QString tr(const char *s) { return QCoreApplication::translate("TwitchFollows", s); }

FollowsPage fail(FollowsError e, const QString &detail)
{
    FollowsPage p;
    p.error = e;
    p.detail = detail;
    return p;
}

} // namespace

namespace TwitchFollows {

QString endpoint()
{
    // Test hook: TMV_GQL_URL may point to a local fake server (loopback only, so the token cannot be sent elsewhere).
    const QUrl override(qEnvironmentVariable("TMV_GQL_URL"));
    if (override.isValid() && (override.host() == QLatin1String("127.0.0.1") || override.host() == QLatin1String("localhost")))
        return override.toString();
    return QStringLiteral("https://gql.twitch.tv/gql");
}
QByteArray clientId() { return QByteArrayLiteral("kimne78kx3ncx6brgo4mv6wki5h1ko"); } // Twitch web client

QByteArray buildRequestBody(const QString &cursor, bool liveOnly)
{
    QJsonObject vars;
    vars.insert(QStringLiteral("cursor"), cursor.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(cursor));
    QJsonObject o;
    o.insert(QStringLiteral("query"), QString::fromLatin1(liveOnly ? kLiveQuery : kFollowsQuery));
    o.insert(QStringLiteral("variables"), vars);
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

static FollowedChannel parseNode(const QJsonObject &node)
{
    FollowedChannel c;
    c.id = node.value(QStringLiteral("id")).toString();
    c.login = node.value(QStringLiteral("login")).toString().toLower();
    c.displayName = node.value(QStringLiteral("displayName")).toString();
    if (c.displayName.isEmpty())
        c.displayName = c.login;
    c.avatarUrl = node.value(QStringLiteral("profileImageURL")).toString();
    const QJsonValue st = node.value(QStringLiteral("stream"));
    if (st.isObject()) {
        const QJsonObject s = st.toObject();
        c.live = true;
        c.title = s.value(QStringLiteral("title")).toString().simplified();
        c.viewers = s.value(QStringLiteral("viewersCount")).toInt();
        c.previewUrl = s.value(QStringLiteral("previewImageURL")).toString();
        const QJsonValue g = s.value(QStringLiteral("game"));
        if (g.isObject())
            c.game = g.toObject().value(QStringLiteral("displayName")).toString();
    }
    return c;
}

FollowsPage parseReply(int httpStatus, const QByteArray &body, QNetworkReply::NetworkError netError,
                       const QString &netErrorText, bool liveOnly)
{
    if (httpStatus == 401 || httpStatus == 403)
        return fail(FollowsError::Unauthorized, QStringLiteral("HTTP %1").arg(httpStatus));
    if (httpStatus == 0 && netError != QNetworkReply::NoError)
        return fail(FollowsError::Network, netErrorText);
    if (httpStatus >= 400 || (httpStatus == 0 && body.isEmpty()))
        return fail(FollowsError::Http, QStringLiteral("HTTP %1").arg(httpStatus));

    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
    if (!doc.isObject())
        return fail(FollowsError::Unexpected, QStringLiteral("not JSON: %1").arg(pe.errorString()));
    const QJsonObject root = doc.object();

    // {"error":"Unauthorized","status":401,"message":"The \"Authorization\" token is invalid."}
    if (root.value(QStringLiteral("status")).toInt() == 401
        || root.value(QStringLiteral("error")).toString() == QLatin1String("Unauthorized"))
        return fail(FollowsError::Unauthorized, root.value(QStringLiteral("message")).toString());

    // GraphQL errors: [{"message": "..."}]
    QStringList messages;
    const QJsonArray errs = root.value(QStringLiteral("errors")).toArray();
    for (const QJsonValue &e : errs)
        messages << e.toObject().value(QStringLiteral("message")).toString();
    const QString joined = messages.join(QStringLiteral("; "));
    if (!errs.isEmpty()) {
        const QString low = joined.toLower();
        if (low.contains(QLatin1String("integrity")))
            return fail(FollowsError::Integrity, joined);
        if (low.contains(QLatin1String("cannot query field")) || low.contains(QLatin1String("unknown argument"))
            || low.contains(QLatin1String("unknown type")) || low.contains(QLatin1String("validation"))
            || low.contains(QLatin1String("syntax error")) || low.contains(QLatin1String("variable \"")))
            return fail(FollowsError::SchemaChanged, joined);
        if (low.contains(QLatin1String("unauthorized")) || low.contains(QLatin1String("invalid oauth"))
            || low.contains(QLatin1String("authentication")))
            return fail(FollowsError::Unauthorized, joined);
        if (low.contains(QLatin1String("service")) || low.contains(QLatin1String("timeout"))
            || low.contains(QLatin1String("rate")))
            return fail(FollowsError::Http, joined);
        // partial data with errors is still usable below; otherwise report it
        if (!root.value(QStringLiteral("data")).isObject()
            || root.value(QStringLiteral("data")).toObject().value(QStringLiteral("currentUser")).isNull())
            return fail(FollowsError::Unexpected, joined);
    }

    const QJsonValue cu = root.value(QStringLiteral("data")).toObject().value(QStringLiteral("currentUser"));
    if (!cu.isObject())
        return fail(FollowsError::Unauthorized, QStringLiteral("currentUser is null"));
    const QJsonObject user = cu.toObject();

    FollowsPage page;
    page.viewerLogin = user.value(QStringLiteral("login")).toString();
    const QJsonValue conn = user.value(liveOnly ? QStringLiteral("followedLiveUsers") : QStringLiteral("follows"));
    if (!conn.isObject())
        return fail(FollowsError::SchemaChanged, QStringLiteral("no follows connection in the reply"));
    const QJsonObject c = conn.toObject();
    page.totalCount = c.value(QStringLiteral("totalCount")).isDouble() ? c.value(QStringLiteral("totalCount")).toInt() : -1;
    QString lastCursor;
    for (const QJsonValue &ev : c.value(QStringLiteral("edges")).toArray()) {
        const QJsonObject edge = ev.toObject();
        lastCursor = edge.value(QStringLiteral("cursor")).toString(lastCursor);
        const QJsonValue nv = edge.value(QStringLiteral("node"));
        if (!nv.isObject()) // deleted / banned accounts come as null
            continue;
        const FollowedChannel ch = parseNode(nv.toObject());
        if (!ch.login.isEmpty())
            page.channels << ch;
    }
    const QJsonObject pi = c.value(QStringLiteral("pageInfo")).toObject();
    page.hasNext = pi.value(QStringLiteral("hasNextPage")).toBool(false);
    page.cursor = lastCursor.isEmpty() ? pi.value(QStringLiteral("endCursor")).toString() : lastCursor;
    if (page.cursor.isEmpty())
        page.hasNext = false; // cannot continue without a cursor (avoids an endless loop)
    return page;
}

void mergeInto(QList<FollowedChannel> &into, const QList<FollowedChannel> &add)
{
    QSet<QString> ids, logins;
    for (const FollowedChannel &c : std::as_const(into)) {
        if (!c.id.isEmpty()) ids.insert(c.id);
        logins.insert(c.login);
    }
    for (const FollowedChannel &c : add) {
        if ((!c.id.isEmpty() && ids.contains(c.id)) || logins.contains(c.login))
            continue;
        if (!c.id.isEmpty()) ids.insert(c.id);
        logins.insert(c.login);
        into << c;
    }
}

void sortLive(QList<FollowedChannel> &list)
{
    std::stable_sort(list.begin(), list.end(), [](const FollowedChannel &a, const FollowedChannel &b) {
        if (a.viewers != b.viewers)
            return a.viewers > b.viewers;
        return a.displayName.compare(b.displayName, Qt::CaseInsensitive) < 0;
    });
}

void sortOffline(QList<FollowedChannel> &list)
{
    std::stable_sort(list.begin(), list.end(), [](const FollowedChannel &a, const FollowedChannel &b) {
        return a.displayName.compare(b.displayName, Qt::CaseInsensitive) < 0;
    });
}

QString errorText(FollowsError e)
{
    switch (e) {
    case FollowsError::None: return {};
    case FollowsError::NoToken:
        return tr("Log in first: Settings → Twitch account.");
    case FollowsError::Unauthorized:
        return tr("Twitch rejected the account token (expired or invalid). Copy a fresh auth-token in Settings → Twitch account.");
    case FollowsError::Integrity:
        return tr("Twitch asked for an additional integrity check, which this app cannot do. Try again later.");
    case FollowsError::SchemaChanged:
        return tr("Twitch changed its internal API, so the followed list cannot be loaded. Please update the application.");
    case FollowsError::Network:
        return tr("Cannot reach Twitch (check the network and proxy settings).");
    case FollowsError::Http:
        return tr("Twitch is temporarily unavailable or limits requests. Try again later.");
    case FollowsError::Unexpected:
        return tr("Unexpected reply from Twitch. Details are in the log.");
    }
    return {};
}

QString formatViewers(int v)
{
    if (v < 1000)
        return QString::number(v);
    if (v < 10000)
        return QString::number(v / 1000.0, 'f', 1) + QLatin1Char('K');
    if (v < 1000000)
        return QString::number(v / 1000) + QLatin1Char('K');
    return QString::number(v / 1000000.0, 'f', 1) + QLatin1Char('M');
}

QString channelUrl(const QString &login)
{
    return QStringLiteral("https://www.twitch.tv/") + login;
}

FollowsPage parseFixtureFile(const QString &path, QString *error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = f.errorString();
        return fail(FollowsError::Unexpected, f.errorString());
    }
    return parseReply(200, f.readAll(), QNetworkReply::NoError, {}, false);
}

} // namespace TwitchFollows

// ---------------------------------------------------------------- fetcher
FollowsFetcher::FollowsFetcher(QObject *parent) : QObject(parent)
{
    m_nam = new QNetworkAccessManager(this);
}

FollowsFetcher::~FollowsFetcher() = default;

void FollowsFetcher::setProxy(const QNetworkProxy &proxy)
{
    m_nam->setProxy(proxy);
}

void FollowsFetcher::cancel()
{
    m_busy = false;
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
    }
    m_token.clear();
}

void FollowsFetcher::fetch(const QString &token)
{
    if (m_busy)
        return;
    m_busy = true;
    m_token = token;
    m_pages = 0;
    m_liveOnly = false;
    m_cursor.clear();
    m_result = {};

    // Debug / demo: TMV_FOLLOWS_FIXTURE=<file with a GQL-shaped reply> instead of the network.
    const QString fixture = qEnvironmentVariable("TMV_FOLLOWS_FIXTURE");
    if (!fixture.isEmpty()) {
        QTimer::singleShot(0, this, [this, fixture] {
            QString err;
            const FollowsPage p = TwitchFollows::parseFixtureFile(fixture, &err);
            m_result.channels = p.channels;
            m_result.viewerLogin = p.viewerLogin;
            finish(p.error, p.detail);
        });
        return;
    }
    requestPage();
}

void FollowsFetcher::requestPage()
{
    QNetworkRequest req{QUrl(TwitchFollows::endpoint())};
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setRawHeader("Client-Id", TwitchFollows::clientId());
    req.setRawHeader("Authorization", "OAuth " + m_token.toUtf8());
    req.setTransferTimeout(20000);
    m_reply = m_nam->post(req, TwitchFollows::buildRequestBody(m_cursor, m_liveOnly));
    connect(m_reply, &QNetworkReply::finished, this, [this] {
        QNetworkReply *r = m_reply;
        if (!r || !m_busy)
            return;
        const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const FollowsPage p = TwitchFollows::parseReply(status, r->readAll(), r->error(), r->errorString(), m_liveOnly);
        r->deleteLater();
        m_reply = nullptr;

        if (p.error == FollowsError::SchemaChanged && !m_liveOnly && m_pages == 0) {
            m_liveOnly = true; // try the smaller query; the offline list is then unknown
            m_result.liveOnly = true;
            requestPage();
            return;
        }
        if (p.error != FollowsError::None) {
            finish(p.error, p.detail);
            return;
        }
        ++m_pages;
        m_result.viewerLogin = p.viewerLogin;
        TwitchFollows::mergeInto(m_result.channels, p.channels);
        if (p.hasNext && p.cursor != m_cursor && m_pages < TwitchFollows::kMaxPages) {
            m_cursor = p.cursor;
            requestPage();
            return;
        }
        finish(FollowsError::None, {});
    });
}

void FollowsFetcher::finish(FollowsError e, const QString &detail)
{
    m_busy = false;
    m_token.clear();
    m_result.error = e;
    m_result.detail = detail;
    if (e != FollowsError::None)
        m_result.channels.clear();
    emit finished(m_result);
}
