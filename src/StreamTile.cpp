#include "StreamTile.h"
#include "AppSettings.h"
#include "LiveStreamBuffer.h"
#include "ProcessGuard.h"
#include "StreamlinkManager.h"

#include <QAudioOutput>
#include <QComboBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QSlider>
#include <QStackedWidget>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVideoWidget>
#include "SoftwareVideoWidget.h"
#include <QVideoSink>
#include <QPainter>
#include <QPainterPath>
#include <QIcon>
#include <QPixmap>

namespace {
const QStringList kDefaultQualities = {
    QStringLiteral("best"),  QStringLiteral("1080p60"), QStringLiteral("1080p"),
    QStringLiteral("720p60"), QStringLiteral("720p"),   QStringLiteral("480p"),
    QStringLiteral("360p"),  QStringLiteral("160p"),    QStringLiteral("worst"),
    QStringLiteral("audio_only"),
};

// Speaker icon drawn in code: the style's volume icons come from the desktop icon
// theme on some systems and are missing in the static build.
QIcon volumeIcon(bool muted)
{
    QIcon icon;
    for (int px : {16, 24, 32, 48}) {
        QPixmap pm(px, px);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(px / 16.0, px / 16.0);
        const QColor c(220, 220, 228);
        QPainterPath body;
        body.moveTo(2, 6); body.lineTo(5, 6); body.lineTo(9, 2.5); body.lineTo(9, 13.5);
        body.lineTo(5, 10); body.lineTo(2, 10); body.closeSubpath();
        p.fillPath(body, c);
        QPen pen(muted ? QColor(235, 90, 90) : c, 1.4, Qt::SolidLine, Qt::RoundCap);
        p.setPen(pen);
        if (muted) {
            p.drawLine(QPointF(11, 5.5), QPointF(15, 10.5));
            p.drawLine(QPointF(15, 5.5), QPointF(11, 10.5));
        } else {
            p.drawArc(QRectF(7, 5, 5, 6), -60 * 16, 120 * 16);
            p.drawArc(QRectF(6.5, 2.5, 8, 11), -60 * 16, 120 * 16);
        }
        p.end();
        icon.addPixmap(pm);
    }
    return icon;
}

QToolButton *makeButton(QWidget *parent, QStyle::StandardPixmap icon, const QString &tip)
{
    auto *b = new QToolButton(parent);
    b->setIcon(parent->style()->standardIcon(icon));
    b->setToolTip(tip);
    b->setAutoRaise(true);
    b->setFocusPolicy(Qt::NoFocus);
    return b;
}
}

