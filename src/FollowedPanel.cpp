#include "FollowedPanel.h"

#include "AppSettings.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QHash>
#include <QHBoxLayout>
#include <QScrollBar>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QSettings>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace {
enum Role {
    RoleLogin = Qt::UserRole + 1,
    RoleName,
    RoleGame,
    RoleViewers,
    RoleLive,
    RoleAvatar,
    RoleNew,
};
}

// ---------------------------------------------------------------- avatar loader (memory cache)
class ImageLoader : public QObject
{
    Q_OBJECT
public:
    explicit ImageLoader(QObject *parent) : QObject(parent) { m_nam = new QNetworkAccessManager(this); }

    void setProxy(const QNetworkProxy &p) { m_nam->setProxy(p); }

    // Returns the (round) avatar if it is already loaded, otherwise starts loading it.
    QPixmap get(const QString &url, qreal dpr)
    {
        if (url.isEmpty())
            return {};
        auto it = m_cache.constFind(url);
        if (it != m_cache.constEnd())
            return *it;
        if (m_pending.contains(url) || m_failed.contains(url))
            return {};
        if (!QUrl(url).scheme().startsWith(QLatin1String("http")))
            return {};
        m_pending.insert(url);
        QNetworkRequest req{QUrl(url)};
        req.setTransferTimeout(15000);
        req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
        QNetworkReply *r = m_nam->get(req);
        connect(r, &QNetworkReply::finished, this, [this, r, url, dpr] {
            r->deleteLater();
            m_pending.remove(url);
            QImage img;
            if (r->error() == QNetworkReply::NoError && img.loadFromData(r->readAll())) {
                if (m_cache.size() > 600)
                    m_cache.clear(); // simple bound; avatars are tiny and reload lazily
                m_cache.insert(url, makeRound(img, dpr));
                emit loaded();
            } else {
                m_failed.insert(url);
            }
        });
        return {};
    }

