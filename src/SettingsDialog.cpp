#include "SettingsDialog.h"
#include "AppPaths.h"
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
    setWindowTitle(QStringLiteral("Настройки"));
    setMinimumWidth(560);
    auto *tabs = new QTabWidget(this);
    tabs->addTab(buildStreamlinkPage(), QStringLiteral("Streamlink"));
    tabs->addTab(buildProxyPage(), QStringLiteral("Прокси"));
    tabs->addTab(buildPlaybackPage(), QStringLiteral("Воспроизведение"));

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Сохранить"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Отмена"));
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
    form->addRow(QStringLiteral("Текущий:"), m_slInfo);

    auto *btnRow = new QHBoxLayout;
    auto *installBtn = new QPushButton(QStringLiteral("Установить / обновить"), page);
    installBtn->setToolTip(QStringLiteral("Скачать последнюю портативную сборку Streamlink в папку приложения"));
    auto *openBtn = new QPushButton(QStringLiteral("Открыть папку"), page);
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
    m_customPath->setPlaceholderText(QStringLiteral("пусто — использовать встроенный (скачанный приложением)"));
    auto *browse = new QPushButton(QStringLiteral("Обзор…"), page);
    pathRow->addWidget(m_customPath, 1);
    pathRow->addWidget(browse);
    form->addRow(QStringLiteral("Свой путь:"), pathRow);
    connect(browse, &QPushButton::clicked, this, [this] {
#ifdef Q_OS_WIN
        const QString filter = QStringLiteral("streamlink (streamlink.exe);;Все файлы (*)");
#else
        const QString filter = QStringLiteral("Все файлы (*)");
#endif
        const QString f = QFileDialog::getOpenFileName(this, QStringLiteral("Исполняемый файл streamlink"),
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
    form->addRow(QStringLiteral("Качество по умолчанию:"), m_defaultQuality);

    m_lowLatency = new QCheckBox(QStringLiteral("Низкая задержка Twitch (--twitch-low-latency)"), page);
    m_lowLatency->setChecked(m_settings.twitchLowLatency);
    form->addRow(QString(), m_lowLatency);

    m_extraArgs = new QLineEdit(m_settings.extraArgs, page);
    m_extraArgs->setPlaceholderText(QStringLiteral("например: --hls-live-edge 2 --stream-segment-threads 2"));
    form->addRow(QStringLiteral("Доп. аргументы:"), m_extraArgs);

    m_remux = new QCheckBox(QStringLiteral("Ремукс через ffmpeg в MPEG-TS (нужно для потоков Twitch в fMP4)"), page);
    m_remux->setChecked(m_settings.remuxWithFfmpeg);
    form->addRow(QString(), m_remux);
    auto *ffRow = new QHBoxLayout;
    m_ffmpegPath = new QLineEdit(m_settings.customFfmpegPath, page);
    const QString found = m_manager->findFfmpeg();
    m_ffmpegPath->setPlaceholderText(found.isEmpty() ? QStringLiteral("ffmpeg не найден")
                                                     : QStringLiteral("авто: %1").arg(found));
    auto *ffBrowse = new QPushButton(QStringLiteral("Обзор…"), page);
    ffRow->addWidget(m_ffmpegPath, 1);
    ffRow->addWidget(ffBrowse);
    form->addRow(QStringLiteral("ffmpeg:"), ffRow);
    connect(ffBrowse, &QPushButton::clicked, this, [this] {
        const QString f = QFileDialog::getOpenFileName(this, QStringLiteral("Исполняемый файл ffmpeg"));
        if (!f.isEmpty())
            m_ffmpegPath->setText(f);
    });

    auto *note = new QLabel(QStringLiteral("Реклама Twitch вырезается Streamlink автоматически."), page);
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
        text = QStringLiteral("встроенный Streamlink не установлен");
    else
        text = QStringLiteral("встроенный %1\n%2").arg(m_manager->managedVersion(), managed);
    text += QStringLiteral("\nПапка данных: %1%2").arg(AppPaths::dataDir(),
                                                       AppPaths::isPortable() ? QStringLiteral(" (портативный режим)") : QString());
    m_slInfo->setText(text);
}

QWidget *SettingsDialog::buildProxyPage()
{
    auto *page = new QWidget;
    auto *form = new QFormLayout(page);
    const ProxyConfig &p = m_settings.proxy;

    m_proxyType = new QComboBox(page);
    m_proxyType->addItem(QStringLiteral("Без прокси"), int(ProxyConfig::Type::None));
    m_proxyType->addItem(QStringLiteral("HTTP"), int(ProxyConfig::Type::Http));
    m_proxyType->addItem(QStringLiteral("SOCKS5"), int(ProxyConfig::Type::Socks5));
    m_proxyType->setCurrentIndex(m_proxyType->findData(int(p.type)));
    form->addRow(QStringLiteral("Тип:"), m_proxyType);

    m_proxyHost = new QLineEdit(p.host, page);
    m_proxyHost->setPlaceholderText(QStringLiteral("127.0.0.1 или proxy.example.com"));
    form->addRow(QStringLiteral("Хост:"), m_proxyHost);

    m_proxyPort = new QSpinBox(page);
    m_proxyPort->setRange(0, 65535);
    m_proxyPort->setValue(p.port ? p.port : 1080);
    form->addRow(QStringLiteral("Порт:"), m_proxyPort);

    m_proxyUser = new QLineEdit(p.user, page);
    m_proxyUser->setPlaceholderText(QStringLiteral("необязательно"));
    form->addRow(QStringLiteral("Логин:"), m_proxyUser);

    m_proxyPass = new QLineEdit(p.password, page);
    m_proxyPass->setEchoMode(QLineEdit::Password);
    m_proxyPass->setPlaceholderText(QStringLiteral("необязательно"));
    form->addRow(QStringLiteral("Пароль:"), m_proxyPass);

    m_remoteDns = new QCheckBox(QStringLiteral("DNS через прокси (socks5h://)"), page);
    m_remoteDns->setChecked(p.remoteDns);
    form->addRow(QString(), m_remoteDns);

    m_proxyPreview = new QLabel(page);
    m_proxyPreview->setTextInteractionFlags(Qt::TextSelectableByMouse);
    form->addRow(QStringLiteral("Для streamlink:"), m_proxyPreview);

    auto *testRow = new QHBoxLayout;
    auto *testBtn = new QPushButton(QStringLiteral("Проверить"), page);
    m_proxyTestResult = new QLabel(page);
    m_proxyTestResult->setWordWrap(true);
    testRow->addWidget(testBtn);
    testRow->addWidget(m_proxyTestResult, 1);
    form->addRow(QString(), testRow);
    connect(testBtn, &QPushButton::clicked, this, &SettingsDialog::testProxy);

    auto *note = new QLabel(QStringLiteral("Прокси используется streamlink (--http-proxy) для всех запросов к Twitch, "
                                           "а также приложением для скачивания Streamlink. "
                                           "Видео от streamlink к плееру идёт внутри приложения (pipe), без сети."),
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
                                          : (on ? QStringLiteral("укажите хост и порт") : QStringLiteral("—")));
}

void SettingsDialog::testProxy()
{
    const ProxyConfig p = proxyFromUi();
    m_nam->setProxy(p.toNetworkProxy());
    m_proxyTestResult->setText(QStringLiteral("Проверка…"));
    QNetworkRequest req(QUrl(QStringLiteral("https://www.twitch.tv/robots.txt")));
    req.setTransferTimeout(15000);
    QNetworkReply *r = m_nam->get(req);
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        if (r->error() == QNetworkReply::NoError)
            m_proxyTestResult->setText(QStringLiteral("<span style='color:#3c3'>OK: twitch.tv доступен</span>"));
        else
            m_proxyTestResult->setText(QStringLiteral("<span style='color:#e44'>Ошибка: %1</span>")
                                           .arg(r->errorString().toHtmlEscaped()));
    });
}

