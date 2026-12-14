#include "MainWindow.h"
#include "AppPaths.h"
#include "FollowedPanel.h"
#include "InstallDialog.h"
#include "SettingsDialog.h"
#include "StreamTile.h"
#include "StreamlinkManager.h"
#include "TwitchAuth.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDockWidget>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QDir>
#include <QProcess>
#include <QToolButton>
#include "UpdateDialog.h"
#include "Updater.h"
#include "I18n.h"
#include <QStatusBar>
#include <QStyle>
#include <QTimer>
#include <QToolBar>

MainWindow::MainWindow(const StartupOptions &opts, QWidget *parent) : QMainWindow(parent)
{
    m_settings.load();
    m_manager = new StreamlinkManager(&m_settings, this);
    setWindowTitle(tr("Twitch Multiview — multi-stream viewer"));
    setWindowIcon(QIcon(QStringLiteral(":/icons/app.png")));
    buildUi();
    buildActions();
    applyStyle();
    restoreState(opts);
    updateStatus();
    connect(m_manager, &StreamlinkManager::installationChanged, this, &MainWindow::updateStatus);
    QTimer::singleShot(800, this, &MainWindow::offerInstallIfMissing);
    QTimer::singleShot(1500, this, &MainWindow::afterUpdateStart);
    QTimer::singleShot(4000, this, &MainWindow::startupUpdateCheck);
}

MainWindow::~MainWindow() = default;

void MainWindow::buildUi()
{
    m_area = new LayoutManager(this);
    setCentralWidget(m_area);
    connect(m_area, &LayoutManager::emptySlotActivated, this, [this] {
        StreamTile *t = addTile(QString(), QString(), false);
        t->focusChannelEdit();
    });
    connect(m_area, &LayoutManager::layoutChanged, this, &MainWindow::updateStatus);

    m_log = new QPlainTextEdit(this);
    m_log->setReadOnly(true);
    m_log->setMaximumBlockCount(5000);
    m_log->setFont(QFont(QStringLiteral("monospace"), 9));
    m_logDock = new QDockWidget(tr("Log"), this);
    m_logDock->setObjectName(QStringLiteral("LogDock"));
    m_logDock->setWidget(m_log);
    addDockWidget(Qt::BottomDockWidgetArea, m_logDock);
    m_logDock->hide();

    m_followed = new FollowedPanel(&m_settings, this);
    m_followedDock = new QDockWidget(tr("Followed"), this);
    m_followedDock->setObjectName(QStringLiteral("FollowedDock"));
    m_followedDock->setWidget(m_followed);
    m_followedDock->setMinimumWidth(240);
    addDockWidget(Qt::RightDockWidgetArea, m_followedDock);
    m_followedDock->hide();
    resizeDocks({m_followedDock}, {300}, Qt::Horizontal);
    connect(m_followed, &FollowedPanel::addChannelRequested, this, &MainWindow::addFromFollowed);
    connect(m_followed, &FollowedPanel::openSettingsRequested, this, &MainWindow::openSettings);
    connect(m_followed, &FollowedPanel::logMessage, this, &MainWindow::appendLog);
    connect(m_followed, &FollowedPanel::liveCountChanged, this, [this](int live) {
        m_followedDock->setWindowTitle(live > 0 ? tr("Followed — %1 live").arg(live) : tr("Followed"));
    });
    connect(m_followed, &FollowedPanel::channelsWentLive, this, [this](const QStringList &names) {
        appendLog(tr("went live: %1").arg(names.join(QStringLiteral(", "))));
        if (m_settings.followsNotifyLive)
            statusBar()->showMessage(tr("● went live: %1").arg(names.join(QStringLiteral(", "))), 20000);
    });

    m_statusInfo = new QLabel(this);
    statusBar()->addPermanentWidget(m_statusInfo);
    m_updateButton = new QToolButton(this);
    m_updateButton->setObjectName(QStringLiteral("UpdateButton"));
    m_updateButton->setAutoRaise(true);
    m_updateButton->setCursor(Qt::PointingHandCursor);
    m_updateButton->hide();
    statusBar()->addPermanentWidget(m_updateButton);
}

