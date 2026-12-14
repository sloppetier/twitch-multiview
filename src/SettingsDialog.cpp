#include "SettingsDialog.h"
#include "AppPaths.h"
#include "I18n.h"
#include "StreamlinkManager.h"
#include "TwitchAuth.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkRequest>
#include <QToolButton>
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
    setMinimumWidth(620);
    setMinimumHeight(500); // the Twitch account page has a lot of text
    auto *tabs = new QTabWidget(this);
    tabs->addTab(buildStreamlinkPage(), QStringLiteral("Streamlink"));
    tabs->addTab(buildProxyPage(), tr("Proxy"));
    tabs->addTab(buildTwitchPage(), tr("Twitch account"));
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

QWidget *SettingsDialog::buildTwitchPage()
{
    auto *page = new QWidget;
    auto *form = new QFormLayout(page);

    auto *intro = new QLabel(tr("Sign in with your Twitch session to watch <b>without ads</b> (Turbo / subscription) and to open <b>subscriber-only</b> streams. Streamlink uses the token as your logged-in browser would."), page);
    intro->setWordWrap(true);
    form->addRow(intro);

    m_twitchStatus = new QLabel(page);
    m_twitchStatus->setTextFormat(Qt::RichText);
    form->addRow(tr("Status:"), m_twitchStatus);

    auto *row = new QHBoxLayout;
    m_twitchToken = new QLineEdit(m_settings.twitchToken, page);
    m_twitchToken->setEchoMode(QLineEdit::Password);
    m_twitchToken->setPlaceholderText(tr("paste the auth-token value here"));
    m_twitchToken->setClearButtonEnabled(true);
    m_twitchShow = new QToolButton(page);
    m_twitchShow->setCheckable(true);
    m_twitchShow->setText(tr("Show"));
    m_twitchShow->setToolTip(tr("Show or hide the token"));
    row->addWidget(m_twitchToken, 1);
    row->addWidget(m_twitchShow);
    form->addRow(tr("auth-token:"), row);
    connect(m_twitchShow, &QToolButton::toggled, this, [this](bool on) {
        m_twitchToken->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
        m_twitchShow->setText(on ? tr("Hide") : tr("Show"));
    });

    m_twitchHint = new QLabel(page);
    m_twitchHint->setWordWrap(true);
    form->addRow(QString(), m_twitchHint);

    auto *btnRow = new QHBoxLayout;
    auto *checkBtn = new QPushButton(tr("Check"), page);
    checkBtn->setToolTip(tr("Ask Twitch (id.twitch.tv) whether the token is valid and whose it is"));
    auto *clearBtn = new QPushButton(tr("Log out / clear"), page);
    clearBtn->setToolTip(tr("Remove the token (applied when you press Save)"));
    m_twitchResult = new QLabel(page);
    m_twitchResult->setWordWrap(true);
    btnRow->addWidget(checkBtn);
    btnRow->addWidget(clearBtn);
    btnRow->addWidget(m_twitchResult, 1);
    form->addRow(QString(), btnRow);
    connect(checkBtn, &QPushButton::clicked, this, &SettingsDialog::checkTwitchToken);
    connect(clearBtn, &QPushButton::clicked, this, [this] {
        m_twitchToken->clear();
        m_checkedToken.clear();
        m_checkedLogin.clear();
        m_twitchResult->setText(tr("The token will be removed when you press Save."));
        updateTwitchUi();
    });

    auto *how = new QLabel(tr("<b>How to get the token:</b><ol style='margin-top:2px'>"
                              "<li>Log in at <b>twitch.tv</b> in your browser.</li>"
                              "<li>Press <b>F12</b> (DevTools) → <b>Application</b> (Chrome/Edge) or <b>Storage</b> (Firefox) → <b>Cookies</b> → <b>https://www.twitch.tv</b>.</li>"
                              "<li>Copy the <b>Value</b> of the cookie named <b>auth-token</b> and paste it above (a leading “OAuth ” is removed automatically).</li></ol>"),
                           page);
    how->setWordWrap(true);
    how->setTextFormat(Qt::RichText);
    form->addRow(how);

    auto *warn = new QLabel(tr("<b>Warning:</b> this token gives full access to your Twitch account. Never share it or paste it anywhere else. "
                               "If it leaks, log out of twitch.tv everywhere (Security and privacy → Log out everywhere) to invalidate it."),
                            page);
    warn->setWordWrap(true);
    warn->setTextFormat(Qt::RichText);
    warn->setStyleSheet(QStringLiteral("color: #e8a33d;"));
    form->addRow(warn);

    auto *where = new QLabel(tr("Stored %1. It is passed to Streamlink through a private temporary config file, never on the command line.")
                                 .arg(TwitchAuth::tokenStorageDescription()),
                             page);
    where->setWordWrap(true);
    where->setStyleSheet(QStringLiteral("color: gray;"));
    where->setTextInteractionFlags(Qt::TextSelectableByMouse);
    form->addRow(where);

    connect(m_twitchToken, &QLineEdit::textChanged, this, &SettingsDialog::updateTwitchUi);
    connect(m_twitchToken, &QLineEdit::editingFinished, this, [this] {
        const QString n = TwitchAuth::normalizeToken(m_twitchToken->text());
        if (n != m_twitchToken->text())
            m_twitchToken->setText(n); // "OAuth xxx", quotes, spaces -> bare token
    });
    updateTwitchUi();
    return page;
}

