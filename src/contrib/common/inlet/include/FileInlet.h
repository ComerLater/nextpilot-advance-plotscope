#pragma once

#include "Inlet.h"

class QFile;

namespace nextpilot::plotscope::byteio {

// 文件入口：拉取语义，一次只驻留一个读缓冲（最坏情况 = read 的块大小）。
// 回放同一条路：.ulg / 录制出来的 .bin 都用它重新喂解析器。
class FileInlet final : public IInlet
{
public:
    // 打开失败时 valid() 为 false，error() 给出原因。
    explicit FileInlet(const QString &path);
    ~FileInlet() override;

    bool valid() const { return m_valid; }
    QString error() const { return m_error; }

    qint64 read(char *buf, qint64 maxBytes) override;
    bool atEnd() const override;
    qint64 totalBytes() const override { return m_total; }
    QString origin() const override { return m_path; }

private:
    QString m_path;
    QString m_error;
    qint64 m_total = 0;
    bool m_valid = false;
    QFile *m_file = nullptr;
};

} // namespace nextpilot::plotscope::byteio
