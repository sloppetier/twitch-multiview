#pragma once
#include "AppSettings.h"
#include "LayoutManager.h"
#include "StreamTile.h"

#include <QMainWindow>
#include <QPointer>

class FollowedPanel;
class QActionGroup;
class QComboBox;
class QDockWidget;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QToolButton;
struct UpdateCheckResult;
class StreamTile;
class StreamlinkManager;

struct StartupOptions {
    QStringList channels;      // overrides restored channels when non-empty
    QString layoutId;          // overrides restored layout when non-empty
    bool noRestore = false;
};

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(const StartupOptions &opts, QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

private:
    void buildUi();
    void buildActions();
    void applyStyle();
    void restoreState(const StartupOptions &opts);
    void saveState() const;

    StreamTile *addTile(const QString &channel = {}, const QString &quality = {}, bool startNow = true);
    void removeTile(StreamTile *tile);
    void giveAudioFocus(StreamTile *tile);
    void makeMain(StreamTile *tile);
    void onTileActivated(StreamTile *tile);
    void toggleTileFullscreen(StreamTile *tile);
    void setLayoutMode(LayoutManager::Mode mode);
    void toggleFullscreen();
    void setChromeVisible(bool visible);
    void setTileControlsVisible(bool visible);
    void openSettings();
    void addFromFollowed(const QString &login);
    void runInstaller(const ProxyConfig &proxy);
    void offerInstallIfMissing();
    void appendLog(const QString &line);
    void updateStatus();
    void startupUpdateCheck();
    void openUpdateDialog(const UpdateCheckResult *known);
    void restartAfterUpdate(const QString &executable, const QString &version, bool streamlinkUpdate);
    void afterUpdateStart();

    AppSettings m_settings;
    StreamlinkManager *m_manager = nullptr;
    LayoutManager *m_area = nullptr;
    QLineEdit *m_addEdit = nullptr;
    QComboBox *m_layoutBox = nullptr;
    QActionGroup *m_layoutGroup = nullptr;
    QDockWidget *m_logDock = nullptr;
    QPlainTextEdit *m_log = nullptr;
    QDockWidget *m_followedDock = nullptr;
    FollowedPanel *m_followed = nullptr;
    bool m_followedWasVisible = false;
    QLabel *m_statusInfo = nullptr;
    QToolButton *m_updateButton = nullptr;
    QAction *m_tileControlsAction = nullptr;
    QAction *m_fullscreenAction = nullptr;
    QPointer<StreamTile> m_audioTile;
    bool m_tileFullscreen = false;
    bool m_wasMaximized = false;
    bool m_installPromptShown = false;
};
