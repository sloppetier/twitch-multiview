#pragma once
#include <QIODevice>
#include <QMutex>
#include <QWaitCondition>
#include <deque>

// Thread-safe in-memory pipe between streamlink's stdout and QMediaPlayer.
//
// Producer (GUI thread): append() / finish().
// Consumer (Qt Multimedia's demuxer thread): QIODevice::read()/seek()/atEnd().
//
// Why not a plain sequential device or streamlink's HTTP server?
// Twitch delivers many channels as fragmented MP4. Qt's FFmpeg backend always
// seeks to position 0 after opening a seekable-looking input; FFmpeg's MP4 demuxer
// then wants to re-read the first fragment, which fails on a pure pipe/HTTP stream
// ("partial file"). This device is random-access within a sliding window of
// recently received data, so those small backward seeks succeed and playback works
// for both MPEG-TS and fMP4 streams.
class LiveStreamBuffer : public QIODevice
{
    Q_OBJECT
public:
    explicit LiveStreamBuffer(QObject *parent = nullptr);
    ~LiveStreamBuffer() override;

    void append(const QByteArray &data); // producer
    void finish();                       // producer: no more data (wakes the reader)
    qint64 totalReceived() const;

    bool isSequential() const override { return false; }
    bool atEnd() const override;
    qint64 bytesAvailable() const override;
    qint64 size() const override;
    bool seek(qint64 pos) override;
    void close() override;

protected:
    qint64 readData(char *data, qint64 maxlen) override;
    qint64 writeData(const char *, qint64) override { return -1; }

private:
    void trimLocked();

    mutable QMutex m_mutex;
    mutable QWaitCondition m_cond;
    std::deque<QByteArray> m_chunks; // contiguous data starting at m_base
    qint64 m_base = 0;               // absolute offset of the first retained byte
    qint64 m_total = 0;              // absolute offset of the end of data
    qint64 m_readPos = 0;            // consumer position (absolute)
    bool m_finished = false;
};