StreamTile::StreamTile(StreamlinkManager *manager, AppSettings *settings, QWidget *parent)
    : QFrame(parent), m_manager(manager), m_settings(settings)
{
    setObjectName(QStringLiteral("StreamTile"));
    setFrameShape(QFrame::NoFrame);
    setAttribute(Qt::WA_StyledBackground);
    setProperty("audioFocus", false);

    // --- header -----------------------------------------------------------
    m_header = new QWidget(this);
    m_header->setObjectName(QStringLiteral("TileHeader"));
    auto *h = new QHBoxLayout(m_header);
    h->setContentsMargins(4, 2, 2, 2);
    h->setSpacing(2);

    m_channelEdit = new QLineEdit(m_header);
    m_channelEdit->setPlaceholderText(QStringLiteral("канал или ссылка twitch.tv/…"));
    m_channelEdit->setClearButtonEnabled(true);
    m_channelEdit->setMinimumWidth(60);

    m_qualityBox = new QComboBox(m_header);
    m_qualityBox->setEditable(true);
    m_qualityBox->addItems(kDefaultQualities);
    m_qualityBox->setToolTip(QStringLiteral("Качество (можно ввести своё, напр. 720p60,best)"));
    m_qualityBox->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_qualityBox->setInsertPolicy(QComboBox::NoInsert);
    m_qualityBox->setCurrentText(settings->defaultQuality);

    m_playBtn = makeButton(m_header, QStyle::SP_MediaPlay, QStringLiteral("Запустить / перезапустить (Enter)"));
    m_muteBtn = makeButton(m_header, QStyle::SP_MediaVolume, QStringLiteral("Звук вкл/выкл (клик по видео — звук только этой плитки)"));
    m_volumeSlider = new QSlider(Qt::Horizontal, m_header);
    m_volumeSlider->setRange(0, 100);
    m_volumeSlider->setValue(80);
    m_volumeSlider->setFixedWidth(70);
    m_volumeSlider->setToolTip(QStringLiteral("Громкость"));
    m_volumeSlider->setFocusPolicy(Qt::NoFocus);
    m_mainBtn = makeButton(m_header, QStyle::SP_ArrowUp, QStringLiteral("Сделать главной (первой)"));
    m_fullBtn = makeButton(m_header, QStyle::SP_TitleBarMaxButton, QStringLiteral("Развернуть плитку (двойной клик по видео)"));
    m_closeBtn = makeButton(m_header, QStyle::SP_TitleBarCloseButton, QStringLiteral("Закрыть плитку"));

    h->addWidget(m_channelEdit, 1);
    h->addWidget(m_qualityBox);
    h->addWidget(m_playBtn);
    h->addWidget(m_muteBtn);
    h->addWidget(m_volumeSlider);
    h->addWidget(m_mainBtn);
    h->addWidget(m_fullBtn);
    h->addWidget(m_closeBtn);

    // --- video area --------------------------------------------------------
    m_stack = new QStackedWidget(this);
    m_message = new QLabel(m_stack);
    m_message->setObjectName(QStringLiteral("TileMessage"));
    m_message->setAlignment(Qt::AlignCenter);
    m_message->setWordWrap(true);
    m_message->setText(QStringLiteral("Введите имя канала и нажмите Enter"));
    if (SoftwareVideoWidget::preferred()) {
        m_softVideo = new SoftwareVideoWidget(m_stack);
        m_video = m_softVideo;
    } else {
        auto *vw = new QVideoWidget(m_stack);
        vw->setAspectRatioMode(Qt::KeepAspectRatio);
        m_video = vw;
    }
    m_stack->addWidget(m_message);
    m_stack->addWidget(m_video);
    m_stack->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);

    // --- footer ------------------------------------------------------------
    m_footer = new QWidget(this);
    m_footer->setObjectName(QStringLiteral("TileFooter"));
    auto *f = new QHBoxLayout(m_footer);
    f->setContentsMargins(6, 0, 6, 1);
    m_statusLabel = new QLabel(m_footer);
    m_statusLabel->setObjectName(QStringLiteral("TileStatus"));
    f->addWidget(m_statusLabel, 1);

    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(2, 2, 2, 2);
    v->setSpacing(0);
    v->addWidget(m_header);
    v->addWidget(m_stack, 1);
    v->addWidget(m_footer);

    // --- media ---------------------------------------------------------------
    m_player = new QMediaPlayer(this);
    m_audio = new QAudioOutput(this);
    m_audio->setVolume(0.8f);
    m_player->setAudioOutput(m_audio);
    if (m_softVideo)
        m_player->setVideoOutput(m_softVideo->videoSink());
    else
        m_player->setVideoOutput(m_video);
    connectPlayer();

    m_retryTimer.setSingleShot(true);
    connect(&m_retryTimer, &QTimer::timeout, this, &StreamTile::start);

    // --- wiring --------------------------------------------------------------
    connect(m_channelEdit, &QLineEdit::returnPressed, this, [this] {
        emit channelChanged(this);
        start();
    });
    connect(m_qualityBox, &QComboBox::activated, this, [this] {
        if (!channel().isEmpty())
            start();
    });
    connect(m_qualityBox->lineEdit(), &QLineEdit::returnPressed, this, [this] {
        if (!channel().isEmpty())
            start();
    });
    connect(m_playBtn, &QToolButton::clicked, this, &StreamTile::start);
    connect(m_muteBtn, &QToolButton::clicked, this, [this] {
        if (isMuted())
            emit audioFocusRequested(this); // main window decides about other tiles
        else
            setMuted(true);
    });
    connect(m_volumeSlider, &QSlider::valueChanged, this, [this](int val) {
        m_audio->setVolume(static_cast<float>(val) / 100.0f);
    });
    connect(m_mainBtn, &QToolButton::clicked, this, [this] { emit makeMainRequested(this); });
    connect(m_fullBtn, &QToolButton::clicked, this, [this] { emit fullscreenRequested(this); });
    connect(m_closeBtn, &QToolButton::clicked, this, [this] { emit closeRequested(this); });
    connect(m_audio, &QAudioOutput::mutedChanged, this, &StreamTile::updateMuteIcon);

    m_video->installEventFilter(this);
    m_message->installEventFilter(this);
    m_stack->installEventFilter(this);
    for (QObject *child : m_video->children())
        child->installEventFilter(this);

    setControlsVisible(settings->showTileControls);
    setState(State::Idle);
}

