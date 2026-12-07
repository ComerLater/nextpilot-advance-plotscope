#pragma once

#include "Inlet.h"

namespace nextpilot::plotscope::byteio {

// 内存入口：给测试与"已有一段字节"的场景用（例如回放缓存的小片段、单测构造的样本）。
// 语义与 FileInlet 一致：拉取、读空即 atEnd()。
class MemoryInlet final : public IInlet
{
public:
    explicit MemoryInlet(QByteArray data, QString origin = QString());

    qint64 read(char *buf, qint64 maxBytes) override;
    bool atEnd() const override { return m_pos >= m_data.size(); }
    qint64 totalBytes() const override { return m_data.size(); }
    QString origin() const override { return m_origin; }

private:
    QByteArray m_data;
    QString m_origin;
    qint64 m_pos = 0;
};

} // namespace nextpilot::plotscope::byteio
