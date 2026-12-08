#pragma once
#include <QImage>
#include <QVideoFrame>
#include <QWidget>

class QVideoSink;

// Video output that needs neither OpenGL nor Vulkan: frames from a QVideoSink are
// converted to QImage on the CPU and painted with QPainter. Used by the fully static
// Linux build (a static musl binary cannot dlopen the system GL driver) and can be
// forced on any build with TMV_SOFTWARE_VIDEO=1.
class SoftwareVideoWidget : public QWidget
{
    Q_OBJECT
public:
    explicit SoftwareVideoWidget(QWidget *parent = nullptr);
    QVideoSink *videoSink() const { return m_sink; }
    void clear();

    // true when this build/run should use SoftwareVideoWidget instead of QVideoWidget
    static bool preferred();

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    void onFrame(const QVideoFrame &frame);

    QVideoSink *m_sink;
    QVideoFrame m_frame;
    QImage m_image;
    bool m_dirty = false;
};
