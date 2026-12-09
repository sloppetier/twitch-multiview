#include "SettingsDialog.h"
#include "AppPaths.h"
#include "I18n.h"
#include "StreamlinkManager.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QUrl>
#include <QVBoxLayout>

SettingsDialog::SettingsDialog(const AppSettings &current, StreamlinkManager *manager, QWidget *parent)
    : QDialog(parent), m_settings(current), m_manager(manager), m_nam(new QNetworkAccessManager(this))
{
    setWindowTitle(tr("Settings"));
    setMinimumWidth(560);
    auto *tabs = new QTabWidget(this);
    tabs->addTab(buildStreamlinkPage(), QStringLiteral("Streamlink"));
    tabs->addTab(buildProxyPage(), tr("Proxy"));
    tabs->addTab(buildPlaybackPage(), tr("Playback"));
    tabs->addTab(buildInterfacePage(), tr("Interface"));

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Save"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *lay = new QVBoxLayout(this);
    lay->addWidget(tabs);
    lay->addWidget(buttons);

    connect(m_manager, &StreamlinkManager::installationChanged, this, &SettingsDialog::refreshStreamlinkInfo);
}

QWidget *SettingsDialog::buildStreamlinkPage()
{
    auto *page = new QWidget;
    auto *form = new QFormLayout(page);

    m_slInfo = new QLabel(page);
    m_slInfo->setWordWrap(true);
    m_slInfo->setTextInteractionFlags(Qt::TextSelectableByMouse);
    form->addRow(tr("Current:"), m_slInfo);

    auto *btnRow = new QHBoxLayout;
    auto *installBtn = new QPushButton(tr("Install / update"), page);
    installBtn->setToolTip(tr("Download the latest portable Streamlink build into the application folder"));
    auto *openBtn = new QPushButton(tr("Open folder"), page);
    btnRow->addWidget(installBtn);
    btnRow->addWidget(openBtn);
    btnRow->addStretch();
    form->addRow(QString(), btnRow);
    connect(installBtn, &QPushButton::clicked, this, [this] { emit installRequested(proxyFromUi()); });
    connect(openBtn, &QPushButton::clicked, this, [] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(AppPaths::dataDir()));
    });

    auto *pathRow = new QHBoxLayout;
    m_customPath = new QLineEdit(m_settings.customStreamlinkPath, page);
    m_customPath->setPlaceholderText(tr("empty — use the bundled one (downloaded by the application)"));
    auto *browse = new QPushButton(tr("Browse…"), page);
    pathRow->addWidget(m_customPath, 1);
    pathRow->addWidget(browse);
    form->addRow(tr("Custom path:"), pathRow);
    connect(browse, &QPushButton::clicked, this, [this] {
#ifdef Q_OS_WIN
        const QString filter = tr("streamlink (streamlink.exe);;All files (*)");
#else
        const QString filter = tr("All files (*)");
#endif
        const QString f = QFileDialog::getOpenFileName(this, tr("streamlink executable"),
                                                       QString(), filter);
        if (!f.isEmpty())
            m_customPath->setText(f);
    });

    m_defaultQuality = new QComboBox(page);
    m_defaultQuality->setEditable(true);
    m_defaultQuality->addItems({QStringLiteral("best"), QStringLiteral("1080p60"), QStringLiteral("720p60"),
                                QStringLiteral("720p"), QStringLiteral("480p"), QStringLiteral("360p"),
                                QStringLiteral("worst"), QStringLiteral("audio_only")});
    m_defaultQuality->setCurrentText(m_settings.defaultQuality);
    form->addRow(tr("Default quality:"), m_defaultQuality);

    m_lowLatency = new QCheckBox(tr("Twitch low latency (--twitch-low-latency)"), page);
    m_lowLatency->setChecked(m_settings.twitchLowLatency);
    form->addRow(QString(), m_lowLatency);

    m_extraArgs = new QLineEdit(m_settings.extraArgs, page);
    m_extraArgs->setPlaceholderText(tr("e.g.: --hls-live-edge 2 --stream-segment-threads 2"));
    form->addRow(tr("Extra arguments:"), m_extraArgs);

    m_remux = new QCheckBox(tr("Remux through ffmpeg to MPEG-TS (required for Twitch fMP4 streams)"), page);
    m_remux->setChecked(m_settings.remuxWithFfmpeg);
    form->addRow(QString(), m_remux);
    auto *ffRow = new QHBoxLayout;
    m_ffmpegPath = new QLineEdit(m_settings.customFfmpegPath, page);
    const QString found = m_manager->findFfmpeg();
    m_ffmpegPath->setPlaceholderText(found.isEmpty() ? tr("ffmpeg not found")
                                                     : tr("auto: %1").arg(found));
    auto *ffBrowse = new QPushButton(tr("Browse…"), page);
    ffRow->addWidget(m_ffmpegPath, 1);
    ffRow->addWidget(ffBrowse);
    form->addRow(QStringLiteral("ffmpeg:"), ffRow);
    connect(ffBrowse, &QPushButton::clicked, this, [this] {
        const QString f = QFileDialog::getOpenFileName(this, tr("ffmpeg executable"));
        if (!f.isEmpty())
            m_ffmpegPath->setText(f);
    });

    auto *note = new QLabel(tr("Twitch ads are removed by Streamlink automatically."), page);
    note->setStyleSheet(QStringLiteral("color: gray;"));
    form->addRow(QString(), note);

    refreshStreamlinkInfo();
    return page;
}

