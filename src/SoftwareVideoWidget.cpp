#include "SoftwareVideoWidget.h"

#include <QPainter>
#include <QPaintEvent>
#include <QVideoSink>

SoftwareVideoWidget::SoftwareVideoWidget(QWidget *parent)
    : QWidget(parent), m_sink(new QVideoSink(this))
{
    setAttribute(Qt::WA_OpaquePaintEvent);
    setAutoFillBackground(false);
    connect(m_sink, &QVideoSink::videoFrameChanged, this, &SoftwareVideoWidget::onFrame);
}

bool SoftwareVideoWidget::preferred()
{
    const QByteArray env = qgetenv("TMV_SOFTWARE_VIDEO");
    if (!env.isEmpty())
        return env != "0";
#ifdef TMV_SOFTWARE_VIDEO_DEFAULT
    return true;
#else
    return false;
#endif
}

void SoftwareVideoWidget::clear()
{
    m_frame = QVideoFrame();
    m_image = QImage();
    update();
}

void SoftwareVideoWidget::onFrame(const QVideoFrame &frame)
{
    m_frame = frame;
    m_dirty = true;
    // Hidden tiles keep playing (audio); skip the expensive conversion for them.
    if (isVisible())
        update();
}

void SoftwareVideoWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    if (m_dirty) {
        m_dirty = false;
        if (m_frame.isValid())
            m_image = m_frame.toImage();
    }
    if (m_image.isNull()) {
        p.fillRect(rect(), Qt::black);
        return;
    }
    const QSize target = m_image.size().scaled(size(), Qt::KeepAspectRatio);
    const QRect r(QPoint((width() - target.width()) / 2, (height() - target.height()) / 2), target);
    // Black bars around the picture.
    if (r.top() > 0) {
        p.fillRect(QRect(0, 0, width(), r.top()), Qt::black);
        p.fillRect(QRect(0, r.bottom() + 1, width(), height() - r.bottom() - 1), Qt::black);
    }
    if (r.left() > 0) {
        p.fillRect(QRect(0, 0, r.left(), height()), Qt::black);
        p.fillRect(QRect(r.right() + 1, 0, width() - r.right() - 1, height()), Qt::black);
    }
    // Bilinear scaling only when downscaling a lot; plain sampling is much cheaper.
    p.setRenderHint(QPainter::SmoothPixmapTransform, target.width() < m_image.width() * 3 / 4);
    p.drawImage(r, m_image);
}
