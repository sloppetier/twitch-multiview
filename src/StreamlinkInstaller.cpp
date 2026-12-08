#include "StreamlinkInstaller.h"
#include "AppPaths.h"
#include "ZipExtractor.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QSysInfo>
#include <QThread>

namespace {
const char *kUserAgent = "TwitchMultiview/1.0 (+Qt)";

#ifdef Q_OS_LINUX
// The AppImage's AppRun is a bash script that starts python without "exec", so
// killing it would leave python (and the HTTP server) running. Make it exec.
void patchAppRun(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return;
    QByteArray text = f.readAll();
    f.close();
    const QByteArray from("\n\"${PYTHON}\" -m");
    if (!text.contains(from))
        return;
    text.replace(from, QByteArray("\nexec \"${PYTHON}\" -m"));
    const auto perms = f.permissions();
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(text);
        f.close();
        f.setPermissions(perms);
    }
}
#endif

QString stagingPath() { return AppPaths::dataDir() + QStringLiteral("/streamlink.new"); }
QString downloadPath() { return AppPaths::dataDir() + QStringLiteral("/streamlink.download"); }
}

StreamlinkInstaller::StreamlinkInstaller(const ProxyConfig &proxy, QObject *parent)
    : QObject(parent), m_proxy(proxy), m_nam(new QNetworkAccessManager(this))
{
    m_nam->setProxy(m_proxy.toNetworkProxy());
    m_nam->setTransferTimeout(60000);
}

StreamlinkInstaller::~StreamlinkInstaller()
{
    m_done = true;
    if (m_reply)
        m_reply->abort();
    if (m_proc) {
        m_proc->kill();
        m_proc->waitForFinished(3000);
    }
}

QString StreamlinkInstaller::releasesApiUrl()
{
#if defined(Q_OS_WIN)
    return QStringLiteral("https://api.github.com/repos/streamlink/windows-builds/releases/latest");
#elif defined(Q_OS_LINUX)
    return QStringLiteral("https://api.github.com/repos/streamlink/streamlink-appimage/releases/latest");
#else
    return {};
#endif
}

QString StreamlinkInstaller::pickAsset(const QStringList &names)
{
#if defined(Q_OS_WIN)
    // e.g. streamlink-8.6.3-1-py315-x86_64.zip (portable build, no installer)
    static const QRegularExpression re(QStringLiteral("^streamlink-[^+]*-x86_64\\.zip$"));
#elif defined(Q_OS_LINUX)
    const QString arch = QSysInfo::currentCpuArchitecture() == QLatin1String("arm64")
        ? QStringLiteral("aarch64") : QStringLiteral("x86_64");
    // e.g. streamlink+ffmpeg-8.6.3-1-cp315-cp315-manylinux_2_28_x86_64.AppImage
    // The "+ffmpeg" variant ships a static ffmpeg, used to remux fMP4 streams to MPEG-TS.
    const QRegularExpression re(QStringLiteral("^streamlink\\+ffmpeg-.*_%1\\.AppImage$").arg(arch));
#else
    static const QRegularExpression re(QStringLiteral("^$^"));
#endif
    for (const QString &n : names)
        if (re.match(n).hasMatch())
            return n;
    return {};
}

void StreamlinkInstaller::start()
{
    if (releasesApiUrl().isEmpty()) {
        fail(QStringLiteral("Автоустановка Streamlink поддерживается только в Windows и Linux. "
                            "Укажите путь к streamlink вручную."));
        return;
    }
    fetchRelease();
}

void StreamlinkInstaller::cancel()
{
    if (m_done)
        return;
    if (m_reply)
        m_reply->abort();
    if (m_proc)
        m_proc->kill();
    fail(QStringLiteral("Отменено пользователем"));
}

void StreamlinkInstaller::fail(const QString &message)
{
    if (m_done)
        return;
    m_done = true;
    if (m_file.isOpen())
        m_file.close();
    QDir(stagingPath()).removeRecursively();
    QDir(downloadPath()).removeRecursively();
    emit finished(false, message);
}

void StreamlinkInstaller::fetchRelease()
{
    emit status(QStringLiteral("Получение информации о последней версии…"));
    QNetworkRequest req{QUrl(releasesApiUrl())};
    req.setHeader(QNetworkRequest::UserAgentHeader, QByteArray(kUserAgent));
    req.setRawHeader("Accept", "application/vnd.github+json");
    m_reply = m_nam->get(req);
    connect(m_reply, &QNetworkReply::finished, this, &StreamlinkInstaller::onReleaseReply);
}

