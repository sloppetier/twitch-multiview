#pragma once
#include "AppSettings.h"
#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QToolButton;
class QSpinBox;
class QNetworkAccessManager;
class StreamlinkManager;

class SettingsDialog : public QDialog
{
    Q_OBJECT
public:
    SettingsDialog(const AppSettings &current, StreamlinkManager *manager, QWidget *parent = nullptr);
    AppSettings result() const;
    void accept() override;

signals:
    void installRequested(const ProxyConfig &proxy);

private:
    QWidget *buildStreamlinkPage();
    QWidget *buildProxyPage();
    QWidget *buildPlaybackPage();
    QWidget *buildInterfacePage();
    QWidget *buildTwitchPage();
    void checkTwitchToken();
    void updateTwitchUi();
    QString twitchTokenFromUi() const;
    ProxyConfig proxyFromUi() const;
    void updateProxyUi();
    void refreshStreamlinkInfo();
    void testProxy();

    AppSettings m_settings;
    StreamlinkManager *m_manager;
    QNetworkAccessManager *m_nam;

    // streamlink
    QLabel *m_slInfo = nullptr;
    QLineEdit *m_customPath = nullptr;
    QComboBox *m_defaultQuality = nullptr;
    QCheckBox *m_lowLatency = nullptr;
    QLineEdit *m_extraArgs = nullptr;
    QCheckBox *m_remux = nullptr;
    QLineEdit *m_ffmpegPath = nullptr;
    // proxy
    QComboBox *m_proxyType = nullptr;
    QLineEdit *m_proxyHost = nullptr;
    QSpinBox *m_proxyPort = nullptr;
    QLineEdit *m_proxyUser = nullptr;
    QLineEdit *m_proxyPass = nullptr;
    QCheckBox *m_remoteDns = nullptr;
    QLabel *m_proxyPreview = nullptr;
    QLabel *m_proxyTestResult = nullptr;
    // playback
    QCheckBox *m_exclusiveAudio = nullptr;
    QCheckBox *m_autoReconnect = nullptr;
    QSpinBox *m_reconnectSec = nullptr;
    QCheckBox *m_autostart = nullptr;
    // twitch account
    QLineEdit *m_twitchToken = nullptr;
    QToolButton *m_twitchShow = nullptr;
    QLabel *m_twitchHint = nullptr;
    QLabel *m_twitchStatus = nullptr;
    QLabel *m_twitchResult = nullptr;
    QString m_checkedToken;   // token the last successful "Check" was done for
    QString m_checkedLogin;
    // interface
    QComboBox *m_language = nullptr;
    QSpinBox *m_followsRefresh = nullptr;
    QCheckBox *m_followsNotify = nullptr;
    QCheckBox *m_updatesOnStart = nullptr;
};
