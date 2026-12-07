#pragma once

#include "Outlet.h"

namespace nextpilot::plotscope::byteio {

// 内存出口：给测试与"结果就在内存里"的场景用（协议回环校验、录制小片段）。
class MemoryOutlet final : public IOutlet
{
public:
    MemoryOutlet() = default;

    qint64 write(const char *buf, qint64 size) override;
    bool flush() override { return true; }
    void close() override { m_closed = true; }
    QString target() const override { return QStringLiteral("memory"); }

    const QByteArray &data() const { return m_data; }
    bool closed() const { return m_closed; }

private:
    QByteArray m_data;
    bool m_closed = false;
};

} // namespace nextpilot::plotscope::byteio