StreamTile::~StreamTile()
{
    m_retryTimer.stop();
    detachPlayer();
    killProcess();
}

void StreamTile::connectPlayer()
{
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, &StreamTile::onMediaStatus);
    connect(m_player, &QMediaPlayer::errorOccurred, this, &StreamTile::onPlayerError);
}

QString StreamTile::channel() const { return StreamlinkManager::normalizeChannel(m_channelEdit->text()); }

void StreamTile::setChannel(const QString &c) { m_channelEdit->setText(StreamlinkManager::normalizeChannel(c)); }

QString StreamTile::quality() const { return m_qualityBox->currentText().trimmed(); }

void StreamTile::setQuality(const QString &q)
{
    if (!q.isEmpty())
        m_qualityBox->setCurrentText(q);
}

int StreamTile::volume() const { return m_volumeSlider->value(); }

void StreamTile::setVolume(int percent) { m_volumeSlider->setValue(qBound(0, percent, 100)); }

bool StreamTile::isMuted() const { return m_audio->isMuted(); }

void StreamTile::setMuted(bool muted)
{
    m_audio->setMuted(muted);
    updateMuteIcon();
}

void StreamTile::updateMuteIcon()
{
    static const QIcon on = volumeIcon(false);
    static const QIcon off = volumeIcon(true);
    m_muteBtn->setIcon(m_audio->isMuted() ? off : on);
}

void StreamTile::setAudioFocus(bool focused)
{
    if (m_hasAudioFocus == focused)
        return;
    m_hasAudioFocus = focused;
    setProperty("audioFocus", focused);
    style()->unpolish(this);
    style()->polish(this);
}

void StreamTile::setControlsVisible(bool visible)
{
    m_header->setVisible(visible);
    m_footer->setVisible(visible);
    layout()->setContentsMargins(visible ? 2 : 1, visible ? 2 : 1, visible ? 2 : 1, visible ? 2 : 1);
}

void StreamTile::focusChannelEdit() { m_channelEdit->setFocus(); }

bool StreamTile::isActive() const
{
    return (m_proc && m_proc->state() != QProcess::NotRunning) || m_state == State::Playing
        || m_state == State::Buffering || m_state == State::Starting;
}

void StreamTile::setSuspended(bool suspended)
{
    if (m_suspended == suspended)
        return;
    m_suspended = suspended;
    if (suspended) {
        m_resumeAfterSuspend = isActive() || m_retryTimer.isActive();
        stop();
        setState(State::Suspended);
    } else if (m_resumeAfterSuspend) {
        m_resumeAfterSuspend = false;
        start();
    } else {
        setState(State::Idle);
    }
}

void StreamTile::log(const QString &line)
{
    const QString c = channel();
    emit logMessage(QStringLiteral("[%1] %2").arg(c.isEmpty() ? QStringLiteral("—") : c, line));
}

void StreamTile::setState(State s, const QString &text)
{
    m_state = s;
    QString status;
    switch (s) {
    case State::Idle:      status = QStringLiteral("Остановлено"); break;
    case State::Starting:  status = QStringLiteral("Запуск streamlink…"); break;
    case State::Buffering: status = QStringLiteral("Буферизация…"); break;
    case State::Playing:   status = QStringLiteral("В эфире"); break;
    case State::Offline:   status = QStringLiteral("Оффлайн"); break;
    case State::Error:     status = QStringLiteral("Ошибка"); break;
    case State::Suspended: status = QStringLiteral("Скрыта раскладкой (остановлена)"); break;
    }
    if (!text.isEmpty())
        status += QStringLiteral(" — ") + text;
    m_statusLabel->setText(status);
    m_statusLabel->setToolTip(status);

    if (s == State::Playing || s == State::Buffering) {
        m_stack->setCurrentWidget(m_video);
    } else {
        QString msg = channel().isEmpty() ? QStringLiteral("Введите имя канала и нажмите Enter")
                                          : QStringLiteral("%1\n%2").arg(channel(), status);
        m_message->setText(msg);
        m_stack->setCurrentWidget(m_message);
    }
    m_playBtn->setIcon(style()->standardIcon(
        (s == State::Idle || s == State::Offline || s == State::Error || s == State::Suspended)
            ? QStyle::SP_MediaPlay : QStyle::SP_BrowserReload));
}

