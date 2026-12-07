#include "StreamInlet.h"

#include <cstring>
#include <utility>

namespace nextpilot::plotscope::byteio {

StreamInlet::StreamInlet(QString origin, qint64 maxBufferedBytes)
    : m_origin(std::move(origin)), m_maxBuffered(maxBufferedBytes > 0 ? maxBufferedBytes : qint64(8) * 1024 * 1024)
{
}

void StreamInlet::push(const QByteArray &data) { push(data.constData(), data.size()); }

void StreamInlet::push(const char *data, qint64 size)
{
    if (m_closed || size <= 0 || data == nullptr)
        return;
    m_total += size;
    if (m_paused)
    {
        m_dropped += size;
        return;
    }
    // 先把已消费的前缀丢掉，避免缓冲无限增长（抄一次尾部的未读部分）。
    if (m_readPos > 0)
    {
        m_buffer.remove(0, static_cast<int>(m_readPos));
        m_readPos = 0;
    }
    m_buffer.append(data, static_cast<int>(size));
    m_pending += size;
    if (m_pending > m_maxBuffered)
        dropOldest(m_pending - m_maxBuffered);
}

qint64 StreamInlet::read(char *buf, qint64 maxBytes)
{
    if (maxBytes <= 0 || m_pending == 0 || buf == nullptr)
        return 0;
    const qint64 n = qMin(m_pending, maxBytes);
    std::memcpy(buf, m_buffer.constData() + m_readPos, static_cast<size_t>(n));
    m_readPos += n;
    m_pending -= n;
    if (m_pending == 0)
    {
        m_buffer.clear();
        m_readPos = 0;
    }
    return n;
}

void StreamInlet::closeInlet() { m_closed = true; }

void StreamInlet::dropOldest(qint64 bytes)
{
    const qint64 drop = qMin(bytes, m_pending);
    if (drop <= 0)
        return;
    m_readPos += drop;
    m_pending -= drop;
    m_dropped += drop;
}

} // namespace nextpilot::plotscope::byteio
