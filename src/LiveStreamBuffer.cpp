#include "LiveStreamBuffer.h"

#include <QMutexLocker>
#include <QDebug>
#include <cstring>

namespace {
constexpr qint64 kKeepBehind = 24 * 1024 * 1024;  // history kept for backward seeks
constexpr int kReadTimeoutMs = 30000;             // stalled stream -> EOF
}

LiveStreamBuffer::LiveStreamBuffer(QObject *parent) : QIODevice(parent)
{
    QIODevice::open(QIODevice::ReadOnly | QIODevice::Unbuffered);
}

LiveStreamBuffer::~LiveStreamBuffer()
{
    finish();
}

void LiveStreamBuffer::append(const QByteArray &data)
{
    if (data.isEmpty())
        return;
    {
        QMutexLocker lock(&m_mutex);
        if (m_finished)
            return;
        m_chunks.push_back(data);
        m_total += data.size();
        trimLocked();
    }
    m_cond.wakeAll();
}

void LiveStreamBuffer::finish()
{
    {
        QMutexLocker lock(&m_mutex);
        m_finished = true;
    }
    m_cond.wakeAll();
}

void LiveStreamBuffer::close()
{
    finish();
    QIODevice::close();
}

qint64 LiveStreamBuffer::totalReceived() const
{
    QMutexLocker lock(&m_mutex);
    return m_total;
}

void LiveStreamBuffer::trimLocked()
{
    // Drop whole chunks that are far behind the reader.
    while (!m_chunks.empty()) {
        const qint64 firstEnd = m_base + m_chunks.front().size();
        if (m_readPos - firstEnd < kKeepBehind)
            break;
        m_base = firstEnd;
        m_chunks.pop_front();
    }
}

bool LiveStreamBuffer::atEnd() const
{
    QMutexLocker lock(&m_mutex);
    // Called by FFmpeg's read callback before every read: block until there is
    // data, so a temporarily empty pipe is not mistaken for the end of the stream.
    while (!m_finished && m_readPos >= m_total) {
        if (!m_cond.wait(&m_mutex, kReadTimeoutMs))
            return true;
    }
    return m_readPos >= m_total;
}

qint64 LiveStreamBuffer::bytesAvailable() const
{
    QMutexLocker lock(&m_mutex);
    return qMax<qint64>(0, m_total - m_readPos);
}

qint64 LiveStreamBuffer::size() const
{
    return -1; // unknown: it is a live stream
}

bool LiveStreamBuffer::seek(qint64 pos)
{
    QMutexLocker lock(&m_mutex);
    if (qEnvironmentVariableIsSet("TMV_DEBUG_BUFFER"))
        qInfo("LiveStreamBuffer::seek %lld (read %lld, base %lld, total %lld)", pos, m_readPos, m_base, m_total);
    if (pos < m_base)
        return false; // already discarded
    // Forward seeks: wait for the data to arrive (FFmpeg uses them to skip boxes).
    while (!m_finished && pos > m_total) {
        if (!m_cond.wait(&m_mutex, kReadTimeoutMs))
            return false;
    }
    if (pos > m_total)
        return false;
    m_readPos = pos;
    lock.unlock();
    QIODevice::seek(pos);
    return true;
}

qint64 LiveStreamBuffer::readData(char *data, qint64 maxlen)
{
    QMutexLocker lock(&m_mutex);
    while (!m_finished && m_readPos >= m_total) {
        if (!m_cond.wait(&m_mutex, kReadTimeoutMs))
            return -1;
    }
    if (m_readPos >= m_total)
        return 0; // finished
    if (m_readPos < m_base)
        m_readPos = m_base;

    qint64 copied = 0;
    qint64 chunkStart = m_base;
    for (const QByteArray &chunk : m_chunks) {
        const qint64 chunkEnd = chunkStart + chunk.size();
        if (m_readPos < chunkEnd && copied < maxlen) {
            const qint64 off = m_readPos - chunkStart;
            const qint64 n = qMin<qint64>(chunk.size() - off, maxlen - copied);
            std::memcpy(data + copied, chunk.constData() + off, size_t(n));
            copied += n;
            m_readPos += n;
        }
        if (copied >= maxlen)
            break;
        chunkStart = chunkEnd;
    }
    trimLocked();
    return copied;
}
