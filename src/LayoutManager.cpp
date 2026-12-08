#include "LayoutManager.h"
#include "StreamTile.h"

#include <QMouseEvent>
#include <QPainter>
#include <cmath>

namespace {
constexpr int kGap = 4;

// Splits r into a cols x rows grid and returns the first n cells.
QList<QRect> grid(const QRect &r, int cols, int rows, int n, bool centerLastRow = false)
{
    QList<QRect> out;
    if (cols <= 0 || rows <= 0)
        return out;
    const double cw = (r.width() - kGap * (cols - 1)) / double(cols);
    const double ch = (r.height() - kGap * (rows - 1)) / double(rows);
    for (int i = 0; i < n; ++i) {
        const int row = i / cols;
        int col = i % cols;
        double offset = 0;
        if (centerLastRow && row == rows - 1) {
            const int inLast = n - row * cols;
            offset = (cols - inLast) * (cw + kGap) / 2.0;
        }
        const int x = qRound(r.x() + offset + col * (cw + kGap));
        const int y = qRound(r.y() + row * (ch + kGap));
        out << QRect(x, y, qRound(cw), qRound(ch));
    }
    return out;
}
}

const QList<LayoutManager::ModeInfo> &LayoutManager::modes()
{
    static const QList<ModeInfo> list = {
        {Mode::Single,     QStringLiteral("1x1"),        QStringLiteral("1 × 1"),                    1},
        {Mode::SideBySide, QStringLiteral("2x1"),        QStringLiteral("2 рядом (2 × 1)"),          2},
        {Mode::Stacked,    QStringLiteral("1x2"),        QStringLiteral("2 друг над другом (1 × 2)"), 2},
        {Mode::Grid2x2,    QStringLiteral("2x2"),        QStringLiteral("Сетка 2 × 2"),              4},
        {Mode::Grid3x3,    QStringLiteral("3x3"),        QStringLiteral("Сетка 3 × 3"),              9},
        {Mode::MainRight,  QStringLiteral("main-right"), QStringLiteral("Главная + справа"),         0},
        {Mode::MainBottom, QStringLiteral("main-bottom"),QStringLiteral("Главная + снизу"),          0},
        {Mode::MainCorner, QStringLiteral("main-corner"),QStringLiteral("Главная + справа и снизу"), 0},
        {Mode::Auto,       QStringLiteral("auto"),       QStringLiteral("Авто-сетка"),               0},
    };
    return list;
}

LayoutManager::ModeInfo LayoutManager::info(Mode m)
{
    for (const auto &i : modes())
        if (i.mode == m)
            return i;
    return modes().last();
}

LayoutManager::Mode LayoutManager::modeFromId(const QString &id, Mode fallback)
{
    for (const auto &i : modes())
        if (i.id == id)
            return i.mode;
    return fallback;
}

LayoutManager::LayoutManager(QWidget *parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("LayoutArea"));
    setAttribute(Qt::WA_StyledBackground);
    setMinimumSize(200, 120);
}

void LayoutManager::setMode(Mode m)
{
    m_mode = m;
    m_focused = nullptr;
    relayout();
    emit layoutChanged();
}

void LayoutManager::addTile(StreamTile *tile)
{
    tile->setParent(this);
    m_tiles << tile;
    relayout();
    tile->show();
    emit layoutChanged();
}

void LayoutManager::removeTile(StreamTile *tile)
{
    m_tiles.removeAll(tile);
    if (m_focused == tile)
        m_focused = nullptr;
    relayout();
    emit layoutChanged();
}

void LayoutManager::moveToFront(StreamTile *tile)
{
    if (!m_tiles.contains(tile))
        return;
    m_tiles.removeAll(tile);
    m_tiles.prepend(tile);
    relayout();
    emit layoutChanged();
}

bool LayoutManager::isMainLayout() const
{
    return m_mode == Mode::MainRight || m_mode == Mode::MainBottom || m_mode == Mode::MainCorner;
}

StreamTile *LayoutManager::mainTile() const
{
    return isMainLayout() && !m_tiles.isEmpty() ? m_tiles.first() : nullptr;
}

void LayoutManager::swapWithMain(StreamTile *tile)
{
    const int i = m_tiles.indexOf(tile);
    if (i <= 0)
        return;
    m_tiles.swapItemsAt(0, i);
    relayout();
    emit layoutChanged();
}

StreamTile *LayoutManager::focusedTile() const { return m_focused.data(); }

void LayoutManager::setFocusedTile(StreamTile *tile)
{
    m_focused = tile;
    relayout();
}

void LayoutManager::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    relayout();
}