void StreamTile::killProcess()
{
    for (QPointer<QProcess> *slot : {&m_proc, &m_remux}) {
        QProcess *p = *slot;
        *slot = nullptr;
        if (!p)
            continue;
        p->disconnect(this);
        if (p->state() != QProcess::NotRunning) {
            connect(p, &QProcess::finished, p, &QObject::deleteLater);
            ProcessGuard::terminateTree(p);
        } else {
            p->deleteLater();
        }
    }
}

void StreamTile::stop()
{
    m_retryTimer.stop();
    detachPlayer();
    killProcess();
    m_failures = 0;
    if (!m_suspended)
        setState(State::Idle);
}

void StreamTile::attachPlayer()
{
    if (m_playerAttached || !m_buffer)
        return;
    m_playerAttached = true;
    setState(State::Buffering);
    m_player->setSourceDevice(m_buffer);
    m_player->play();
}

void StreamTile::detachPlayer()
{
    // Wake the demuxer thread first (it may be blocked waiting for data),
    // then let the player release the device before it is destroyed.
    if (m_buffer)
        m_buffer->finish();
    m_player->stop();
    m_player->setSource(QUrl());
    m_playerAttached = false;
    if (m_softVideo)
        m_softVideo->clear();
    if (m_buffer) {
        m_buffer->deleteLater();
        m_buffer = nullptr;
    }
}

void StreamTile::start()
{
    m_retryTimer.stop();
    detachPlayer();
    killProcess();
    m_logBuffer.clear();
    m_lastError.clear();

    if (m_suspended) {
        m_resumeAfterSuspend = true;
        return;
    }
    const QString ch = channel();
    if (ch.isEmpty()) {
        setState(State::Idle);
        focusChannelEdit();
        return;
    }
    m_channelEdit->setText(ch);
    const QString exe = m_manager->executable();
    if (exe.isEmpty()) {
        setState(State::Error, QStringLiteral("Streamlink не установлен"));
        emit streamlinkMissing();
        return;
    }

    const QStringList args = m_manager->buildStreamArgs(ch, quality());
    log(QStringLiteral("запуск: %1").arg(m_manager->describeCommand(args)));

    auto *p = new QProcess(this);
    m_proc = p;
    p->setProcessChannelMode(QProcess::SeparateChannels);
    p->setProcessEnvironment(m_manager->environment());
    m_buffer = new LiveStreamBuffer(this);
    m_remuxLog.clear();

    const QString ffmpeg = m_manager->ffmpegExecutable();
    QProcess *videoSource = p;
    if (!ffmpeg.isEmpty()) {
        auto *r = new QProcess(this);
        m_remux = r;
        r->setProcessChannelMode(QProcess::SeparateChannels);
        p->setStandardOutputProcess(r);
        connect(r, &QProcess::readyReadStandardError, this, [this, r] {
            m_remuxLog += r->readAllStandardError();
            int i;
            while ((i = m_remuxLog.indexOf('\n')) >= 0) {
                const QString l = QString::fromUtf8(m_remuxLog.left(i)).trimmed();
                m_remuxLog.remove(0, i + 1);
                if (!l.isEmpty())
                    log(QStringLiteral("ffmpeg: ") + l);
            }
        });
        connect(r, &QProcess::finished, this, [this, r](int code) {
            if (r != m_remux || !m_proc)
                return;
            // ffmpeg died while streamlink still runs: restart the pipeline
            log(QStringLiteral("ffmpeg завершился (код %1)").arg(code));
            m_lastError = QStringLiteral("ошибка ffmpeg (код %1)").arg(code);
            ProcessGuard::terminateTree(m_proc); // -> onProcessFinished handles retry
        });
        ProcessGuard::prepare(r);
        r->start(ffmpeg, StreamlinkManager::remuxArgs());
        ProcessGuard::attach(r);
        log(QStringLiteral("ремукс: %1").arg(StreamlinkManager::quoteCommand(ffmpeg, StreamlinkManager::remuxArgs())));
        videoSource = r;
    } else {
        log(QStringLiteral("ffmpeg не найден — потоки в формате fMP4 могут не воспроизводиться"));
    }
    connect(videoSource, &QProcess::readyReadStandardOutput, this, &StreamTile::handleStreamData);
    connect(p, &QProcess::readyReadStandardError, this, &StreamTile::handleLogOutput);
    connect(p, &QProcess::finished, this, &StreamTile::onProcessFinished);
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart && p == m_proc) {
            log(QStringLiteral("не удалось запустить streamlink: %1").arg(p->errorString()));
            setState(State::Error, QStringLiteral("не удалось запустить streamlink"));
        }
    });
    ProcessGuard::prepare(p);
    setState(State::Starting);
    p->start(exe, args);
    ProcessGuard::attach(p);
}

