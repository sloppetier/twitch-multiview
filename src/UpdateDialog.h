#pragma once
#include "Updater.h"

#include <QDialog>
#include <QPointer>

class QLabel;
class QProgressBar;
class QPushButton;
class QTextBrowser;

// "Check for updates" / "Update available" window: release notes of every newer version in the
// UI language, download size of the delta, then download + verify + swap with a progress bar.
class UpdateDialog : public QDialog
{
    Q_OBJECT
public:
    // With `known` set the result of the startup check is shown at once, otherwise it checks.
    UpdateDialog(const ProxyConfig &proxy, const UpdateCheckResult *known, QWidget *parent = nullptr);

    static QString formatSize(qint64 bytes);

signals:
    // Files are in place: the caller saves its state and starts `executable` again.
    void restartRequested(const QString &executable, const QString &version, bool streamlinkUpdate);
    void versionSkipped(const QString &version);

private:
    void startCheck();
    void showResult(const UpdateCheckResult &res);
    void startUpdate();
    void onInstalled(bool ok, const QString &error);

    ProxyConfig m_proxy;
    UpdateTarget m_target;
    UpdateCheckResult m_res;
    QString m_executable;
    QPointer<UpdateChecker> m_checker;
    QPointer<UpdateInstaller> m_installer;

    QLabel *m_title = nullptr;
    QTextBrowser *m_notes = nullptr;
    QLabel *m_info = nullptr;
    QProgressBar *m_progress = nullptr;
    QPushButton *m_update = nullptr;
    QPushButton *m_skip = nullptr;
    QPushButton *m_later = nullptr;
    QPushButton *m_page = nullptr;
    QPushButton *m_retry = nullptr;
};
