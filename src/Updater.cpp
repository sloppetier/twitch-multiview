#include "Updater.h"
#include "AppPaths.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QSettings>

using namespace UpdateCore;

namespace {
const char *kUserAgent = "TwitchMultiview/" TMV_VERSION " (+Qt; updater)";
constexpr int kTimeoutMs = 30000;
}

UpdateTarget UpdateTarget::current()
{
    UpdateTarget t;
    t.appDir = QCoreApplication::applicationDirPath();
    const QString appImage = qEnvironmentVariable("APPIMAGE");
    if (!appImage.isEmpty() && QFileInfo(appImage).isFile())
        t.appImagePath = QFileInfo(appImage).absoluteFilePath();
    t.variant = detectVariant(t.appDir, !t.appImagePath.isEmpty());
    t.currentVersion = QCoreApplication::applicationVersion();
    if (t.currentVersion.isEmpty())
        t.currentVersion = QStringLiteral(TMV_VERSION);
    if (AppPaths::isPortable()) {
        const QString ini = AppPaths::streamlinkDir() + QStringLiteral("/install.ini");
        if (QFileInfo::exists(ini))
            t.streamlinkInstalledVersion = QSettings(ini, QSettings::IniFormat).value(QStringLiteral("version")).toString();
    }
    return t;
}

static QNetworkAccessManager *makeNam(const ProxyConfig &proxy, QObject *parent)
{
    auto *nam = new QNetworkAccessManager(parent);
    nam->setProxy(proxy.toNetworkProxy());
    nam->setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);
    return nam;
}

// ================================================================ checker
UpdateChecker::UpdateChecker(const ProxyConfig &proxy, const UpdateTarget &target, const QString &lang, QObject *parent)
    : QObject(parent), m_nam(makeNam(proxy, this)), m_target(target), m_lang(lang)
{
}

QNetworkReply *UpdateChecker::get(const QUrl &url, bool api)
{
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QByteArray(kUserAgent));
    if (api) {
        req.setRawHeader("Accept", "application/vnd.github+json");
        req.setRawHeader("X-GitHub-Api-Version", "2022-11-28");
    }
    req.setTransferTimeout(kTimeoutMs);
    m_reply = m_nam->get(req);
    return m_reply;
}

void UpdateChecker::check()
{
    m_finished = false;
    m_res = UpdateCheckResult();
    const QUrl url(QStringLiteral("%1/repos/%2/releases?per_page=20").arg(apiBase(), QLatin1String(kRepo)));
    connect(get(url, true), &QNetworkReply::finished, this, &UpdateChecker::onReleases);
}

void UpdateChecker::abort()
{
    m_finished = true;
    if (m_reply)
        m_reply->abort();
}

QString UpdateChecker::replyError(QNetworkReply *r) const
{
    const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if ((code == 403 || code == 429) && r->rawHeader("X-RateLimit-Remaining") == "0") {
        const qint64 reset = r->rawHeader("X-RateLimit-Reset").toLongLong();
        const QString at = reset > 0 ? QDateTime::fromSecsSinceEpoch(reset).toLocalTime().toString(QStringLiteral("HH:mm"))
                                     : QStringLiteral("?");
        return tr("GitHub request limit reached for your IP address. Try again after %1.").arg(at);
    }
    if (code >= 400)
        return tr("GitHub answered with HTTP %1.").arg(code);
    switch (r->error()) {
    case QNetworkReply::HostNotFoundError:
    case QNetworkReply::ConnectionRefusedError:
    case QNetworkReply::TimeoutError:
    case QNetworkReply::OperationCanceledError:
    case QNetworkReply::TemporaryNetworkFailureError:
    case QNetworkReply::NetworkSessionFailedError:
    case QNetworkReply::UnknownNetworkError:
        return tr("No connection to GitHub (%1). Check the internet connection or the proxy settings.").arg(r->errorString());
    case QNetworkReply::ProxyConnectionRefusedError:
    case QNetworkReply::ProxyConnectionClosedError:
    case QNetworkReply::ProxyNotFoundError:
    case QNetworkReply::ProxyTimeoutError:
    case QNetworkReply::ProxyAuthenticationRequiredError:
    case QNetworkReply::UnknownProxyError:
        return tr("The proxy did not work: %1").arg(r->errorString());
    default:
        return r->errorString();
    }
}

