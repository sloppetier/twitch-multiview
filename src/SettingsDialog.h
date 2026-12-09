#pragma once
#include "AppSettings.h"
#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QNetworkAccessManager;
class StreamlinkManager;

class SettingsDialog : public QDialog
{
    Q_OBJECT
public:
    SettingsDialog(const AppSettings &current, StreamlinkManager *manager, QWidget *parent = nullptr);
    AppSettings result() const;

signals:
    void installRequested(const ProxyConfig &proxy);

private:
    QWidget *buildStreamlinkPage();
    QWidget *buildProxyPage();
    QWidget *buildPlaybackPage();
    QWidget *buildInterfacePage();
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
    // interface
    QComboBox *m_language = nullptr;
};