void MainWindow::buildActions()
{
    QStyle *st = style();

    // ---- toolbar ----
    auto *tb = addToolBar(tr("Toolbar"));
    tb->setObjectName(QStringLiteral("MainToolbar"));
    tb->setMovable(false);
    tb->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    m_addEdit = new QLineEdit(tb);
    m_addEdit->setPlaceholderText(tr("channel(s): name1, name2 …"));
    m_addEdit->setClearButtonEnabled(true);
    m_addEdit->setMaximumWidth(320);
    tb->addWidget(m_addEdit);
    auto *addAct = tb->addAction(st->standardIcon(QStyle::SP_FileDialogNewFolder), tr("Add"));
    addAct->setShortcut(QKeySequence::New);
    addAct->setToolTip(tr("Add a tile (Ctrl+N). You can enter several channels separated by commas"));
    auto addFromEdit = [this] {
        const QStringList parts = m_addEdit->text().split(QRegularExpression(QStringLiteral("[,;\\s]+")),
                                                          Qt::SkipEmptyParts);
        if (parts.isEmpty()) {
            addTile(QString(), QString(), false)->focusChannelEdit();
        } else {
            for (const QString &c : parts)
                addTile(c);
        }
        m_addEdit->clear();
    };
    connect(addAct, &QAction::triggered, this, addFromEdit);
    connect(m_addEdit, &QLineEdit::returnPressed, this, addFromEdit);
    tb->addSeparator();

    tb->addWidget(new QLabel(tr(" Layout: "), tb));
    m_layoutBox = new QComboBox(tb);
    for (const auto &mi : LayoutManager::modes())
        m_layoutBox->addItem(mi.title, int(mi.mode));
    tb->addWidget(m_layoutBox);
    connect(m_layoutBox, &QComboBox::activated, this, [this](int idx) {
        setLayoutMode(static_cast<LayoutManager::Mode>(m_layoutBox->itemData(idx).toInt()));
    });
    tb->addSeparator();

    auto *reloadAll = tb->addAction(st->standardIcon(QStyle::SP_BrowserReload), tr("Restart all"));
    reloadAll->setShortcut(QKeySequence(Qt::Key_F5));
    connect(reloadAll, &QAction::triggered, this, [this] {
        for (StreamTile *t : m_area->tiles())
            if (!t->channel().isEmpty() && !t->isSuspended())
                t->start();
    });
    auto *stopAll = tb->addAction(st->standardIcon(QStyle::SP_MediaStop), tr("Stop"));
    stopAll->setToolTip(tr("Stop all streams"));
    connect(stopAll, &QAction::triggered, this, [this] {
        for (StreamTile *t : m_area->tiles())
            t->stop();
    });
    m_fullscreenAction = tb->addAction(st->standardIcon(QStyle::SP_TitleBarMaxButton), tr("Full screen"));
    m_fullscreenAction->setShortcut(QKeySequence(Qt::Key_F11));
    connect(m_fullscreenAction, &QAction::triggered, this, &MainWindow::toggleFullscreen);
    auto *settingsAct = tb->addAction(st->standardIcon(QStyle::SP_FileDialogDetailedView), tr("Settings"));
    settingsAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Comma));
    connect(settingsAct, &QAction::triggered, this, &MainWindow::openSettings);

    // ---- menus ----
    auto *fileMenu = menuBar()->addMenu(tr("&File"));
    fileMenu->addAction(addAct);
    fileMenu->addAction(settingsAct);
    fileMenu->addSeparator();
    auto *quit = fileMenu->addAction(tr("Quit"));
    quit->setShortcut(QKeySequence::Quit);
    connect(quit, &QAction::triggered, this, &QWidget::close);

    auto *viewMenu = menuBar()->addMenu(tr("&View"));
    m_layoutGroup = new QActionGroup(this);
    int n = 1;
    for (const auto &mi : LayoutManager::modes()) {
        QAction *a = viewMenu->addAction(mi.title);
        a->setCheckable(true);
        a->setData(int(mi.mode));
        a->setShortcut(QKeySequence(QStringLiteral("Ctrl+%1").arg(n++)));
        m_layoutGroup->addAction(a);
        connect(a, &QAction::triggered, this, [this, mi] { setLayoutMode(mi.mode); });
    }
    viewMenu->addSeparator();
    viewMenu->addAction(m_fullscreenAction);
    m_tileControlsAction = viewMenu->addAction(tr("Tile control bars"));
    m_tileControlsAction->setCheckable(true);
    m_tileControlsAction->setChecked(m_settings.showTileControls);
    m_tileControlsAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_H));
    connect(m_tileControlsAction, &QAction::toggled, this, &MainWindow::setTileControlsVisible);
    QAction *logAct = m_logDock->toggleViewAction();
    logAct->setText(tr("Streamlink log"));
    logAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_L));
    viewMenu->addAction(logAct);
    QAction *followedAct = m_followedDock->toggleViewAction();
    followedAct->setText(tr("Followed channels"));
    followedAct->setShortcut(QKeySequence(Qt::Key_F2));
    viewMenu->addAction(followedAct);
    viewMenu->addAction(reloadAll);
    viewMenu->addAction(stopAll);

    auto *slMenu = menuBar()->addMenu(QStringLiteral("&Streamlink"));
    auto *installAct = slMenu->addAction(tr("Install / update Streamlink"));
    connect(installAct, &QAction::triggered, this, [this] { runInstaller(m_settings.proxy); });
    auto *slSettings = slMenu->addAction(tr("Path and options…"));
    connect(slSettings, &QAction::triggered, this, &MainWindow::openSettings);

    // Window-level copies so keyboard shortcuts keep working in fullscreen,
    // when the menu bar and toolbar are hidden.
    addActions({addAct, reloadAll, stopAll, m_fullscreenAction, settingsAct, m_tileControlsAction, logAct, followedAct, quit});
    addActions(m_layoutGroup->actions());

    auto *helpMenu = menuBar()->addMenu(tr("&Help"));
    auto *checkUpd = helpMenu->addAction(tr("Check for updates…"));
    connect(checkUpd, &QAction::triggered, this, [this] { openUpdateDialog(nullptr); });
    auto *about = helpMenu->addAction(tr("About"));
    connect(about, &QAction::triggered, this, [this] {
        QMessageBox::about(this, tr("About"),
            tr("<b>Twitch Multiview %1</b><br>Multi-stream Twitch viewer built with Qt %2 + Streamlink.<br><br><b>Controls:</b><br>click on a video — sound only from that tile; in the “Main + …” layouts a small tile swaps places with the main one (the sound follows the main stream)<br>double-click — expand the tile to full screen<br>middle button — make the tile the main one<br>Ctrl+1…9 — layouts, F11 — full screen, Esc — leave full screen<br>Ctrl+H — hide tile control bars, Ctrl+L — log, F5 — restart all<br><br>Data: %3")
                .arg(QStringLiteral(TMV_VERSION), QString::fromLatin1(qVersion()), AppPaths::dataDir()));
    });
}

