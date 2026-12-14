#pragma once
#include "ProxyConfig.h"
#include "UpdateCore.h"

#include <QFile>
#include <QObject>
#include <QPointer>

class QNetworkAccessManager;
class QNetworkReply;

// Where this copy of the app lives and how it is packaged.
struct UpdateTarget {
    QString appDir;        // folder with the executable (and update-installed.json)
    QString appImagePath;  // $APPIMAGE when running as an AppImage, else ""
    QString variant;       // see UpdateCore::detectVariant
    QString currentVersion;
    QString streamlinkInstalledVersion; // version in data/streamlink/install.ini of a portable build
    static UpdateTarget current();
};

struct UpdateCheckResult {
    enum Status { UpToDate, Available, Error };
    Status status = Error;
    QString error;
    QString latestVersion;
    QString releasePage;        // html url of the newest release
    QString notesMarkdown;      // combined notes of all newer releases, UI language
    bool canAutoUpdate = false; // manifest found for this variant and plan is valid
    QString manualReason;       // why only a manual update is possible
    UpdateCore::Manifest manifest;
    UpdateCore::Plan plan;
    bool streamlinkUpdate = false; // bundled Streamlink is older than the release's
};

// Checks GitHub releases (through the app proxy): newest version, notes and — when this
// installation knows its variant — the delta plan against the local files.
class UpdateChecker : public QObject
{
    Q_OBJECT
public:
    UpdateChecker(const ProxyConfig &proxy, const UpdateTarget &target, const QString &lang, QObject *parent = nullptr);
    void check();
    void abort();

signals:
    void finished(const UpdateCheckResult &result);

private:
    QNetworkReply *get(const QUrl &url, bool api);
    void onReleases();
    void fetchSums();
    void fetchManifest();
    void onManifest();
    void done();
    void fail(const QString &msg);
    QString replyError(QNetworkReply *r) const;

    QNetworkAccessManager *m_nam;
    UpdateTarget m_target;
    QString m_lang;
    UpdateCheckResult m_res;
    QPointer<QNetworkReply> m_reply;
    UpdateCore::ReleaseInfo m_latest;
    QByteArray m_expectedManifestSha;
    bool m_finished = false;
};

// Downloads the files of a plan into <appDir>/.tmv-update, verifies them and swaps them in.
class UpdateInstaller : public QObject
{
    Q_OBJECT
public:
    UpdateInstaller(const ProxyConfig &proxy, const UpdateTarget &target, const UpdateCheckResult &check,
                    QObject *parent = nullptr);
    void start();
    void cancel();

    static QString notWritableMarker() { return QStringLiteral("NOT_WRITABLE"); }

signals:
    void progress(qint64 done, qint64 total, const QString &file);
    // ok=false: nothing was changed (rolled back); error starts with notWritableMarker() when
    // the app folder cannot be written.
    void finished(bool ok, const QString &error);

private:
    void next();
    void onReadyRead();
    void onFileFinished();
    void finishSwap();
    void fail(const QString &msg);
    QString stagedPathFor(const UpdateCore::ManifestFile &f) const;
    QString targetPathFor(const QString &path) const;

    QNetworkAccessManager *m_nam;
    UpdateTarget m_target;
    UpdateCheckResult m_check;
    QList<UpdateCore::ManifestFile> m_queue;
    int m_index = -1;
    qint64 m_doneBytes = 0;
    qint64 m_totalBytes = 0;
    QString m_staging;
    QFile m_part;
    QPointer<QNetworkReply> m_reply;
    bool m_finished = false;
};