void UpdateChecker::fail(const QString &msg)
{
    m_res.status = UpdateCheckResult::Error;
    m_res.error = msg;
    m_finished = true;
    emit finished(m_res);
}

void UpdateChecker::onReleases()
{
    QNetworkReply *r = qobject_cast<QNetworkReply *>(sender());
    r->deleteLater();
    if (m_finished)
        return;
    if (r->error() != QNetworkReply::NoError)
        return fail(replyError(r));
    QString err;
    const QList<ReleaseInfo> all = parseReleases(r->readAll(), &err);
    if (all.isEmpty() && !err.isEmpty())
        return fail(tr("Unexpected answer from GitHub: %1").arg(err));
    const QList<ReleaseInfo> newer = newerReleases(all, m_target.currentVersion);
    if (newer.isEmpty()) {
        m_res.status = UpdateCheckResult::UpToDate;
        m_finished = true;
        emit finished(m_res);
        return;
    }
    m_latest = newer.first();
    m_res.status = UpdateCheckResult::Available;
    m_res.latestVersion = m_latest.version;
    m_res.releasePage = m_latest.htmlUrl.isEmpty()
        ? QStringLiteral("https://github.com/%1/releases/latest").arg(QLatin1String(kRepo)) : m_latest.htmlUrl;
    m_res.notesMarkdown = combinedNotes(newer, m_lang);

    if (m_target.variant.isEmpty()) {
        m_res.manualReason = tr("This copy was not installed from a release package, so it cannot update itself.");
        return done();
    }
    const QString manifestName = QStringLiteral("update-manifest-%1.json").arg(m_target.variant);
    if (!m_latest.assetUrls.contains(manifestName)) {
        m_res.manualReason = tr("The new release has no automatic update for this package (%1).").arg(m_target.variant);
        return done();
    }
    fetchSums();
}

void UpdateChecker::fetchSums()
{
    const QString sumsUrl = m_latest.assetUrls.value(QStringLiteral("SHA256SUMS.txt"));
    if (sumsUrl.isEmpty() || !isAllowedDownloadUrl(QUrl(sumsUrl)))
        return fetchManifest();
    QNetworkReply *r = get(QUrl(sumsUrl), false);
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        if (m_finished)
            return;
        if (r->error() != QNetworkReply::NoError)
            return fail(replyError(r));
        const QString manifestName = QStringLiteral("update-manifest-%1.json").arg(m_target.variant);
        const QList<QByteArray> lines = r->readAll().split('\n');
        for (const QByteArray &line : lines) {
            const QList<QByteArray> parts = line.simplified().split(' ');
            if (parts.size() == 2 && (parts[1] == manifestName.toUtf8() || parts[1] == "*" + manifestName.toUtf8()))
                m_expectedManifestSha = parts[0].toLower();
        }
        fetchManifest();
    });
}

void UpdateChecker::fetchManifest()
{
    const QUrl url(m_latest.assetUrls.value(QStringLiteral("update-manifest-%1.json").arg(m_target.variant)));
    if (!isAllowedDownloadUrl(url)) {
        m_res.manualReason = tr("The update manifest is not on the expected download address.");
        return done();
    }
    connect(get(url, false), &QNetworkReply::finished, this, &UpdateChecker::onManifest);
}