    void forgetFailures() { m_failed.clear(); }

signals:
    void loaded();

private:
    static QPixmap makeRound(const QImage &src, qreal dpr)
    {
        const int px = qRound(36 * dpr);
        QPixmap out(px, px);
        out.fill(Qt::transparent);
        QPainter p(&out);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        QPainterPath path;
        path.addEllipse(QRectF(0, 0, px, px));
        p.setClipPath(path);
        p.drawImage(QRect(0, 0, px, px), src.scaled(px, px, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
        p.end();
        out.setDevicePixelRatio(dpr);
        return out;
    }

    QNetworkAccessManager *m_nam = nullptr;
    QHash<QString, QPixmap> m_cache;
    QSet<QString> m_pending;
    QSet<QString> m_failed;
};

// ---------------------------------------------------------------- row painting
class FollowDelegate : public QStyledItemDelegate
{
public:
    FollowDelegate(ImageLoader *images, QObject *parent) : QStyledItemDelegate(parent), m_images(images) {}

    QSize sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &idx) const override
    {
        if (!idx.parent().isValid())
            return QStyledItemDelegate::sizeHint(opt, idx);
        return QSize(opt.rect.width(), 44);
    }

    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override
    {
        if (!idx.parent().isValid()) {
            QStyledItemDelegate::paint(p, opt, idx);
            return;
        }
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const bool live = idx.data(RoleLive).toBool();
        if (opt.state & QStyle::State_Selected)
            p->fillRect(opt.rect, opt.palette.highlight());
        else if (opt.state & QStyle::State_MouseOver)
            p->fillRect(opt.rect, QColor(255, 255, 255, 18));
        if (!live)
            p->setOpacity(0.6);

        const QRect r = opt.rect.adjusted(6, 4, -6, -4);
        const QRect av(r.left(), r.top() + (r.height() - 36) / 2, 36, 36);
        const qreal dpr = p->device()->devicePixelRatioF();
        const QPixmap pm = m_images->get(idx.data(RoleAvatar).toString(), dpr);
        if (!pm.isNull()) {
            p->drawPixmap(av, pm);
        } else {
            p->setPen(Qt::NoPen);
            p->setBrush(QColor(0x3a, 0x3a, 0x40));
            p->drawEllipse(av);
            p->setPen(QColor(0xcc, 0xcc, 0xd2));
            QFont f = opt.font;
            f.setBold(true);
            p->setFont(f);
            p->drawText(av, Qt::AlignCenter, idx.data(RoleName).toString().left(1).toUpper());
        }
        if (live) { // live dot on the avatar
            p->setPen(QPen(QColor(0x18, 0x18, 0x1b), 2));
            p->setBrush(QColor(0xeb, 0x04, 0x00));
            p->drawEllipse(QRect(av.right() - 9, av.bottom() - 9, 11, 11));
        }

        const bool sel = opt.state & QStyle::State_Selected;
        const QColor fg = sel ? opt.palette.highlightedText().color() : opt.palette.text().color();
        const QColor dim = sel ? fg : QColor(0x9a, 0x9a, 0xa5);

        int right = r.right();
        if (live) {
            const QString v = TwitchFollows::formatViewers(idx.data(RoleViewers).toInt());
            QFont f = opt.font;
            const int w = QFontMetrics(f).horizontalAdvance(v);
            p->setFont(f);
            p->setPen(sel ? fg : QColor(0xff, 0x7a, 0x7a));
            p->drawText(QRect(right - w, r.top(), w, r.height() / 2), Qt::AlignRight | Qt::AlignVCenter, v);
            right -= w + 8;
        }
        const int textLeft = av.right() + 10;
        QFont nameFont = opt.font;
        nameFont.setBold(live);
        const QFontMetrics nfm(nameFont);
        const QString name = idx.data(RoleName).toString();
        QString shown = nfm.elidedText(name, Qt::ElideRight, qMax(10, right - textLeft));
        p->setFont(nameFont);
        p->setPen(fg);
        const QRect nameRect(textLeft, r.top(), qMax(10, right - textLeft), r.height() / 2);
        p->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter, shown);
        if (idx.data(RoleNew).toBool()) {
            const int nw = nfm.horizontalAdvance(shown) + 6;
            QFont tf = opt.font;
            tf.setPointSizeF(opt.font.pointSizeF() * 0.8);
            tf.setBold(true);
            p->setFont(tf);
            p->setPen(QColor(0x3c, 0xd0, 0x6a));
            p->drawText(QRect(textLeft + nw, r.top(), 40, r.height() / 2), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("NEW"));
        }
        QFont sub = opt.font;
        sub.setPointSizeF(opt.font.pointSizeF() * 0.9);
        p->setFont(sub);
        p->setPen(dim);
        const QString game = live ? idx.data(RoleGame).toString() : QString();
        p->drawText(QRect(textLeft, r.top() + r.height() / 2, r.right() - textLeft, r.height() / 2),
                    Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(sub).elidedText(game, Qt::ElideRight, r.right() - textLeft));
        p->restore();
    }

private:
    ImageLoader *m_images;
};

