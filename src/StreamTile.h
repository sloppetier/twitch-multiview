#pragma once
#include <QFrame>
#include <QMediaPlayer>
#include <QPointer>
#include <QProcess>
#include <QTimer>
#include <QUrl>

class QAudioOutput;
class QComboBox;
class QLabel;
class QLineEdit;
class QSlider;
class QStackedWidget;
class QToolButton;
class SoftwareVideoWidget;
class QWidget;
class StreamlinkManager;
class LiveStreamBuffer;
struct AppSettings;

// One stream cell: header with controls, video area, status line.
// Playback pipeline:
//   streamlink --stdout <channel> <quality>
//     -> [ffmpeg -c copy -f mpegts]   (remux; Twitch often sends fragmented MP4)
//     -> LiveStreamBuffer (QIODevice) -> QMediaPlayer::setSourceDevice -> QVideoWidget
class StreamTile : public QFrame
{
    Q_OBJECT
public:
    enum class State { Idle, Starting, Buffering, Playing, Offline, Error, Suspended };

    StreamTile(StreamlinkManager *manager, AppSettings *settings, QWidget *parent = nullptr);
    ~StreamTile() override;

    QString channel() const;
    void setChannel(const QString &channel);
    QString quality() const;
    void setQuality(const QString &quality);
    int volume() const;
    void setVolume(int percent);
    bool isMuted() const;
    void setMuted(bool muted);
    State state() const { return m_state; }
    bool isActive() const; // streamlink running or player active

    void setAudioFocus(bool focused);
    void flashHighlight(); // short colored border: "this is the one you asked for"       // visual highlight of the tile that has sound
    void setControlsVisible(bool visible);
    void setSuspended(bool suspended);      // hidden by the layout: stop and remember to resume
    bool isSuspended() const { return m_suspended; }
    void focusChannelEdit();

public slots:
    void start();
    void stop();
    void reload() { start(); }

signals:
    void closeRequested(StreamTile *tile);
    void makeMainRequested(StreamTile *tile);
    void fullscreenRequested(StreamTile *tile);
    void audioFocusRequested(StreamTile *tile);
    void activated(StreamTile *tile);        // left click on the video area
    void channelChanged(StreamTile *tile);
    void streamlinkMissing();
    void logMessage(const QString &line);

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override;
    void resizeEvent(QResizeEvent *e) override;

private:
    void setState(State s, const QString &text = {});
    void handleStreamData();
    void handleLogOutput();
    void handleLine(const QString &line);
    void attachPlayer();
    void detachPlayer();
    void onProcessFinished(int code, QProcess::ExitStatus status);
    void onMediaStatus(QMediaPlayer::MediaStatus status);
    void onPlayerError(QMediaPlayer::Error error, const QString &text);
    void connectPlayer();
    void scheduleRetry(int seconds, const QString &why);
    void updateMuteIcon();
    void killProcess();
    void removeAuthConfig();
    void log(const QString &line);

    StreamlinkManager *m_manager;
    AppSettings *m_settings;

    QWidget *m_header = nullptr;
    QWidget *m_footer = nullptr;
    QLineEdit *m_channelEdit = nullptr;
    QComboBox *m_qualityBox = nullptr;
    QToolButton *m_playBtn = nullptr;
    QToolButton *m_muteBtn = nullptr;
    QSlider *m_volumeSlider = nullptr;
    QToolButton *m_mainBtn = nullptr;
    QToolButton *m_fullBtn = nullptr;
    QToolButton *m_closeBtn = nullptr;
    QStackedWidget *m_stack = nullptr;
    QLabel *m_message = nullptr;
    QWidget *m_video = nullptr;              // QVideoWidget or SoftwareVideoWidget
    SoftwareVideoWidget *m_softVideo = nullptr;
    QLabel *m_statusLabel = nullptr;

    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audio = nullptr;
    QPointer<QProcess> m_proc;   // streamlink
    QPointer<QProcess> m_remux;  // optional ffmpeg (stdin <- streamlink stdout)
    QByteArray m_remuxLog;
    QByteArray m_logBuffer;
    QPointer<LiveStreamBuffer> m_buffer;
    bool m_playerAttached = false;
    QTimer m_retryTimer;
    State m_state = State::Idle;
    QString m_lastError;
    int m_failures = 0; // consecutive failed starts, for back-off
    bool m_suspended = false;
    bool m_resumeAfterSuspend = false;
    bool m_hasAudioFocus = false;
    QString m_authConfig;        // temp streamlink config with the Twitch token (deleted ASAP)
    bool m_authFailed = false;   // Twitch rejected the token: do not retry
};
