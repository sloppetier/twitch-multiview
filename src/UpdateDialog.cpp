#include "UpdateDialog.h"
#include "I18n.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QTextBrowser>
#include <QUrl>
#include <QVBoxLayout>

using namespace UpdateCore;

UpdateDialog::UpdateDialog(const ProxyConfig &proxy, const UpdateCheckResult *known, QWidget *parent)
    : QDialog(parent), m_proxy(proxy), m_target(UpdateTarget::current())
{
    setWindowTitle(tr("Software update"));
    setAttribute(Qt::WA_DeleteOnClose);
    setMinimumSize(620, 480);
    // path to start again after the swap (the running file itself gets renamed)
    m_executable = m_target.appImagePath.isEmpty() ? QCoreApplication::applicationFilePath() : m_target.appImagePath;

    auto *lay = new QVBoxLayout(this);
    m_title = new QLabel(this);
    m_title->setWordWrap(true);
    m_title->setTextFormat(Qt::RichText);
    lay->addWidget(m_title);

    m_notes = new QTextBrowser(this);
    m_notes->setOpenExternalLinks(true);
    lay->addWidget(m_notes, 1);

    m_info = new QLabel(this);
    m_info->setWordWrap(true);
    m_info->setTextFormat(Qt::RichText);
    m_info->setOpenExternalLinks(true);
    lay->addWidget(m_info);

    m_progress = new QProgressBar(this);
    m_progress->hide();
    lay->addWidget(m_progress);

    auto *buttons = new QHBoxLayout;
    m_page = new QPushButton(tr("Release page"), this);
    m_skip = new QPushButton(tr("Skip this version"), this);
    m_retry = new QPushButton(tr("Try again"), this);
    m_later = new QPushButton(tr("Later"), this);
    m_update = new QPushButton(tr("Update and restart"), this);
    m_update->setDefault(true);
    buttons->addWidget(m_page);
    buttons->addStretch(1);
    buttons->addWidget(m_skip);
    buttons->addWidget(m_retry);
    buttons->addWidget(m_later);
    buttons->addWidget(m_update);
    lay->addLayout(buttons);

    connect(m_page, &QPushButton::clicked, this, [this] {
        QDesktopServices::openUrl(QUrl(m_res.releasePage.isEmpty()
            ? QStringLiteral("https://github.com/%1/releases/latest").arg(QLatin1String(kRepo)) : m_res.releasePage));
    });
    connect(m_skip, &QPushButton::clicked, this, [this] {
        QSettings().setValue(QStringLiteral("updates/skipVersion"), m_res.latestVersion);
        emit versionSkipped(m_res.latestVersion);
        close();
    });
    connect(m_retry, &QPushButton::clicked, this, &UpdateDialog::startCheck);
    connect(m_later, &QPushButton::clicked, this, &QDialog::close);
    connect(m_update, &QPushButton::clicked, this, &UpdateDialog::startUpdate);

    if (known)
        showResult(*known);
    else
        startCheck();
}

QString UpdateDialog::formatSize(qint64 bytes)
{
    return QLocale(I18n::current()).formattedDataSize(bytes, 1, QLocale::DataSizeTraditionalFormat);
}

void UpdateDialog::startCheck()
{
    m_title->setText(QStringLiteral("<b>%1</b>").arg(tr("Checking for updates…")));
    m_notes->clear();
    m_info->clear();
    for (QPushButton *b : {m_update, m_skip, m_retry})
        b->hide();
    m_later->setText(tr("Close"));
    m_progress->setRange(0, 0);
    m_progress->show();
    if (m_checker)
        m_checker->deleteLater();
    m_checker = new UpdateChecker(m_proxy, m_target, I18n::current(), this);
    connect(m_checker, &UpdateChecker::finished, this, &UpdateDialog::showResult);
    m_checker->check();
}