// ---------------------------------------------------------------- panel
FollowedPanel::FollowedPanel(const AppSettings *settings, QWidget *parent) : QWidget(parent), m_settings(settings)
{
    setObjectName(QStringLiteral("FollowedPanel"));
    m_fetcher = new FollowsFetcher(this);
    m_images = new ImageLoader(this);
    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, [this] {
        if (isVisible() && hasAccess())
            refresh();
    });
    connect(m_fetcher, &FollowsFetcher::finished, this, &FollowedPanel::onFetched);

    QSettings s;
    m_liveExpanded = s.value(QStringLiteral("follows/liveExpanded"), true).toBool();
    m_offlineExpanded = s.value(QStringLiteral("follows/offlineExpanded"), true).toBool();

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 4, 4, 4);
    lay->setSpacing(4);

    auto *row = new QHBoxLayout;
    row->setSpacing(3);
    m_filter = new QLineEdit(this);
    m_filter->setClearButtonEnabled(true);
    m_filter->setPlaceholderText(tr("Filter by name or game…"));
    row->addWidget(m_filter, 1);
    m_addBtn = new QToolButton(this);
    m_addBtn->setText(QStringLiteral("+"));
    m_addBtn->setToolTip(tr("Add the selected channel to the layout (or double-click it)"));
    row->addWidget(m_addBtn);
    m_refreshBtn = new QToolButton(this);
    m_refreshBtn->setText(QStringLiteral("⟳"));
    m_refreshBtn->setToolTip(tr("Refresh the followed list"));
    row->addWidget(m_refreshBtn);
    lay->addLayout(row);

    m_message = new QLabel(this);
    m_message->setWordWrap(true);
    m_message->setTextFormat(Qt::RichText);
    m_message->setOpenExternalLinks(false);
    m_message->hide();
    lay->addWidget(m_message);

    m_tree = new QTreeWidget(this);
    m_tree->setHeaderHidden(true);
    m_tree->setColumnCount(1);
    m_tree->setIndentation(0);
    m_tree->setRootIsDecorated(true);
    m_tree->setMouseTracking(true);
    m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tree->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_tree->setItemDelegate(new FollowDelegate(m_images, m_tree));
    m_tree->setFrameShape(QFrame::NoFrame);
    lay->addWidget(m_tree, 1);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("FollowedStatus"));
    m_status->setWordWrap(true);
    m_status->setStyleSheet(QStringLiteral("color: #8c8c96; font-size: 8pt;"));
    lay->addWidget(m_status);

    connect(m_images, &ImageLoader::loaded, m_tree->viewport(), qOverload<>(&QWidget::update));
    connect(m_filter, &QLineEdit::textChanged, this, [this] { rebuild(); });
    connect(m_refreshBtn, &QToolButton::clicked, this, [this] {
        m_images->forgetFailures();
        refresh();
    });
    connect(m_addBtn, &QToolButton::clicked, this, [this] {
        const QString l = currentLogin();
        if (!l.isEmpty())
            emit addChannelRequested(l);
    });
    connect(m_message, &QLabel::linkActivated, this, [this](const QString &) { emit openSettingsRequested(); });
    connect(m_tree, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *it, int) {
        const QString l = it->data(0, RoleLogin).toString();
        if (!l.isEmpty())
            emit addChannelRequested(l);
    });
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *it, int) {
        const QString l = it->data(0, RoleLogin).toString();
        if (!l.isEmpty())
            emit addChannelRequested(l);
    });
    connect(m_tree, &QTreeWidget::customContextMenuRequested, this, &FollowedPanel::showContextMenu);
    connect(m_tree, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem *it) {
        if (!m_rebuilding && it->data(0, RoleLogin).isNull() && m_filter->text().isEmpty()) {
            (it->data(0, RoleLive).toBool() ? m_liveExpanded : m_offlineExpanded) = true;
            QSettings().setValue(QStringLiteral("follows/liveExpanded"), m_liveExpanded);
            QSettings().setValue(QStringLiteral("follows/offlineExpanded"), m_offlineExpanded);
        }
    });
    connect(m_tree, &QTreeWidget::itemCollapsed, this, [this](QTreeWidgetItem *it) {
        if (!m_rebuilding && it->data(0, RoleLogin).isNull() && m_filter->text().isEmpty()) {
            (it->data(0, RoleLive).toBool() ? m_liveExpanded : m_offlineExpanded) = false;
            QSettings().setValue(QStringLiteral("follows/liveExpanded"), m_liveExpanded);
            QSettings().setValue(QStringLiteral("follows/offlineExpanded"), m_offlineExpanded);
        }
    });

    settingsChanged();
}

bool FollowedPanel::hasAccess() const
{
    return !m_settings->twitchToken.isEmpty() || !qEnvironmentVariableIsEmpty("TMV_FOLLOWS_FIXTURE");
}

void FollowedPanel::settingsChanged()
{
    updateTimer();
    if (!hasAccess()) {
        m_fetcher->cancel();
        m_all.clear();
        m_prevLive.clear();
        m_newLive.clear();
        m_loaded = false;
        m_lastError.clear();
        rebuild();
        showMessage(tr("<b>Sign in to see the channels you follow.</b><br>Open <a href=\"settings\">Settings → Twitch account</a> and paste your auth-token."));
        m_status->clear();
        m_refreshBtn->setEnabled(false);
        m_addBtn->setEnabled(false);
        m_filter->setEnabled(false);
        emit liveCountChanged(0);
        return;
    }
    m_refreshBtn->setEnabled(true);
    m_addBtn->setEnabled(true);
    m_filter->setEnabled(true);
    m_message->hide();
    m_loaded = false; // the account may have changed: reload
    m_all.clear();
    rebuild();
    m_prevLive.clear();
    m_newLive.clear();
    if (isVisible())
        refresh();
}