void MainWindow::applyStyle()
{
    setStyleSheet(QStringLiteral(
        "#LayoutArea { background: #0e0e10; }"
        "#StreamTile { background: #18181b; border: 1px solid #2f2f35; border-radius: 4px; }"
        "#StreamTile[audioFocus=\"true\"] { border: 2px solid #9146ff; }"
        "#StreamTile[flash=\"true\"] { border: 3px solid #3cd06a; }"
        "#UpdateButton { color: #bf94ff; font-weight: bold; }"
        "#TileMessage { color: #adadb8; background: #0e0e10; font-size: 11pt; }"
        "#TileStatus { color: #8c8c96; font-size: 8pt; }"
        "#TileHeader QLineEdit { background: #0e0e10; border: 1px solid #3a3a40; border-radius: 3px; padding: 1px 4px; }"));
}

StreamTile *MainWindow::addTile(const QString &channel, const QString &quality, bool startNow)
{
    auto *t = new StreamTile(m_manager, &m_settings, m_area);
    if (!channel.isEmpty())
        t->setChannel(channel);
    t->setQuality(quality.isEmpty() ? m_settings.defaultQuality : quality);
    // New tiles are silent if another tile already has the sound.
    if (m_settings.exclusiveAudio && m_audioTile)
        t->setMuted(true);
    connect(t, &StreamTile::closeRequested, this, &MainWindow::removeTile);
    connect(t, &StreamTile::makeMainRequested, this, &MainWindow::makeMain);
    connect(t, &StreamTile::activated, this, &MainWindow::onTileActivated);
    connect(t, &StreamTile::fullscreenRequested, this, &MainWindow::toggleTileFullscreen);
    connect(t, &StreamTile::audioFocusRequested, this, &MainWindow::giveAudioFocus);
    connect(t, &StreamTile::logMessage, this, &MainWindow::appendLog);
    connect(t, &StreamTile::channelChanged, this, [this] { saveState(); });
    connect(t, &StreamTile::streamlinkMissing, this, &MainWindow::offerInstallIfMissing);
    m_area->addTile(t);
    if (!m_audioTile && !t->isMuted())
        giveAudioFocus(t);
    if (startNow && !t->channel().isEmpty())
        t->start();
    return t;
}

