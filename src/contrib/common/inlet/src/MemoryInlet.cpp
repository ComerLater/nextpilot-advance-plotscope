#include "MemoryInlet.h"

#include <cstring>
#include <utility>

namespace nextpilot::plotscope::byteio {

MemoryInlet::MemoryInlet(QByteArray data, QString origin) : m_data(std::move(data)), m_origin(std::move(origin)) {}

qint64 MemoryInlet::read(char *buf, qint64 maxBytes)
{
    if (maxBytes <= 0 || m_pos >= m_data.size())
        return 0;
    const qint64 remain = m_data.size() - m_pos;
    const qint64 n = qMin(remain, maxBytes);
    std::memcpy(buf, m_data.constData() + m_pos, static_cast<size_t>(n));
    m_pos += n;
    return n;
}

} // namespace nextpilot::plotscope::byteio