void FollowedPanel::updateTimer()
{
    const int minutes = m_settings->followsRefreshMinutes;
    if (minutes <= 0)
        m_timer->stop();
    else
        m_timer->start(minutes * 60 * 1000);
}

void FollowedPanel::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    if (hasAccess() && !m_fetcher->isBusy()
        && (!m_loaded || !m_updated.isValid() || m_updated.secsTo(QDateTime::currentDateTime()) > 60))
        refresh();
}

void FollowedPanel::refresh()
{
    if (!hasAccess() || m_fetcher->isBusy())
        return;
    const QNetworkProxy proxy = m_settings->proxy.toNetworkProxy();
    m_fetcher->setProxy(proxy);
    m_images->setProxy(proxy);
    m_refreshBtn->setEnabled(false);
    m_status->setText(tr("Loading…"));
    m_fetcher->fetch(m_settings->twitchToken);
}

void FollowedPanel::showMessage(const QString &html)
{
    m_message->setText(html);
    m_message->setVisible(!html.isEmpty());
}

void FollowedPanel::onFetched(const FollowsResult &r)
{
    m_refreshBtn->setEnabled(hasAccess());
    if (r.error != FollowsError::None) {
        m_lastError = TwitchFollows::errorText(r.error);
        const bool settingsLink = r.error == FollowsError::Unauthorized;
        showMessage(QStringLiteral("<span style='color:#e66'>%1</span>").arg(m_lastError.toHtmlEscaped())
                    + (settingsLink ? tr(" <a href=\"settings\">Open settings</a>") : QString()));
        m_status->setText(m_updated.isValid() ? tr("Last updated %1 (the list may be outdated)").arg(m_updated.time().toString(QStringLiteral("HH:mm")))
                                              : QString());
        emit logMessage(tr("Followed list: %1 (%2)").arg(m_lastError, r.detail.isEmpty() ? QStringLiteral("-") : r.detail));
        return;
    }
    m_lastError.clear();
    m_message->hide();
    m_liveOnly = r.liveOnly;
    m_all = r.channels;
    m_updated = QDateTime::currentDateTime();

    QSet<QString> live;
    for (const FollowedChannel &c : std::as_const(m_all))
        if (c.live)
            live.insert(c.login);
    QStringList wentLive;
    m_newLive.clear();
    if (m_loaded) {
        for (const FollowedChannel &c : std::as_const(m_all))
            if (c.live && !m_prevLive.contains(c.login)) {
                m_newLive.insert(c.login);
                wentLive << c.displayName;
            }
    }
    m_prevLive = live;
    m_loaded = true;
    rebuild();
    emit liveCountChanged(int(live.size()));
    if (!wentLive.isEmpty())
        emit channelsWentLive(wentLive);
}