void MainWindow::removeTile(StreamTile *tile)
{
    if (m_area->focusedTile() == tile)
        toggleTileFullscreen(tile);
    m_area->removeTile(tile);
    tile->stop();
    tile->deleteLater();
    if (m_audioTile == tile) {
        m_audioTile = nullptr;
        for (StreamTile *t : m_area->tiles())
            if (t != tile && !t->isSuspended()) {
                giveAudioFocus(t);
                break;
            }
    }
    saveState();
}

void MainWindow::makeMain(StreamTile *tile)
{
    if (m_area->isMainLayout()) {
        m_area->swapWithMain(tile);
        giveAudioFocus(tile); // the sound follows the main stream
    } else {
        m_area->moveToFront(tile);
    }
    saveState();
}

// Left click on a tile: in "main + small" layouts a small tile becomes the main one
// (swap, both keep playing) and takes the sound; otherwise the click moves the sound.
void MainWindow::onTileActivated(StreamTile *tile)
{
    if (m_area->isMainLayout() && !m_area->focusedTile() && m_area->mainTile() != tile)
        makeMain(tile);
    else
        giveAudioFocus(tile);
}

void MainWindow::giveAudioFocus(StreamTile *tile)
{
    m_audioTile = tile;
    for (StreamTile *t : m_area->tiles()) {
        const bool me = (t == tile);
        if (me)
            t->setMuted(false);
        else if (m_settings.exclusiveAudio)
            t->setMuted(true);
        t->setAudioFocus(me);
    }
}

void MainWindow::toggleTileFullscreen(StreamTile *tile)
{
    if (m_area->focusedTile() == tile) {
        m_area->setFocusedTile(nullptr);
        if (m_tileFullscreen) {
            m_tileFullscreen = false;
            setChromeVisible(true);
            if (m_wasMaximized) showMaximized(); else showNormal();
        }
        return;
    }
    m_area->setFocusedTile(tile);
    giveAudioFocus(tile);
    if (!isFullScreen()) {
        m_tileFullscreen = true;
        m_wasMaximized = isMaximized();
        setChromeVisible(false);
        showFullScreen();
    }
}