void SettingsDialog::refreshStreamlinkInfo()
{
    const QString managed = m_manager->managedExecutable();
    QString text;
    if (managed.isEmpty())
        text = tr("bundled Streamlink is not installed");
    else
        text = tr("bundled %1\n%2").arg(m_manager->managedVersion(), managed);
    text += tr("\nData folder: %1%2").arg(AppPaths::dataDir(),
                                                       AppPaths::isPortable() ? tr(" (portable mode)") : QString());
    m_slInfo->setText(text);
}

QWidget *SettingsDialog::buildProxyPage()
{
    auto *page = new QWidget;
    auto *form = new QFormLayout(page);
    const ProxyConfig &p = m_settings.proxy;

    m_proxyType = new QComboBox(page);
    m_proxyType->addItem(tr("No proxy"), int(ProxyConfig::Type::None));
    m_proxyType->addItem(QStringLiteral("HTTP"), int(ProxyConfig::Type::Http));
    m_proxyType->addItem(QStringLiteral("SOCKS5"), int(ProxyConfig::Type::Socks5));
    m_proxyType->setCurrentIndex(m_proxyType->findData(int(p.type)));
    form->addRow(tr("Type:"), m_proxyType);

    m_proxyHost = new QLineEdit(p.host, page);
    m_proxyHost->setPlaceholderText(tr("127.0.0.1 or proxy.example.com"));
    form->addRow(tr("Host:"), m_proxyHost);

    m_proxyPort = new QSpinBox(page);
    m_proxyPort->setRange(0, 65535);
    m_proxyPort->setValue(p.port ? p.port : 1080);
    form->addRow(tr("Port:"), m_proxyPort);

    m_proxyUser = new QLineEdit(p.user, page);
    m_proxyUser->setPlaceholderText(tr("optional"));
    form->addRow(tr("Login:"), m_proxyUser);

    m_proxyPass = new QLineEdit(p.password, page);
    m_proxyPass->setEchoMode(QLineEdit::Password);
    m_proxyPass->setPlaceholderText(tr("optional"));
    form->addRow(tr("Password:"), m_proxyPass);

    m_remoteDns = new QCheckBox(tr("DNS through the proxy (socks5h://)"), page);
    m_remoteDns->setChecked(p.remoteDns);
    form->addRow(QString(), m_remoteDns);

    m_proxyPreview = new QLabel(page);
    m_proxyPreview->setTextInteractionFlags(Qt::TextSelectableByMouse);
    form->addRow(tr("For streamlink:"), m_proxyPreview);

    auto *testRow = new QHBoxLayout;
    auto *testBtn = new QPushButton(tr("Test"), page);
    m_proxyTestResult = new QLabel(page);
    m_proxyTestResult->setWordWrap(true);
    testRow->addWidget(testBtn);
    testRow->addWidget(m_proxyTestResult, 1);
    form->addRow(QString(), testRow);
    connect(testBtn, &QPushButton::clicked, this, &SettingsDialog::testProxy);

    auto *note = new QLabel(tr("The proxy is used by streamlink (--http-proxy) for all requests to Twitch, and by the application when downloading Streamlink. Video from streamlink to the player stays inside the application (pipe), without the network."),
                            page);
    note->setWordWrap(true);
    note->setStyleSheet(QStringLiteral("color: gray;"));
    form->addRow(note);

    for (QLineEdit *e : {m_proxyHost, m_proxyUser, m_proxyPass})
        connect(e, &QLineEdit::textChanged, this, &SettingsDialog::updateProxyUi);
    connect(m_proxyPort, &QSpinBox::valueChanged, this, &SettingsDialog::updateProxyUi);
    connect(m_proxyType, &QComboBox::currentIndexChanged, this, &SettingsDialog::updateProxyUi);
    connect(m_remoteDns, &QCheckBox::toggled, this, &SettingsDialog::updateProxyUi);
    updateProxyUi();
    return page;
}