QList<QRect> LayoutManager::computeRects(int n) const
{
    const QRect r = rect();
    switch (m_mode) {
    case Mode::Single:     return grid(r, 1, 1, qMin(n, 1));
    case Mode::SideBySide: return grid(r, 2, 1, qMin(n, 2));
    case Mode::Stacked:    return grid(r, 1, 2, qMin(n, 2));
    case Mode::Grid2x2:    return grid(r, 2, 2, qMin(n, 4));
    case Mode::Grid3x3:    return grid(r, 3, 3, qMin(n, 9));
    case Mode::MainRight:
    case Mode::MainBottom: {
        if (n <= 1)
            return grid(r, 1, 1, n);
        const int others = n - 1;
        QList<QRect> out;
        if (m_mode == Mode::MainRight) {
            const int cols = others > 4 ? 2 : 1;
            const int rows = int(std::ceil(others / double(cols)));
            const int sideW = qRound(r.width() * (cols == 1 ? 0.25 : 0.34));
            out << QRect(r.x(), r.y(), r.width() - sideW - kGap, r.height());
            out << grid(QRect(r.right() - sideW + 1, r.y(), sideW, r.height()), cols, rows, others);
        } else {
            const int rows = others > 5 ? 2 : 1;
            const int cols = int(std::ceil(others / double(rows)));
            const int sideH = qRound(r.height() * (rows == 1 ? 0.25 : 0.36));
            out << QRect(r.x(), r.y(), r.width(), r.height() - sideH - kGap);
            out << grid(QRect(r.x(), r.bottom() - sideH + 1, r.width(), sideH), cols, rows, others, true);
        }
        return out;
    }
    case Mode::MainCorner:
        return cornerRects(n);
    case Mode::Auto: {
        if (n <= 0)
            return {};
        // Pick the column count that gives the largest 16:9 video per tile.
        int bestCols = 1;
        double bestArea = -1;
        for (int cols = 1; cols <= n; ++cols) {
            const int rows = int(std::ceil(n / double(cols)));
            const double w = (r.width() - kGap * (cols - 1)) / double(cols);
            const double h = (r.height() - kGap * (rows - 1)) / double(rows) - 50; // minus tile bars
            const double vw = qMin(w, h * 16.0 / 9.0);
            const double area = vw * vw * 9.0 / 16.0;
            if (area > bestArea + 1) {
                bestArea = area;
                bestCols = cols;
            }
        }
        const int rows = int(std::ceil(n / double(bestCols)));
        return grid(r, bestCols, rows, n, true);
    }
    }
    return {};
}

// k × k grid where the main tile spans (k-1) × (k-1) cells in the top-left corner and
// the small tiles take the right column (top to bottom) and then the bottom row
// (right to left, so the L stays closed). k grows with the number of streams:
// 3 → up to 5 small tiles, 4 → 7, 5 → 9 ...
QList<QRect> LayoutManager::cornerRects(int n) const
{
    const QRect r = rect();
    if (n <= 1)
        return grid(r, 1, 1, n);
    const int others = n - 1;
    int k = 3;
    while (2 * k - 1 < others)
        ++k;
    const double cw = (r.width() - kGap * (k - 1)) / double(k);
    const double ch = (r.height() - kGap * (k - 1)) / double(k);
    auto cell = [&](int col, int row, int spanC = 1, int spanR = 1) {
        const int x = qRound(r.x() + col * (cw + kGap));
        const int y = qRound(r.y() + row * (ch + kGap));
        const int x2 = qRound(r.x() + (col + spanC) * (cw + kGap) - kGap);
        const int y2 = qRound(r.y() + (row + spanR) * (ch + kGap) - kGap);
        return QRect(x, y, x2 - x, y2 - y);
    };
    QList<QRect> out;
    // bottom row still empty: let the main tile use the full height
    out << cell(0, 0, k - 1, others <= k ? k : k - 1);
    for (int i = 0; i < others; ++i) {
        if (i < k)
            out << cell(k - 1, i);              // right column incl. the corner
        else
            out << cell(k - 2 - (i - k), k - 1); // bottom row, right to left
    }
    return out;
}

void LayoutManager::relayout()
{
    m_emptySlots.clear();
    if (m_focused && m_tiles.contains(m_focused)) {
        for (StreamTile *t : std::as_const(m_tiles)) {
            if (t == m_focused) {
                t->setSuspended(false);
                t->setGeometry(rect());
                t->show();
                t->raise();
            } else {
                t->hide(); // temporarily hidden, keeps playing
            }
        }
        update();
        return;
    }

    const int cap = capacity();
    const int visible = cap > 0 ? qMin<int>(cap, m_tiles.size()) : m_tiles.size();
    const QList<QRect> rects = computeRects(visible);
    for (int i = 0; i < m_tiles.size(); ++i) {
        StreamTile *t = m_tiles.at(i);
        if (i < rects.size()) {
            t->setSuspended(false);
            t->setGeometry(rects.at(i));
            t->show();
        } else {
            t->hide();
            t->setSuspended(true); // does not fit into this layout: stop to save bandwidth
        }
    }
    if (cap > 0 && m_tiles.size() < cap) {
        const QList<QRect> all = computeRects(cap);
        m_emptySlots = all.mid(m_tiles.size());
    }
    update();
}

void LayoutManager::paintEvent(QPaintEvent *e)
{
    QWidget::paintEvent(e);
    if (m_emptySlots.isEmpty() && !m_tiles.isEmpty())
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QPen pen(QColor(120, 120, 140), 1.5, Qt::DashLine);
    p.setPen(pen);
    const QString text = QStringLiteral("Пустой слот\nдвойной клик — добавить канал");
    if (m_tiles.isEmpty() && m_emptySlots.isEmpty()) {
        p.drawText(rect(), Qt::AlignCenter,
                   QStringLiteral("Нет трансляций\nдвойной клик или «Добавить» на панели инструментов"));
        return;
    }
    for (const QRect &r : std::as_const(m_emptySlots)) {
        p.drawRoundedRect(QRectF(r).adjusted(2, 2, -2, -2), 6, 6);
        p.drawText(r, Qt::AlignCenter, text);
    }
}

void LayoutManager::mouseDoubleClickEvent(QMouseEvent *e)
{
    for (const QRect &r : std::as_const(m_emptySlots))
        if (r.contains(e->position().toPoint())) {
            emit emptySlotActivated();
            return;
        }
    if (m_tiles.isEmpty())
        emit emptySlotActivated();
}