void MainWindow::setChromeVisible(bool visible)
{
    if (!visible) {
        m_followedWasVisible = m_followedDock->isVisible();
        m_followedDock->hide();
    } else if (m_followedWasVisible) {
        m_followedDock->show();
        m_followedWasVisible = false;
    }
    menuBar()->setVisible(visible);
    statusBar()->setVisible(visible);
    for (QToolBar *tb : findChildren<QToolBar *>())
        tb->setVisible(visible);
}

void MainWindow::toggleFullscreen()
{
    if (isFullScreen()) {
        if (m_area->focusedTile())
            m_area->setFocusedTile(nullptr);
        m_tileFullscreen = false;
        setChromeVisible(true);
        if (m_wasMaximized) showMaximized(); else showNormal();
    } else {
        m_wasMaximized = isMaximized();
        setChromeVisible(false);
        showFullScreen();
    }
}

void MainWindow::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape) {
        if (StreamTile *t = m_area->focusedTile()) {
            toggleTileFullscreen(t);
            if (isFullScreen())
                toggleFullscreen();
            return;
        }
        if (isFullScreen()) {
            toggleFullscreen();
            return;
        }
    }
    QMainWindow::keyPressEvent(e);
}

void MainWindow::setLayoutMode(LayoutManager::Mode mode)
{
    m_area->setMode(mode);
    const int idx = m_layoutBox->findData(int(mode));
    if (idx >= 0)
        m_layoutBox->setCurrentIndex(idx);
    for (QAction *a : m_layoutGroup->actions())
        a->setChecked(a->data().toInt() == int(mode));
    // Keep sound on a visible tile.
    if (m_audioTile && m_audioTile->isSuspended()) {
        for (StreamTile *t : m_area->tiles())
            if (!t->isSuspended()) {
                giveAudioFocus(t);
                break;
            }
    }
    updateStatus();
}

void MainWindow::setTileControlsVisible(bool visible)
{
    m_settings.showTileControls = visible;
    for (StreamTile *t : m_area->tiles())
        t->setControlsVisible(visible);
}

void MainWindow::openSettings()
{
    SettingsDialog dlg(m_settings, m_manager, this);
    connect(&dlg, &SettingsDialog::installRequested, this, &MainWindow::runInstaller);
    if (dlg.exec() != QDialog::Accepted)
        return;
    const AppSettings old = m_settings;
    m_settings = dlg.result();
    m_settings.showTileControls = old.showTileControls;
    const bool tokenChanged = old.twitchToken != m_settings.twitchToken;
    if (tokenChanged && !TwitchAuth::saveToken(m_settings.twitchToken)) {
        QMessageBox::warning(this, tr("Twitch account"),
                             tr("Could not store the Twitch token securely; it will be used until you close the application."));
        appendLog(tr("cannot store the Twitch token"));
    }
    m_settings.save();
    updateStatus();
    m_followed->settingsChanged();
    if (tokenChanged) {
        appendLog(m_settings.twitchToken.isEmpty() ? tr("Twitch account: token removed")
                                                   : tr("Twitch account: token changed"));
        bool anyActive = false;
        for (StreamTile *t : m_area->tiles())
            anyActive = anyActive || t->isActive();
        if (anyActive
            && QMessageBox::question(this, tr("Twitch account"),
                   tr("Restart the running streams now to apply the new account?\n(Streams started later use it automatically.)"))
                == QMessageBox::Yes) {
            for (StreamTile *t : m_area->tiles())
                if (!t->channel().isEmpty() && !t->isSuspended())
                    t->start();
        }
    }
    const bool restartNeeded = old.proxy != m_settings.proxy
        || old.customStreamlinkPath != m_settings.customStreamlinkPath
        || old.twitchLowLatency != m_settings.twitchLowLatency || old.extraArgs != m_settings.extraArgs
        || old.remuxWithFfmpeg != m_settings.remuxWithFfmpeg || old.customFfmpegPath != m_settings.customFfmpegPath;
    if (restartNeeded) {
        appendLog(tr("streamlink settings changed, restarting active tiles"));
        for (StreamTile *t : m_area->tiles())
            if (t->isActive())
                t->start();
    }
    if (m_settings.exclusiveAudio && m_audioTile)
        giveAudioFocus(m_audioTile);
    if (old.language != m_settings.language)
        QMessageBox::information(this, tr("Language"),
                                 tr("The language will change after you restart the application."));
}