void FollowedPanel::rebuild()
{
    if (m_all.isEmpty() && !m_loaded) { // nothing to show yet (no account / first load)
        m_tree->clear();
        return;
    }
    const QString filter = m_filter->text().trimmed();
    const QString keepLogin = currentLogin();
    const int scroll = m_tree->verticalScrollBar()->value();

    QList<FollowedChannel> live, off;
    for (const FollowedChannel &c : std::as_const(m_all)) {
        if (!filter.isEmpty() && !c.displayName.contains(filter, Qt::CaseInsensitive)
            && !c.login.contains(filter, Qt::CaseInsensitive) && !c.game.contains(filter, Qt::CaseInsensitive))
            continue;
        (c.live ? live : off) << c;
    }
    TwitchFollows::sortLive(live);
    TwitchFollows::sortOffline(off);

    m_rebuilding = true;
    m_tree->setUpdatesEnabled(false);
    m_tree->clear();
    auto group = [this](const QString &title, bool isLive) {
        auto *g = new QTreeWidgetItem(m_tree);
        g->setText(0, title);
        g->setData(0, RoleLive, isLive);
        g->setFlags(Qt::ItemIsEnabled);
        QFont f = g->font(0);
        f.setBold(true);
        g->setFont(0, f);
        return g;
    };
    auto fill = [&](QTreeWidgetItem *g, const QList<FollowedChannel> &list) {
        QTreeWidgetItem *sel = nullptr;
        for (const FollowedChannel &c : list) {
            auto *it = new QTreeWidgetItem(g);
            it->setData(0, RoleLogin, c.login);
            it->setData(0, RoleName, c.displayName);
            it->setData(0, RoleGame, c.game);
            it->setData(0, RoleViewers, c.viewers);
            it->setData(0, RoleLive, c.live);
            it->setData(0, RoleAvatar, c.avatarUrl);
            it->setData(0, RoleNew, m_newLive.contains(c.login));
            QString tip = QStringLiteral("<b>%1</b>").arg(c.displayName.toHtmlEscaped());
            if (c.displayName.compare(c.login, Qt::CaseInsensitive) != 0)
                tip += QStringLiteral(" (%1)").arg(c.login.toHtmlEscaped());
            if (c.live) {
                if (!c.title.isEmpty())
                    tip += QStringLiteral("<br>%1").arg(c.title.toHtmlEscaped());
                tip += QStringLiteral("<br>%1%2").arg(c.game.isEmpty() ? QString() : c.game.toHtmlEscaped() + QStringLiteral(" · "),
                                                      tr("%n viewer(s)", nullptr, c.viewers));
            } else {
                tip += QStringLiteral("<br>") + tr("offline");
            }
            it->setToolTip(0, QStringLiteral("<div style='white-space:normal; max-width:360px'>%1</div>").arg(tip));
            if (c.login == keepLogin)
                sel = it;
        }
        return sel;
    };
    QTreeWidgetItem *selected = nullptr;
    const bool filtering = !filter.isEmpty();
    auto *lg = group(tr("Live — %1").arg(live.size()), true);
    selected = fill(lg, live);
    QTreeWidgetItem *og = nullptr;
    if (!m_liveOnly) {
        og = group(tr("Offline — %1").arg(off.size()), false);
        if (auto *s2 = fill(og, off))
            selected = s2;
    }
    lg->setExpanded(m_liveExpanded || filtering);
    if (og)
        og->setExpanded(m_offlineExpanded || filtering);
    if (selected)
        m_tree->setCurrentItem(selected);
    m_tree->setUpdatesEnabled(true);
    m_tree->verticalScrollBar()->setValue(scroll);
    m_rebuilding = false;

    if (m_all.isEmpty() && m_loaded && m_lastError.isEmpty())
        showMessage(tr("You do not follow any channels yet."));
    else if (m_lastError.isEmpty() && hasAccess())
        m_message->hide();

    if (m_updated.isValid()) {
        QString st = tr("Updated %1").arg(m_updated.time().toString(QStringLiteral("HH:mm")));
        if (m_liveOnly)
            st += tr(" · only live channels (Twitch limits the full list)");
        m_status->setText(st);
    }
}

QString FollowedPanel::currentLogin() const
{
    QTreeWidgetItem *it = m_tree->currentItem();
    return it ? it->data(0, RoleLogin).toString() : QString();
}

void FollowedPanel::showContextMenu(const QPoint &pos)
{
    QTreeWidgetItem *it = m_tree->itemAt(pos);
    if (!it || it->data(0, RoleLogin).isNull())
        return;
    const QString login = it->data(0, RoleLogin).toString();
    QMenu menu(this);
    QAction *add = menu.addAction(tr("Add to the layout"));
    QAction *open = menu.addAction(tr("Open on twitch.tv"));
    QAction *copy = menu.addAction(tr("Copy channel name"));
    QAction *a = menu.exec(m_tree->viewport()->mapToGlobal(pos));
    if (a == add)
        emit addChannelRequested(login);
    else if (a == open)
        QDesktopServices::openUrl(QUrl(TwitchFollows::channelUrl(login)));
    else if (a == copy)
        QApplication::clipboard()->setText(login);
}

#include "FollowedPanel.moc"