void StreamlinkInstaller::onReleaseReply()
{
    QNetworkReply *r = m_reply;
    r->deleteLater();
    if (m_done)
        return;
    if (r->error() != QNetworkReply::NoError) {
        fail(QStringLiteral("Не удалось получить список релизов: %1").arg(r->errorString()));
        return;
    }
    const QJsonObject obj = QJsonDocument::fromJson(r->readAll()).object();
    m_tag = obj.value(QStringLiteral("tag_name")).toString();
    QStringList names;
    QHash<QString, QJsonObject> byName;
    for (const QJsonValue &v : obj.value(QStringLiteral("assets")).toArray()) {
        const QJsonObject a = v.toObject();
        names << a.value(QStringLiteral("name")).toString();
        byName.insert(names.last(), a);
    }
    m_assetName = pickAsset(names);
    if (m_assetName.isEmpty()) {
        fail(QStringLiteral("В релизе %1 не найден подходящий файл для этой платформы").arg(m_tag));
        return;
    }
    const QJsonObject a = byName.value(m_assetName);
    startDownload(QUrl(a.value(QStringLiteral("browser_download_url")).toString()), m_assetName,
                  static_cast<qint64>(a.value(QStringLiteral("size")).toDouble()));
}

void StreamlinkInstaller::startDownload(const QUrl &url, const QString &fileName, qint64 size)
{
    QDir(downloadPath()).removeRecursively();
    QDir().mkpath(downloadPath());
    m_file.setFileName(downloadPath() + QLatin1Char('/') + fileName);
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        fail(QStringLiteral("Не удалось создать файл: %1").arg(m_file.errorString()));
        return;
    }
    emit status(QStringLiteral("Загрузка Streamlink %1 (%2 МБ)…")
                    .arg(m_tag)
                    .arg(size / 1048576.0, 0, 'f', 1));
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QByteArray(kUserAgent));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    m_reply = m_nam->get(req);
    connect(m_reply, &QNetworkReply::readyRead, this, [this] {
        if (m_reply)
            m_file.write(m_reply->readAll());
    });
    connect(m_reply, &QNetworkReply::downloadProgress, this, [this, size](qint64 rec, qint64 total) {
        emit progress(rec, total > 0 ? total : size);
    });
    connect(m_reply, &QNetworkReply::finished, this, &StreamlinkInstaller::onDownloadFinished);
}

void StreamlinkInstaller::onDownloadFinished()
{
    QNetworkReply *r = m_reply;
    r->deleteLater();
    if (m_done)
        return;
    if (r->error() != QNetworkReply::NoError) {
        fail(QStringLiteral("Ошибка загрузки: %1").arg(r->errorString()));
        return;
    }
    m_file.write(r->readAll());
    m_file.close();
    installFromFile();
}

void StreamlinkInstaller::installFromFile()
{
    const QString staging = stagingPath();
    QDir(staging).removeRecursively();
    QDir().mkpath(staging);
    const QString archive = m_file.fileName();

#if defined(Q_OS_WIN)
    emit status(QStringLiteral("Распаковка…"));
    emit progress(0, 0);
    auto *error = new QString;
    QThread *t = QThread::create([archive, staging, error] {
        ZipExtractor::extractAll(archive, staging, error);
    });
    connect(t, &QThread::finished, this, [this, t, error, staging] {
        t->deleteLater();
        const QString err = *error;
        delete error;
        if (m_done)
            return;
        if (!err.isEmpty()) {
            fail(err);
            return;
        }
        // Layout: streamlink-<ver>-py3xx-x86_64/bin/streamlink.exe
        QDirIterator it(staging, {QStringLiteral("streamlink.exe")}, QDir::Files, QDirIterator::Subdirectories);
        QString found;
        while (it.hasNext()) {
            const QString p = it.next();
            if (p.contains(QLatin1String("/bin/"))) { found = p; break; }
            if (found.isEmpty()) found = p;
        }
        if (found.isEmpty()) {
            fail(QStringLiteral("streamlink.exe не найден в архиве"));
            return;
        }
        QDirIterator ff(staging, {QStringLiteral("ffmpeg.exe")}, QDir::Files, QDirIterator::Subdirectories);
        m_ffmpegRel = ff.hasNext() ? QDir(staging).relativeFilePath(ff.next()) : QString();
        verify(staging, QDir(staging).relativeFilePath(found));
    });
    t->start();
#elif defined(Q_OS_LINUX)
    emit status(QStringLiteral("Распаковка AppImage…"));
    emit progress(0, 0);
    // Keep the AppImage itself executable (useful if the user wants to run it directly)
    QFile::setPermissions(archive, QFile::permissions(archive) | QFile::ExeOwner | QFile::ExeUser
                                       | QFile::ExeGroup | QFile::ExeOther);
    const QString image = staging + QStringLiteral("/streamlink.AppImage");
    if (!QFile::rename(archive, image)) {
        fail(QStringLiteral("Не удалось переместить AppImage"));
        return;
    }
    // --appimage-extract is handled by the AppImage runtime itself and does not need FUSE.
    m_proc = new QProcess(this);
    m_proc->setWorkingDirectory(staging);
    m_proc->setProcessChannelMode(QProcess::MergedChannels);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.remove(QStringLiteral("LD_LIBRARY_PATH"));
    m_proc->setProcessEnvironment(env);
    connect(m_proc, &QProcess::finished, this, [this, staging, image](int code, QProcess::ExitStatus st) {
        m_proc->deleteLater();
        if (m_done)
            return;
        const QString appRun = staging + QStringLiteral("/squashfs-root/AppRun");
        if (st == QProcess::NormalExit && code == 0 && QFileInfo(appRun).isExecutable()) {
            QFile::remove(image); // extracted copy is enough, saves ~40 MB
            patchAppRun(appRun);
            if (QFileInfo(staging + QStringLiteral("/squashfs-root/usr/bin/ffmpeg")).isExecutable())
                m_ffmpegRel = QStringLiteral("squashfs-root/usr/bin/ffmpeg");
            verify(staging, QStringLiteral("squashfs-root/AppRun"));
        } else {
            // Extraction failed: fall back to running the AppImage directly
            // (StreamlinkManager sets APPIMAGE_EXTRACT_AND_RUN=1 when FUSE is missing).
            QDir(staging + QStringLiteral("/squashfs-root")).removeRecursively();
            verify(staging, QStringLiteral("streamlink.AppImage"));
        }
    });
    connect(m_proc, &QProcess::errorOccurred, this, [this, staging](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart && !m_done)
            verify(staging, QStringLiteral("streamlink.AppImage"));
    });
    m_proc->start(image, {QStringLiteral("--appimage-extract")});