// Followed panel: open the channel in a new tile, or point at the tile that already shows it.
void MainWindow::addFromFollowed(const QString &login)
{
    for (StreamTile *t : m_area->tiles()) {
        if (t->channel().compare(login, Qt::CaseInsensitive) == 0) {
            makeMain(t);
            t->flashHighlight();
            statusBar()->showMessage(tr("%1 is already open").arg(login), 4000);
            return;
        }
    }
    addTile(login);
}

void MainWindow::runInstaller(const ProxyConfig &proxy)
{
    // Running streamlink processes would lock files on Windows: stop them first.
    QList<StreamTile *> wereActive;
    if (!m_manager->usesCustomPath()) {
        for (StreamTile *t : m_area->tiles())
            if (t->isActive()) {
                wereActive << t;
                t->stop();
            }
    }
    InstallDialog dlg(proxy, QApplication::activeModalWidget() ? QApplication::activeModalWidget() : this);
    dlg.exec();
    appendLog(tr("streamlink installation: %1").arg(dlg.resultMessage()));
    if (dlg.succeeded())
        m_manager->notifyInstalled();
    for (StreamTile *t : std::as_const(wereActive))
        t->start();
    if (dlg.succeeded() && wereActive.isEmpty())
        for (StreamTile *t : m_area->tiles())
            if (!t->channel().isEmpty() && !t->isSuspended() && !t->isActive())
                t->start();
}

void MainWindow::offerInstallIfMissing()
{
    if (m_manager->isAvailable() || m_installPromptShown)
        return;
    m_installPromptShown = true;
    QString text;
    if (m_manager->usesCustomPath())
        text = tr("The specified streamlink path was not found:\n%1\n\n").arg(m_settings.customStreamlinkPath);
    text += tr("Streamlink is required for playback. Download the portable version (~%1 MB) into the application folder?\n\nPython and administrator rights are not needed.")
#ifdef Q_OS_WIN
                .arg(85);
#else
                .arg(90);
#endif
    QMessageBox box(QMessageBox::Question, tr("Streamlink not found"), text,
                    QMessageBox::NoButton, this);
    QPushButton *yes = box.addButton(tr("Download and install"), QMessageBox::AcceptRole);
    QPushButton *settings = box.addButton(tr("Settings (proxy / path)"), QMessageBox::ActionRole);
    box.addButton(tr("Later"), QMessageBox::RejectRole);
    box.exec();
    if (box.clickedButton() == yes) {
        if (m_manager->usesCustomPath()) {
            m_settings.customStreamlinkPath.clear();
            m_settings.save();
        }
        runInstaller(m_settings.proxy);
    } else if (box.clickedButton() == settings) {
        openSettings();
    }
    m_installPromptShown = false;
}

void MainWindow::appendLog(const QString &line)
{
    const QString stamped = QStringLiteral("%1 %2").arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")), line);
    m_log->appendPlainText(stamped);
    qInfo().noquote() << stamped;
}

void MainWindow::updateStatus()
{
    int visible = 0;
    int hidden = 0;
    for (StreamTile *t : m_area->tiles())
        (t->isSuspended() ? hidden : visible)++;
    QString s = tr("Tiles: %1").arg(visible);
    if (hidden)
        s += tr(" (+%1 do not fit in the layout and are stopped)").arg(hidden);
    const QString exe = m_manager->executable();
    if (exe.isEmpty())
        s += tr("  ·  Streamlink: not installed");
    else if (m_manager->usesCustomPath())
        s += QStringLiteral("  ·  Streamlink: %1").arg(exe);
    else
        s += QStringLiteral("  ·  Streamlink %1").arg(m_manager->managedVersion());
    if (!m_settings.twitchToken.isEmpty())
        s += m_settings.twitchLogin.isEmpty() ? tr("  ·  Twitch: account token set")
                                              : tr("  ·  Twitch: %1").arg(m_settings.twitchLogin);
    if (m_settings.proxy.isEnabled())
        s += tr("  ·  Proxy: %1").arg(m_settings.proxy.toUrl(true));
    m_statusInfo->setText(s);
}