void UpdateChecker::onManifest()
{
    QNetworkReply *r = qobject_cast<QNetworkReply *>(sender());
    r->deleteLater();
    if (m_finished)
        return;
    if (r->error() != QNetworkReply::NoError)
        return fail(replyError(r));
    const QByteArray data = r->readAll();
    if (!m_expectedManifestSha.isEmpty() && sha256Hex(data) != m_expectedManifestSha)
        return fail(tr("The update manifest does not match SHA256SUMS.txt; the update was not started."));
    QString err;
    Manifest m = parseManifest(data, &err);
    if (!m.valid)
        return fail(tr("The update manifest is invalid: %1").arg(err));
    if (m.variant != m_target.variant || compareVersions(m.version, m_latest.version) != 0)
        return fail(tr("The update manifest belongs to another package or version."));
    for (const ManifestFile &f : std::as_const(m.files)) {
        if (!isAllowedDownloadUrl(QUrl(f.url)))
            return fail(tr("The update manifest points to an unexpected download address."));
        if (m.variant == QLatin1String("appimage") && f.path != QLatin1String(kAppImagePath))
            return fail(tr("The update manifest is invalid: %1").arg(f.path));
    }

    // local state: hash only the files the new version has; previous = installed record
    QHash<QString, QString> local;
    QStringList previous;
    for (const ManifestFile &f : std::as_const(m.files)) {
        const QString p = f.path == QLatin1String(kAppImagePath) ? m_target.appImagePath
                                                                 : m_target.appDir + QLatin1Char('/') + f.path;
        if (!p.isEmpty() && QFileInfo(p).isFile() && QFileInfo(p).size() == f.size)
            local.insert(f.path, sha256OfFile(p));
    }
    if (m_target.appImagePath.isEmpty()) {
        QFile rec(m_target.appDir + QLatin1Char('/') + QLatin1String(kInstalledRecord));
        if (rec.open(QIODevice::ReadOnly))
            previous = recordedPaths(rec.readAll());
    }
    m_res.plan = makePlan(m, local, previous);
    m_res.manifest = m;
    m_res.canAutoUpdate = m_res.plan.error.isEmpty();
    m_res.streamlinkUpdate = !m.streamlinkVersion.isEmpty() && !m_target.streamlinkInstalledVersion.isEmpty()
        && compareVersions(m.streamlinkVersion, m_target.streamlinkInstalledVersion) > 0;
    done();
}

void UpdateChecker::done()
{
    m_finished = true;
    emit finished(m_res);
}

// ================================================================ installer
UpdateInstaller::UpdateInstaller(const ProxyConfig &proxy, const UpdateTarget &target, const UpdateCheckResult &check,
                                 QObject *parent)
    : QObject(parent), m_nam(makeNam(proxy, this)), m_target(target), m_check(check)
{
}

QString UpdateInstaller::targetPathFor(const QString &path) const
{
    if (path == QLatin1String(kAppImagePath))
        return m_target.appImagePath;
    return m_target.appDir + QLatin1Char('/') + path;
}

QString UpdateInstaller::stagedPathFor(const ManifestFile &f) const
{
    if (f.path == QLatin1String(kAppImagePath)) {
        const QFileInfo fi(m_target.appImagePath);
        return fi.absolutePath() + QStringLiteral("/.") + fi.fileName() + QStringLiteral(".tmv-new");
    }
    return m_staging + QLatin1Char('/') + f.path;
}

void UpdateInstaller::start()
{
    m_finished = false;
    for (const PlanItem &it : std::as_const(m_check.plan.items))
        if (it.action == Action::Download) {
            m_queue << it.file;
            m_totalBytes += it.file.downloadSize > 0 ? it.file.downloadSize : it.file.size;
        }
    // can we write next to the files we replace?
    const bool appImage = m_check.manifest.variant == QLatin1String("appimage");
    if (appImage && m_target.appImagePath.isEmpty())
        return fail(tr("Not running from an AppImage file."));
    const QString writeDir = appImage ? QFileInfo(m_target.appImagePath).absolutePath() : m_target.appDir;
    m_staging = m_target.appDir + QLatin1Char('/') + QLatin1String(kStagingDir);
    if (!appImage) {
        QDir(m_staging).removeRecursively();
        if (!QDir().mkpath(m_staging))
            return fail(notWritableMarker() + writeDir);
    }
    QFile probe(writeDir + QStringLiteral("/.tmv-write-test"));
    if (!probe.open(QIODevice::WriteOnly))
        return fail(notWritableMarker() + writeDir);
    probe.close();
    probe.remove();
    next();
}

void UpdateInstaller::cancel()
{
    if (m_reply)
        m_reply->abort();
    fail(tr("Update cancelled."));
}

void UpdateInstaller::fail(const QString &msg)
{
    if (m_finished)
        return;
    m_finished = true;
    if (m_reply)
        m_reply->abort();
    if (m_part.isOpen())
        m_part.close();
    for (const ManifestFile &f : std::as_const(m_queue)) {
        QFile::remove(stagedPathFor(f) + QStringLiteral(".part"));
        if (f.path == QLatin1String(kAppImagePath))
            QFile::remove(stagedPathFor(f));
    }
    if (!m_staging.isEmpty() && !msg.startsWith(notWritableMarker()))
        QDir(m_staging).removeRecursively();
    emit finished(false, msg);
}

