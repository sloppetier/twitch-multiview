#pragma once
#include "TwitchFollows.h"

#include <QDateTime>
#include <QSet>
#include <QWidget>

struct AppSettings;
class ImageLoader;
class QLabel;
class QLineEdit;
class QTimer;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

// Side panel with the channels the logged-in Twitch account follows: live ones on top
// (by viewers), offline ones below (by name). Data comes from Twitch's GQL API with the
// same auth-token as the streams (see TwitchFollows).
class FollowedPanel : public QWidget
{
    Q_OBJECT
public:
    explicit FollowedPanel(const AppSettings *settings, QWidget *parent = nullptr);

    // The token or the refresh interval changed in Settings.
    void settingsChanged();
    void refresh();

signals:
    void addChannelRequested(const QString &login);
    void openSettingsRequested();
    void liveCountChanged(int live);
    void channelsWentLive(const QStringList &displayNames);
    void logMessage(const QString &text);

protected:
    void showEvent(QShowEvent *e) override;

private:
    bool hasAccess() const;
    void onFetched(const FollowsResult &r);
    void rebuild();
    void showMessage(const QString &html);
    void showContextMenu(const QPoint &pos);
    QString currentLogin() const;
    void updateTimer();

    const AppSettings *m_settings;
    FollowsFetcher *m_fetcher = nullptr;
    ImageLoader *m_images = nullptr;
    QTimer *m_timer = nullptr;
    QLineEdit *m_filter = nullptr;
    QToolButton *m_refreshBtn = nullptr;
    QToolButton *m_addBtn = nullptr;
    QLabel *m_message = nullptr;
    QLabel *m_status = nullptr;
    QTreeWidget *m_tree = nullptr;

    QList<FollowedChannel> m_all;
    bool m_liveOnly = false;
    bool m_loaded = false;
    QString m_lastError;
    QDateTime m_updated;
    QSet<QString> m_prevLive;
    QSet<QString> m_newLive;
    bool m_liveExpanded = true;
    bool m_offlineExpanded = true;
    bool m_rebuilding = false;
};