void StreamTile::handleStreamData()
{
    QProcess *src = m_remux ? m_remux.data() : m_proc.data();
    if (!src || !m_buffer)
        return;
    const QByteArray data = src->readAllStandardOutput();
    if (data.isEmpty())
        return;
    m_buffer->append(data);
    if (!m_playerAttached)
        attachPlayer(); // first bytes of video: start the player
}

void StreamTile::handleLogOutput()
{
    if (!m_proc)
        return;
    m_logBuffer += m_proc->readAllStandardError();
    int idx;
    while ((idx = m_logBuffer.indexOf('\n')) >= 0) {
        const QString line = QString::fromUtf8(m_logBuffer.left(idx)).trimmed();
        m_logBuffer.remove(0, idx + 1);
        if (!line.isEmpty())
            handleLine(line);
    }
}

void StreamTile::handleLine(const QString &line)
{
    log(line);

    static const QRegularExpression availRe(QStringLiteral("Available streams:\\s*(.+)$"));

    if (line.contains(QLatin1String("Opening stream:")))
        setState(State::Buffering, line.section(QLatin1String("Opening stream:"), 1).trimmed());
    const auto am = availRe.match(line);
    if (am.hasMatch()) {
        // "audio_only, 160p30 (worst), 360p30, ..., 1080p60 (best)" -> real variants of this channel
        QStringList real;
        for (QString s : am.captured(1).split(QLatin1Char(','))) {
            s = s.trimmed();
            s.remove(QRegularExpression(QStringLiteral("\\s*\\(.*\\)")));
            if (!s.isEmpty())
                real << s;
        }
        const QString current = m_qualityBox->currentText();
        QStringList items{QStringLiteral("best")};
        for (auto it = real.crbegin(); it != real.crend(); ++it)
            if (*it != QLatin1String("audio_only"))
                items << *it;
        items << QStringLiteral("worst");
        if (real.contains(QStringLiteral("audio_only")))
            items << QStringLiteral("audio_only");
        const QSignalBlocker block(m_qualityBox);
        m_qualityBox->clear();
        m_qualityBox->addItems(items);
        m_qualityBox->setCurrentText(current);
        m_qualityBox->setToolTip(QStringLiteral("Доступно: %1").arg(real.join(QStringLiteral(", "))));
        return;
    }
    if (line.startsWith(QLatin1String("error:"), Qt::CaseInsensitive)
        || line.contains(QLatin1String("[error]"))) {
        m_lastError = line.section(QLatin1Char(':'), 1).trimmed();
        if (m_lastError.isEmpty())
            m_lastError = line;
    }
}