QWidget *SettingsDialog::buildPlaybackPage()
{
    auto *page = new QWidget;
    auto *form = new QFormLayout(page);
    m_exclusiveAudio = new QCheckBox(QStringLiteral("Звук только у одной плитки (клик по видео переключает звук)"), page);
    m_exclusiveAudio->setChecked(m_settings.exclusiveAudio);
    form->addRow(m_exclusiveAudio);

    m_autoReconnect = new QCheckBox(QStringLiteral("Автоматически переподключаться (оффлайн / ошибки)"), page);
    m_autoReconnect->setChecked(m_settings.autoReconnect);
    form->addRow(m_autoReconnect);

    m_reconnectSec = new QSpinBox(page);
    m_reconnectSec->setRange(5, 600);
    m_reconnectSec->setSuffix(QStringLiteral(" с"));
    m_reconnectSec->setValue(m_settings.reconnectSeconds);
    form->addRow(QStringLiteral("Проверять оффлайн-каналы каждые:"), m_reconnectSec);

    m_autostart = new QCheckBox(QStringLiteral("Запускать сохранённые каналы при старте"), page);
    m_autostart->setChecked(m_settings.autostartStreams);
    form->addRow(m_autostart);
    return page;
}

AppSettings SettingsDialog::result() const
{
    AppSettings s = m_settings;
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
