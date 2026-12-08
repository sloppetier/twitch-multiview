#pragma once
#include <QList>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QWidget>

class StreamTile;

// Container that positions stream tiles according to the chosen layout.
// Tiles are never re-parented when the layout changes (only moved/resized),
// so their video keeps playing.
class LayoutManager : public QWidget
{
    Q_OBJECT
public:
    enum class Mode {
        Single,       // 1x1
        SideBySide,   // 2x1
        Stacked,      // 1x2
        Grid2x2,
        Grid3x3,
        MainRight,    // one big + small ones on the right
        MainBottom,   // one big + small ones at the bottom
        Auto,         // grid that adapts to the number of tiles
    };
    Q_ENUM(Mode)

    struct ModeInfo {
        Mode mode;
        QString id;      // stable id for QSettings / command line
        QString title;   // Russian UI name
        int capacity;    // max visible tiles, 0 = unlimited
    };
    static const QList<ModeInfo> &modes();
    static ModeInfo info(Mode m);
    static Mode modeFromId(const QString &id, Mode fallback = Mode::Auto);

    explicit LayoutManager(QWidget *parent = nullptr);

    Mode mode() const { return m_mode; }
    void setMode(Mode m);
    int capacity() const { return info(m_mode).capacity; }

    const QList<StreamTile *> &tiles() const { return m_tiles; }
    void addTile(StreamTile *tile);
    void removeTile(StreamTile *tile);
    void moveToFront(StreamTile *tile);

    // A single tile occupying the whole area (others hidden but still playing).
    void setFocusedTile(StreamTile *tile);
    StreamTile *focusedTile() const;

    void relayout();

signals:
    void emptySlotActivated();    // double click on an empty slot
    void layoutChanged();

protected:
    void resizeEvent(QResizeEvent *e) override;
    void paintEvent(QPaintEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;

private:
    QList<QRect> computeRects(int count) const;

    Mode m_mode = Mode::Auto;
    QList<StreamTile *> m_tiles;
    QPointer<StreamTile> m_focused;
    QList<QRect> m_emptySlots;
};
