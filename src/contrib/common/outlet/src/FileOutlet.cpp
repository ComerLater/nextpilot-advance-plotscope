#include "FileOutlet.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace nextpilot::plotscope::byteio {

FileOutlet::FileOutlet(const QString &path, bool append) : m_path(path)
{
    const QFileInfo fi(path);
    const QDir dir = fi.absoluteDir();
    if (!dir.exists() && !dir.mkpath(QStringLiteral(".")))
    {
        m_error = QStringLiteral("无法创建目录: %1").arg(dir.absolutePath());
        return;
    }
    m_file = new QFile(path);
    const QIODevice::OpenMode mode = append ? (QIODevice::WriteOnly | QIODevice::Append) : QIODevice::WriteOnly;
    if (!m_file->open(mode))
    {
        m_error = QStringLiteral("无法写入: %1").arg(path);
        delete m_file;
        m_file = nullptr;
        return;
    }
    m_valid = true;
}

FileOutlet::~FileOutlet() { close(); }

qint64 FileOutlet::write(const char *buf, qint64 size)
{
    if (!m_file || size <= 0)
        return 0;
    const qint64 n = m_file->write(buf, size);
    return n < 0 ? -1 : n;
}

bool FileOutlet::flush() { return m_file ? m_file->flush() : false; }

void FileOutlet::close()
{
    if (!m_file)
        return;
    m_file->flush();
    m_file->close();
    delete m_file;
    m_file = nullptr;
    m_valid = false;
}

} // namespace nextpilot::plotscope::byteio