QString SettingsDialog::twitchTokenFromUi() const
{
    return TwitchAuth::normalizeToken(m_twitchToken->text());
}

void SettingsDialog::updateTwitchUi()
{
    const QString t = twitchTokenFromUi();
    if (t.isEmpty())
        m_twitchHint->setText(QString());
    else if (TwitchAuth::looksLikeToken(t))
        m_twitchHint->setText(tr("<span style='color:gray'>Token format looks right (%n character(s)).</span>", nullptr, t.size()));
    else
        m_twitchHint->setText(tr("<span style='color:#e44'>This does not look like an auth-token (expected about 30 letters and digits).</span>"));

    QString login;
    if (t == m_settings.twitchToken)
        login = m_settings.twitchLogin;
    else if (t == m_checkedToken)
        login = m_checkedLogin;
    if (t.isEmpty())
        m_twitchStatus->setText(tr("not logged in (anonymous playback)"));
    else if (!login.isEmpty())
        m_twitchStatus->setText(tr("<span style='color:#3c3'>logged in as <b>%1</b></span>").arg(login.toHtmlEscaped()));
    else
        m_twitchStatus->setText(tr("token set (press Check to see the account)"));
}

void SettingsDialog::checkTwitchToken()
{
    const QString t = twitchTokenFromUi();
    if (t.isEmpty() || !TwitchAuth::looksLikeToken(t)) {
        m_twitchResult->setText(tr("<span style='color:#e44'>Paste the auth-token first.</span>"));
        return;
    }
    m_nam->setProxy(proxyFromUi().toNetworkProxy());
    m_twitchResult->setText(tr("Checking…"));
    QNetworkRequest req(QUrl(QStringLiteral("https://id.twitch.tv/oauth2/validate")));
    req.setRawHeader("Authorization", "OAuth " + t.toUtf8());
    req.setTransferTimeout(15000);
    QNetworkReply *r = m_nam->get(req);
    connect(r, &QNetworkReply::finished, this, [this, r, t] {
        r->deleteLater();
        const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto res = TwitchAuth::parseValidateReply(status, r->readAll(), r->errorString());
        if (!res.ok) {
            m_twitchResult->setText(tr("<span style='color:#e44'>%1</span>").arg(res.error.toHtmlEscaped()));
            return;
        }
        m_checkedToken = t;
        m_checkedLogin = res.login;
        QString text = tr("<span style='color:#3c3'>OK: logged in as <b>%1</b></span>").arg(res.login.toHtmlEscaped());
        const QString exp = TwitchAuth::describeExpiry(res.expiresInSeconds);
        if (!exp.isEmpty())
            text += tr(" (token valid for about %1)").arg(exp.toHtmlEscaped());
        m_twitchResult->setText(text);
        updateTwitchUi();
    });
}

void SettingsDialog::accept()
{
    const QString t = twitchTokenFromUi();
    if (!t.isEmpty() && !TwitchAuth::looksLikeToken(t)) {
        QMessageBox::warning(this, tr("Twitch account"),
                             tr("The auth-token looks malformed (expected about 30 letters and digits). Fix it or clear the field."));
        return;
    }
    QDialog::accept();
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

    m_followsRefresh = new QSpinBox(page);
    m_followsRefresh->setRange(0, 60);
    m_followsRefresh->setSuffix(tr(" min"));
    m_followsRefresh->setSpecialValueText(tr("manual only"));
    m_followsRefresh->setValue(m_settings.followsRefreshMinutes);
    m_followsRefresh->setToolTip(tr("How often the \"Followed\" panel (F2) reloads while it is open"));
    form->addRow(tr("Refresh followed channels:"), m_followsRefresh);
    m_followsNotify = new QCheckBox(tr("Show a message when a followed channel goes live"), page);
    m_followsNotify->setChecked(m_settings.followsNotifyLive);
    form->addRow(m_followsNotify);
    m_updatesOnStart = new QCheckBox(tr("Check for updates at startup"), page);
    m_updatesOnStart->setChecked(m_settings.updatesCheckOnStart);
    m_updatesOnStart->setToolTip(tr("Looks for a new release on GitHub (through the proxy, if one is set) at most every 12 hours"));
    form->addRow(m_updatesOnStart);
    return page;
}

AppSettings SettingsDialog::result() const
{
    AppSettings s = m_settings;
    s.language = m_language->currentData().toString();
    s.followsRefreshMinutes = m_followsRefresh->value();
    s.followsNotifyLive = m_followsNotify->isChecked();
    s.updatesCheckOnStart = m_updatesOnStart->isChecked();
    s.twitchToken = twitchTokenFromUi();
    if (s.twitchToken.isEmpty())
        s.twitchLogin.clear();
    else if (s.twitchToken == m_checkedToken)
        s.twitchLogin = m_checkedLogin;
    else if (s.twitchToken != m_settings.twitchToken)
        s.twitchLogin.clear();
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
