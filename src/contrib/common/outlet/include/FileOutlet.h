#pragma once

#include "Outlet.h"

class QFile;

namespace nextpilot::plotscope::byteio {

// 文件出口：按块写，常驻内存只有调用方给的缓冲。
// 录制用 append=true 续写（一次会话一个分片），导出用 append=false 覆盖。
class FileOutlet final : public IOutlet
{
public:
    explicit FileOutlet(const QString &path, bool append = true);
    ~FileOutlet() override;

    bool valid() const { return m_valid; }
    QString error() const { return m_error; }

    qint64 write(const char *buf, qint64 size) override;
    bool flush() override;
    void close() override;
    QString target() const override { return m_path; }

private:
    QString m_path;
    QString m_error;
    bool m_valid = false;
    QFile *m_file = nullptr;
};

} // namespace nextpilot::plotscope::byteio