void UpdateInstaller::next()
{
    if (m_finished)
        return;
    ++m_index;
    if (m_index >= m_queue.size())
        return finishSwap();
    const ManifestFile &f = m_queue[m_index];
    const QUrl url(f.url);
    if (!isAllowedDownloadUrl(url))
        return fail(tr("Unexpected download address for %1.").arg(f.path));
    const QString staged = stagedPathFor(f);
    QDir().mkpath(QFileInfo(staged).absolutePath());
    m_part.setFileName(staged + QStringLiteral(".part"));
    if (!m_part.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return fail(notWritableMarker() + QFileInfo(staged).absolutePath());
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QByteArray(kUserAgent));
    req.setTransferTimeout(kTimeoutMs);
    m_reply = m_nam->get(req);
    connect(m_reply, &QNetworkReply::readyRead, this, &UpdateInstaller::onReadyRead);
    connect(m_reply, &QNetworkReply::downloadProgress, this, [this, path = f.path](qint64 rec, qint64) {
        emit progress(m_doneBytes + rec, m_totalBytes, path);
    });
    connect(m_reply, &QNetworkReply::finished, this, &UpdateInstaller::onFileFinished);
}

void UpdateInstaller::onReadyRead()
{
    if (m_reply && m_part.isOpen())
        m_part.write(m_reply->readAll());
}

void UpdateInstaller::onFileFinished()
{
    QNetworkReply *r = m_reply;
    if (!r || m_finished)
        return;
    r->deleteLater();
    const ManifestFile &f = m_queue[m_index];
    if (r->error() != QNetworkReply::NoError) {
        const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        return fail(tr("Download of %1 failed: %2").arg(f.path, code >= 400 ? QStringLiteral("HTTP %1").arg(code) : r->errorString()));
    }
    m_part.write(r->readAll());
    const qint64 got = m_part.size();
    m_part.close();
    const QString staged = stagedPathFor(f);
    QFile::remove(staged);
    if (f.compression == QLatin1String("none")) {
        if (got != f.size || sha256OfFile(m_part.fileName()) != f.sha256)
            return fail(tr("%1: checksum mismatch, the download is damaged.").arg(f.path));
        if (!m_part.rename(staged))
            return fail(tr("Cannot write %1.").arg(QDir::toNativeSeparators(staged)));
    } else {
        if (!m_part.open(QIODevice::ReadOnly))
            return fail(tr("Cannot read %1.").arg(m_part.fileName()));
        bool ok = false;
        const QByteArray data = decompress(m_part.readAll(), f.compression, &ok);
        m_part.close();
        m_part.remove();
        if (!ok || data.size() != f.size || QString::fromLatin1(sha256Hex(data)) != f.sha256)
            return fail(tr("%1: checksum mismatch, the download is damaged.").arg(f.path));
        QFile out(staged);
        if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size() || !out.flush())
            return fail(tr("Cannot write %1.").arg(QDir::toNativeSeparators(staged)));
        out.close();
    }
    m_doneBytes += f.downloadSize > 0 ? f.downloadSize : f.size;
    emit progress(m_doneBytes, m_totalBytes, f.path);
    next();
}

void UpdateInstaller::finishSwap()
{
    QList<SwapItem> items;
    for (const ManifestFile &f : std::as_const(m_queue))
        items << SwapItem{targetPathFor(f.path), stagedPathFor(f), f.exec || f.path == QLatin1String(kAppImagePath)};
    for (const PlanItem &it : std::as_const(m_check.plan.items))
        if (it.action == Action::Remove && QFileInfo::exists(targetPathFor(it.file.path)))
            items << SwapItem{targetPathFor(it.file.path), QString(), false};
    QString err;
    if (!applySwap(items, &err))
        return fail(tr("Could not replace the files (%1). Nothing was changed.").arg(err));
    if (m_target.appImagePath.isEmpty()) {
        QSaveFile rec(m_target.appDir + QLatin1Char('/') + QLatin1String(kInstalledRecord));
        if (rec.open(QIODevice::WriteOnly)) {
            rec.write(installedRecord(m_check.manifest));
            rec.commit();
        }
        QDir(m_staging).removeRecursively();
    }
    m_finished = true;
    emit finished(true, QString());
}