void MainWindow::restoreState(const StartupOptions &opts)
{
    QSettings s;
    restoreGeometry(s.value(QStringLiteral("window/geometry")).toByteArray());
    QMainWindow::restoreState(s.value(QStringLiteral("window/state")).toByteArray());
    if (!s.contains(QStringLiteral("window/geometry")))
        resize(1280, 760);

    QString layoutId = opts.layoutId.isEmpty() ? s.value(QStringLiteral("layout/mode"), QStringLiteral("auto")).toString()
                                               : opts.layoutId;
    const LayoutManager::Mode mode = LayoutManager::modeFromId(layoutId);
    m_area->setMode(mode);
    setLayoutMode(mode);

    const bool start = m_settings.autostartStreams || !opts.channels.isEmpty();
    if (!opts.channels.isEmpty()) {
        for (const QString &c : opts.channels)
            addTile(c, QString(), start);
    } else if (!opts.noRestore) {
        const int audioIdx = s.value(QStringLiteral("layout/audioTile"), 0).toInt();
        const int n = s.beginReadArray(QStringLiteral("tiles"));
        QList<StreamTile *> created;
        for (int i = 0; i < n; ++i) {
            s.setArrayIndex(i);
            StreamTile *t = addTile(s.value(QStringLiteral("channel")).toString(),
                                    s.value(QStringLiteral("quality")).toString(), false);
            t->setVolume(s.value(QStringLiteral("volume"), 80).toInt());
            created << t;
        }
        s.endArray();
        if (audioIdx >= 0 && audioIdx < created.size())
            giveAudioFocus(created.at(audioIdx));
        if (start)
            for (StreamTile *t : std::as_const(created))
                if (!t->channel().isEmpty())
                    t->start(); // suspended tiles only remember to start when they become visible
    }
}

void MainWindow::saveState() const
{
    QSettings s;
    s.setValue(QStringLiteral("window/geometry"), saveGeometry());
    s.setValue(QStringLiteral("window/state"), QMainWindow::saveState());
    s.setValue(QStringLiteral("layout/mode"), LayoutManager::info(m_area->mode()).id);
    const auto &tiles = m_area->tiles();
    s.setValue(QStringLiteral("layout/audioTile"), m_audioTile ? tiles.indexOf(m_audioTile.data()) : -1);
    s.beginWriteArray(QStringLiteral("tiles"), tiles.size());
    for (int i = 0; i < tiles.size(); ++i) {
        s.setArrayIndex(i);
        s.setValue(QStringLiteral("channel"), tiles.at(i)->channel());
        s.setValue(QStringLiteral("quality"), tiles.at(i)->quality());
        s.setValue(QStringLiteral("volume"), tiles.at(i)->volume());
    }
    s.endArray();
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    if (isFullScreen()) {
        setChromeVisible(true);
        showNormal();
    }
    m_settings.save();
    saveState();
    for (StreamTile *t : m_area->tiles())
        t->stop();
    e->accept();
}