void StreamTile::onProcessFinished(int code, QProcess::ExitStatus status)
{
    Q_UNUSED(status);
    handleStreamData();
    handleLogOutput();
    const bool hadVideo = m_buffer && m_buffer->totalReceived() > 0;
    detachPlayer();
    killProcess(); // also stops ffmpeg
    log(QStringLiteral("streamlink завершился (код %1)").arg(code));
    m_failures = hadVideo ? 0 : m_failures + 1;

    const bool offline = m_lastError.contains(QLatin1String("No playable streams"), Qt::CaseInsensitive)
        || m_lastError.contains(QLatin1String("offline"), Qt::CaseInsensitive);
    if (offline) {
        setState(State::Offline, QStringLiteral("канал не в эфире"));
        if (m_settings->autoReconnect)
            scheduleRetry(m_settings->reconnectSeconds, QStringLiteral("канал оффлайн"));
    } else {
        setState(State::Error, m_lastError.isEmpty() ? QStringLiteral("streamlink завершился (код %1)").arg(code)
                                                     : m_lastError);
        if (m_settings->autoReconnect) {
            // stream dropped after playing -> reconnect fast; repeated failures -> back off
            const int delay = hadVideo ? 2 : qMin(m_settings->reconnectSeconds, 5 * m_failures);
            scheduleRetry(qMax(2, delay), hadVideo ? QStringLiteral("поток прервался") : QStringLiteral("ошибка"));
        }
    }
}

void StreamTile::scheduleRetry(int seconds, const QString &why)
{
    m_retryTimer.start(seconds * 1000);
    m_statusLabel->setText(m_statusLabel->text()
                           + QStringLiteral(" · повтор через %1 с").arg(seconds));
    log(QStringLiteral("%1, повтор через %2 с").arg(why).arg(seconds));
}

void StreamTile::onMediaStatus(QMediaPlayer::MediaStatus status)
{
    if (!m_playerAttached)
        return;
    switch (status) {
    case QMediaPlayer::LoadingMedia:
    case QMediaPlayer::StalledMedia:
        setState(State::Buffering);
        break;
    case QMediaPlayer::BufferingMedia:
    case QMediaPlayer::BufferedMedia:
    case QMediaPlayer::LoadedMedia:
        if (m_state != State::Playing)
            setState(State::Playing);
        break;
    case QMediaPlayer::EndOfMedia:
    case QMediaPlayer::InvalidMedia:
        // Data stopped (stalled > 30 s) or could not be decoded while streamlink is
        // still alive: restart the whole pipeline. If streamlink exits by itself,
        // onProcessFinished() handles it instead.
        if (m_proc && m_proc->state() == QProcess::Running) {
            log(status == QMediaPlayer::EndOfMedia ? QStringLiteral("поток остановился, перезапуск")
                                                   : QStringLiteral("плеер не смог открыть поток, перезапуск"));
            QTimer::singleShot(0, this, [this] {
                ++m_failures;
                if (m_settings->autoReconnect)
                    scheduleRetry(qMin(30, 2 * m_failures), QStringLiteral("перезапуск"));
                else
                    stop();
            });
        }
        break;
    default:
        break;
    }
}

void StreamTile::onPlayerError(QMediaPlayer::Error error, const QString &text)
{
    if (error == QMediaPlayer::NoError || !m_playerAttached)
        return;
    log(QStringLiteral("ошибка плеера: %1").arg(text));
    m_lastError = text;
}

void StreamTile::resizeEvent(QResizeEvent *e)
{
    QFrame::resizeEvent(e);
    // Compact header for small tiles (sidebars, 3x3 grids, HiDPI-scaled screens).
    const int w = width();
    const qreal unit = fontMetrics().averageCharWidth();
    m_volumeSlider->setVisible(w > unit * 62);
    m_mainBtn->setVisible(w > unit * 48);
    m_qualityBox->setVisible(w > unit * 36);
}

bool StreamTile::eventFilter(QObject *obj, QEvent *ev)
{
    Q_UNUSED(obj);
    if (ev->type() == QEvent::MouseButtonPress) {
        auto *me = static_cast<QMouseEvent *>(ev);
        if (me->button() == Qt::LeftButton)
            emit activated(this);
        else if (me->button() == Qt::MiddleButton)
            emit makeMainRequested(this);
    } else if (ev->type() == QEvent::MouseButtonDblClick) {
        emit fullscreenRequested(this);
        return true;
    }
    return QFrame::eventFilter(obj, ev);
}