#else
    Q_UNUSED(archive);
    fail(QStringLiteral("Платформа не поддерживается"));
#endif
}

void StreamlinkInstaller::verify(const QString &stagingDir, const QString &relExe)
{
    emit status(QStringLiteral("Проверка установленного Streamlink…"));
    const QString exe = stagingDir + QLatin1Char('/') + relExe;
    auto *p = new QProcess(this);
    m_proc = p;
    p->setProcessChannelMode(QProcess::MergedChannels);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.remove(QStringLiteral("LD_LIBRARY_PATH"));
    if (relExe.endsWith(QLatin1String(".AppImage")) && !QFileInfo::exists(QStringLiteral("/dev/fuse")))
        env.insert(QStringLiteral("APPIMAGE_EXTRACT_AND_RUN"), QStringLiteral("1"));
    p->setProcessEnvironment(env);
    connect(p, &QProcess::finished, this, [this, p, stagingDir, relExe](int code, QProcess::ExitStatus st) {
        p->deleteLater();
        if (m_done)
            return;
        const QString out = QString::fromUtf8(p->readAll()).trimmed();
        if (st != QProcess::NormalExit || code != 0 || !out.contains(QLatin1String("streamlink"))) {
            fail(QStringLiteral("Streamlink не запускается: %1").arg(out.isEmpty() ? p->errorString() : out));
            return;
        }
        emit status(out);
        commit(stagingDir, relExe);
    });
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart && !m_done)
            fail(QStringLiteral("Streamlink не запускается: %1").arg(p->errorString()));
    });
    p->start(exe, {QStringLiteral("--version")});
}

void StreamlinkInstaller::commit(const QString &stagingDir, const QString &relExe)
{
    const QString finalDir = AppPaths::streamlinkDir();
    const QString oldDir = AppPaths::dataDir() + QStringLiteral("/streamlink.old");
    QDir(oldDir).removeRecursively();
    if (QFileInfo::exists(finalDir) && !QDir().rename(finalDir, oldDir)) {
        fail(QStringLiteral("Не удалось заменить старую версию (возможно, она запущена). "
                            "Остановите все трансляции и повторите."));
        return;
    }
    if (!QDir().rename(stagingDir, finalDir)) {
        QDir().rename(oldDir, finalDir);
        fail(QStringLiteral("Не удалось переместить новую версию в %1").arg(finalDir));
        return;
    }
    QDir(oldDir).removeRecursively();
    QDir(downloadPath()).removeRecursively();

    QSettings info(finalDir + QStringLiteral("/install.ini"), QSettings::IniFormat);
    info.setValue(QStringLiteral("executable"), relExe);
    info.setValue(QStringLiteral("version"), m_tag);
    info.setValue(QStringLiteral("asset"), m_assetName);
    info.setValue(QStringLiteral("ffmpeg"), m_ffmpegRel);
    info.sync();

    m_done = true;
    emit finished(true, QStringLiteral("Streamlink %1 установлен в %2").arg(m_tag, finalDir));
}