// ---------------------------------------------------------------- self-update
void MainWindow::startupUpdateCheck()
{
    if (!m_settings.updatesCheckOnStart)
        return;
    QSettings s;
    const QDateTime last = s.value(QStringLiteral("updates/lastCheck")).toDateTime();
    if (!UpdateCore::testMode() && last.isValid() && last.secsTo(QDateTime::currentDateTimeUtc()) < 12 * 3600) {
        // checked recently: still offer what that check found
        const QString found = s.value(QStringLiteral("updates/lastFound")).toString();
        if (found.isEmpty() || UpdateCore::compareVersions(found, QStringLiteral(TMV_VERSION)) <= 0
            || found == s.value(QStringLiteral("updates/skipVersion")).toString())
            return;
        m_updateButton->setText(tr("⬆ Update %1 available").arg(found));
        disconnect(m_updateButton, &QToolButton::clicked, nullptr, nullptr);
        connect(m_updateButton, &QToolButton::clicked, this, [this] { openUpdateDialog(nullptr); });
        m_updateButton->show();
        return;
    }
    auto *checker = new UpdateChecker(m_settings.proxy, UpdateTarget::current(), I18n::current(), this);
    connect(checker, &UpdateChecker::finished, this, [this, checker](const UpdateCheckResult &res) {
        checker->deleteLater();
        QSettings s;
        if (res.status == UpdateCheckResult::Error) {
            appendLog(tr("Update check failed: %1").arg(res.error));
            return; // offline / rate limit: silent, try again next start
        }
        s.setValue(QStringLiteral("updates/lastCheck"), QDateTime::currentDateTimeUtc());
        s.setValue(QStringLiteral("updates/lastFound"), res.status == UpdateCheckResult::Available ? res.latestVersion : QString());
        if (res.status != UpdateCheckResult::Available
            || res.latestVersion == s.value(QStringLiteral("updates/skipVersion")).toString())
            return;
        appendLog(tr("Update available: %1").arg(res.latestVersion));
        m_updateButton->setText(tr("⬆ Update %1 available").arg(res.latestVersion));
        disconnect(m_updateButton, &QToolButton::clicked, nullptr, nullptr);
        connect(m_updateButton, &QToolButton::clicked, this, [this, res] { openUpdateDialog(&res); });
        m_updateButton->show();
        statusBar()->showMessage(tr("Twitch Multiview %1 is available — click “Update” in the status bar.").arg(res.latestVersion), 15000);
    });
    checker->check();
}

void MainWindow::openUpdateDialog(const UpdateCheckResult *known)
{
    auto *dlg = new UpdateDialog(m_settings.proxy, known, this);
    connect(dlg, &UpdateDialog::restartRequested, this, &MainWindow::restartAfterUpdate);
    connect(dlg, &UpdateDialog::versionSkipped, m_updateButton, &QWidget::hide);
    dlg->show();
}

void MainWindow::restartAfterUpdate(const QString &executable, const QString &version, bool streamlinkUpdate)
{
    QSettings s;
    s.setValue(QStringLiteral("updates/justUpdatedTo"), version);
    s.setValue(QStringLiteral("updates/pendingStreamlink"), streamlinkUpdate);
    s.remove(QStringLiteral("updates/lastFound"));
    s.sync();
    appendLog(tr("Updated to %1, restarting %2").arg(version, QDir::toNativeSeparators(executable)));
    close(); // saves the window state and stops the streams
    if (!QProcess::startDetached(executable, {}))
        QMessageBox::warning(nullptr, tr("Software update"),
                             tr("The update was installed, but the application could not be started again. Please start it manually."));
    qApp->quit();
}

void MainWindow::afterUpdateStart()
{
    QSettings s;
    const QString updated = s.value(QStringLiteral("updates/justUpdatedTo")).toString();
    if (updated.isEmpty())
        return;
    s.remove(QStringLiteral("updates/justUpdatedTo"));
    statusBar()->showMessage(tr("Updated to Twitch Multiview %1.").arg(QStringLiteral(TMV_VERSION)), 15000);
    appendLog(tr("Updated to Twitch Multiview %1.").arg(QStringLiteral(TMV_VERSION)));
    if (s.value(QStringLiteral("updates/pendingStreamlink")).toBool()) {
        s.remove(QStringLiteral("updates/pendingStreamlink"));
        runInstaller(m_settings.proxy); // bundled Streamlink: the release ships a newer one
    }
}
