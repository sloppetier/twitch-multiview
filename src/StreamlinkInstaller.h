#pragma once
#include "ProxyConfig.h"

#include <QFile>
#include <QObject>
#include <QPointer>

class QNetworkAccessManager;
class QNetworkReply;
class QProcess;

// Downloads the official portable Streamlink build from GitHub releases and
// installs it into AppPaths::streamlinkDir() (never system-wide, no Python needed):
//   Windows: streamlink/windows-builds  -> *-x86_64.zip   (unpacked with miniz)
//   Linux:   streamlink/streamlink-appimage -> streamlink+ffmpeg-*-<arch>.AppImage (extracted with
//            --appimage-extract, so FUSE is not required at runtime)
class StreamlinkInstaller : public QObject
{
    Q_OBJECT
public:
    explicit StreamlinkInstaller(const ProxyConfig &proxy, QObject *parent = nullptr);
    ~StreamlinkInstaller() override;

    void start();
    void cancel();

    // Exposed for tests: picks the asset name for this platform from a list.
    static QString pickAsset(const QStringList &names);
    static QString releasesApiUrl();

signals:
    void status(const QString &text);
    void progress(qint64 received, qint64 total);
    void finished(bool ok, const QString &message);

private:
    void fetchRelease();
    void onReleaseReply();
    void startDownload(const QUrl &url, const QString &fileName, qint64 size);
    void onDownloadFinished();
    void installFromFile();
    void verify(const QString &stagingDir, const QString &relExe);
    void commit(const QString &stagingDir, const QString &relExe);
    void fail(const QString &message);

    ProxyConfig m_proxy;
    QNetworkAccessManager *m_nam = nullptr;
    QPointer<QNetworkReply> m_reply;
    QPointer<QProcess> m_proc;
    QFile m_file;
    QString m_tag;
    QString m_assetName;
    QString m_ffmpegRel;
    bool m_done = false;
};
