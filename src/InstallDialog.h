#pragma once
#include "ProxyConfig.h"
#include <QDialog>

class QLabel;
class QProgressBar;
class QPushButton;
class StreamlinkInstaller;

// Modal dialog that runs StreamlinkInstaller and shows its progress.
class InstallDialog : public QDialog
{
    Q_OBJECT
public:
    explicit InstallDialog(const ProxyConfig &proxy, QWidget *parent = nullptr);
    bool succeeded() const { return m_ok; }
    QString resultMessage() const { return m_message; }

protected:
    void showEvent(QShowEvent *e) override;
    void reject() override;

private:
    StreamlinkInstaller *m_installer;
    QLabel *m_status;
    QProgressBar *m_bar;
    QPushButton *m_button;
    bool m_started = false;
    bool m_finished = false;
    bool m_ok = false;
    QString m_message;
};
