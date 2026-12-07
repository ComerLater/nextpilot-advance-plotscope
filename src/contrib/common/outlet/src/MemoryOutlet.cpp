#include "MemoryOutlet.h"

namespace nextpilot::plotscope::byteio {

qint64 MemoryOutlet::write(const char *buf, qint64 size)
{
    if (m_closed || size <= 0 || buf == nullptr)
        return 0;
    m_data.append(buf, static_cast<int>(size));
    return size;
}

} // namespace nextpilot::plotscope::byteio