void UpdateDialog::showResult(const UpdateCheckResult &res)
{
    m_res = res;
    m_progress->hide();
    m_progress->setRange(0, 100);
    for (QPushButton *b : {m_update, m_skip, m_retry})
        b->hide();
    m_later->setText(tr("Close"));
    QSettings().setValue(QStringLiteral("updates/lastCheck"), QDateTime::currentDateTimeUtc());

    if (res.status == UpdateCheckResult::Error) {
        m_title->setText(QStringLiteral("<b>%1</b>").arg(tr("Could not check for updates")));
        m_info->setText(res.error.toHtmlEscaped());
        m_retry->show();
        return;
    }
    if (res.status == UpdateCheckResult::UpToDate) {
        m_title->setText(QStringLiteral("<b>%1</b>").arg(tr("You have the latest version (%1).").arg(m_target.currentVersion)));
        m_notes->hide();
        return;
    }
    m_notes->show();
    m_title->setText(tr("<b>Twitch Multiview %1 is available</b> — you have %2.")
                         .arg(res.latestVersion.toHtmlEscaped(), m_target.currentVersion.toHtmlEscaped()));
    m_notes->setMarkdown(res.notesMarkdown.isEmpty() ? tr("No release notes.") : res.notesMarkdown);
    m_skip->show();
    m_later->setText(tr("Later"));
    if (!res.canAutoUpdate) {
        m_info->setText(tr("%1<br>Download the new version from the <a href=\"%2\">release page</a>.")
                            .arg(res.manualReason.toHtmlEscaped(), res.releasePage.toHtmlEscaped()));
        return;
    }
    QString info;
    if (res.plan.downloads == 0)
        info = tr("All files are already up to date; only the version record changes.");
    else
        info = tr("Download: <b>%1</b> — only new and changed files: %2 of %3 (the full version is %4).")
                   .arg(formatSize(res.plan.downloadBytes)).arg(res.plan.downloads).arg(res.manifest.files.size())
                   .arg(formatSize(res.plan.totalBytes));
    if (res.plan.removals > 0)
        info += QLatin1Char(' ') + tr("Files no longer needed: %1 (will be removed).").arg(res.plan.removals);
    if (res.streamlinkUpdate)
        info += QStringLiteral("<br>") + tr("The bundled Streamlink will be updated to %1 after the restart.")
                                            .arg(res.manifest.streamlinkVersion.toHtmlEscaped());
    info += QStringLiteral("<br><span style=\"color: gray;\">%1</span>")
                .arg(tr("Your settings, account and the data folder are not touched."));
    m_info->setText(info);
    m_update->show();
    m_update->setFocus();
}

void UpdateDialog::startUpdate()
{
    for (QPushButton *b : {m_update, m_skip, m_retry})
        b->hide();
    m_later->setText(tr("Cancel"));
    disconnect(m_later, &QPushButton::clicked, this, &QDialog::close);
    connect(m_later, &QPushButton::clicked, this, [this] {
        if (m_installer)
            m_installer->cancel();
        else
            close();
    });
    m_progress->setValue(0);
    m_progress->show();
    m_installer = new UpdateInstaller(m_proxy, m_target, m_res, this);
    connect(m_installer, &UpdateInstaller::progress, this, [this](qint64 done, qint64 total, const QString &file) {
        m_progress->setValue(total > 0 ? int(done * 100 / total) : 100);
        m_progress->setFormat(QStringLiteral("%p% — ") + file);
    });
    connect(m_installer, &UpdateInstaller::finished, this, &UpdateDialog::onInstalled);
    m_installer->start();
}

void UpdateDialog::onInstalled(bool ok, const QString &error)
{
    m_installer->deleteLater();
    m_installer = nullptr;
    if (ok) {
        m_progress->setValue(100);
        m_progress->setFormat(tr("Done — restarting…"));
        emit restartRequested(m_executable, m_res.latestVersion, m_res.streamlinkUpdate);
        return;
    }
    m_progress->hide();
    m_later->setText(tr("Close"));
    if (error.startsWith(UpdateInstaller::notWritableMarker())) {
        const QString dir = QDir::toNativeSeparators(error.mid(UpdateInstaller::notWritableMarker().size()));
        m_info->setText(tr("The application folder cannot be written (%1), so the update cannot be installed here.<br>"
                           "Download the new version from the <a href=\"%2\">release page</a>, or move the application "
                           "to a folder you can write to.").arg(dir.toHtmlEscaped(), m_res.releasePage.toHtmlEscaped()));
    } else {
        m_info->setText(tr("The update failed: %1<br>Nothing was changed. You can try again or download the new version "
                           "from the <a href=\"%2\">release page</a>.").arg(error.toHtmlEscaped(), m_res.releasePage.toHtmlEscaped()));
        m_retry->show();
    }
}
