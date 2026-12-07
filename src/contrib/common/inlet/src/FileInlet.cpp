#include "FileInlet.h"

#include <QFile>
#include <QFileInfo>

namespace nextpilot::plotscope::byteio {

FileInlet::FileInlet(const QString &path) : m_path(path)
{
    const QFileInfo fi(path);
    if (!fi.exists() || !fi.isFile())
    {
        m_error = QStringLiteral("文件不存在: %1").arg(path);
        return;
    }
    m_file = new QFile(path);
    if (!m_file->open(QIODevice::ReadOnly))
    {
        m_error = QStringLiteral("无法打开: %1").arg(path);
        delete m_file;
        m_file = nullptr;
        return;
    }
    m_total = fi.size();
    m_valid = true;
}

FileInlet::~FileInlet() { delete m_file; }

qint64 FileInlet::read(char *buf, qint64 maxBytes)
{
    if (!m_file || maxBytes <= 0)
        return 0;
    const qint64 n = m_file->read(buf, maxBytes);
    return n < 0 ? -1 : n;
}

bool FileInlet::atEnd() const { return !m_file || m_file->atEnd(); }

} // namespace nextpilot::plotscope::byteio