ProxyConfig SettingsDialog::proxyFromUi() const
{
    ProxyConfig p;
    p.type = static_cast<ProxyConfig::Type>(m_proxyType->currentData().toInt());
    p.host = m_proxyHost->text().trimmed();
    p.port = static_cast<quint16>(m_proxyPort->value());
    p.user = m_proxyUser->text();
    p.password = m_proxyPass->text();
    p.remoteDns = m_remoteDns->isChecked();
    return p;
}

void SettingsDialog::updateProxyUi()
{
    const ProxyConfig p = proxyFromUi();
    const bool on = p.type != ProxyConfig::Type::None;
    for (QWidget *w : std::initializer_list<QWidget *>{m_proxyHost, m_proxyPort, m_proxyUser, m_proxyPass})
        w->setEnabled(on);
    m_remoteDns->setEnabled(p.type == ProxyConfig::Type::Socks5);
    m_proxyPreview->setText(p.isEnabled() ? QStringLiteral("--http-proxy %1").arg(p.toUrl(true))
                                          : (on ? tr("enter host and port") : QStringLiteral("—")));
}

void SettingsDialog::testProxy()
{
    const ProxyConfig p = proxyFromUi();
    m_nam->setProxy(p.toNetworkProxy());
    m_proxyTestResult->setText(tr("Testing…"));
    QNetworkRequest req(QUrl(QStringLiteral("https://www.twitch.tv/robots.txt")));
    req.setTransferTimeout(15000);
    QNetworkReply *r = m_nam->get(req);
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        if (r->error() == QNetworkReply::NoError)
            m_proxyTestResult->setText(tr("<span style='color:#3c3'>OK: twitch.tv is reachable</span>"));
        else
            m_proxyTestResult->setText(tr("<span style='color:#e44'>Error: %1</span>")
                                           .arg(r->errorString().toHtmlEscaped()));
    });
}

QWidget *SettingsDialog::buildPlaybackPage()
{
    auto *page = new QWidget;
    auto *form = new QFormLayout(page);
    m_exclusiveAudio = new QCheckBox(tr("Sound from one tile only (clicking a video switches the sound)"), page);
    m_exclusiveAudio->setChecked(m_settings.exclusiveAudio);
    form->addRow(m_exclusiveAudio);

    m_autoReconnect = new QCheckBox(tr("Reconnect automatically (offline / errors)"), page);
    m_autoReconnect->setChecked(m_settings.autoReconnect);
    form->addRow(m_autoReconnect);

    m_reconnectSec = new QSpinBox(page);
    m_reconnectSec->setRange(5, 600);
    m_reconnectSec->setSuffix(tr(" s"));
    m_reconnectSec->setValue(m_settings.reconnectSeconds);
    form->addRow(tr("Check offline channels every:"), m_reconnectSec);

    m_autostart = new QCheckBox(tr("Start saved channels on launch"), page);
    m_autostart->setChecked(m_settings.autostartStreams);
    form->addRow(m_autostart);
    return page;
}

QWidget *SettingsDialog::buildInterfacePage()
{
    auto *page = new QWidget;
    auto *form = new QFormLayout(page);
    m_language = new QComboBox(page);
    m_language->addItem(tr("System (auto)"), QString::fromLatin1(I18n::kSystem));
    for (const QString &code : I18n::availableLanguages())
        m_language->addItem(I18n::displayName(code), code);
    const int idx = m_language->findData(m_settings.language);
    m_language->setCurrentIndex(idx >= 0 ? idx : 0);
    form->addRow(tr("Language:"), m_language);
    auto *note = new QLabel(tr("The language change takes effect after restarting the application."), page);
    note->setWordWrap(true);
    note->setStyleSheet(QStringLiteral("color: gray;"));
    form->addRow(note);
    return page;
}

AppSettings SettingsDialog::result() const
{
    AppSettings s = m_settings;
    s.language = m_language->currentData().toString();
    s.customStreamlinkPath = m_customPath->text().trimmed();
    s.defaultQuality = m_defaultQuality->currentText().trimmed();
    s.twitchLowLatency = m_lowLatency->isChecked();
    s.extraArgs = m_extraArgs->text().trimmed();
    s.remuxWithFfmpeg = m_remux->isChecked();
    s.customFfmpegPath = m_ffmpegPath->text().trimmed();
    s.proxy = proxyFromUi();
    s.exclusiveAudio = m_exclusiveAudio->isChecked();
    s.autoReconnect = m_autoReconnect->isChecked();
    s.reconnectSeconds = m_reconnectSec->value();
    s.autostartStreams = m_autostart->isChecked();
    return s;
}
