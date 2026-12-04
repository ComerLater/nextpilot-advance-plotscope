#include "platform/storage/common/fileStorage.h"

#include <QDebug>
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>

#include <cstdio>

namespace nextpilot::plotscope::storage {

FileStorage::FileStorage(const QString &filePath, QObject *parent) : IStorage(parent), m_filePath(filePath)
{
    if (m_filePath.isEmpty())
    {
        qWarning().noquote() << "[storage] userDataDir 为空，运行态存储不落盘（装配参数需排查）";
        return;
    }
    bool missing = false;
    m_data = load(&missing);
    m_isNew = missing;
}

QJsonObject FileStorage::load(bool *missing) const
{
    QFile file(m_filePath);
    if (!file.exists())
    {
        *missing = true;
        return QJsonObject{};
    }
    *missing = false;
    if (!file.open(QIODevice::ReadOnly))
        return QJsonObject{};
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    file.close();
    if (error.error != QJsonParseError::NoError || !doc.isObject())
    {
        // 损坏照常启动：读不出可用状态，等价于"本次没有历史存储"，isNew 也为真。
        std::fprintf(stderr, "[storage] %s 解析失败，按空存储处理\n", qPrintable(m_filePath));
        *missing = true;
        return QJsonObject{};
    }
    return doc.object();
}

QJsonObject FileStorage::items() const { return m_data; }

int FileStorage::size() const { return m_data.size(); }

void FileStorage::init()
{
    // 构造时已 load；init() 对位基准留作显式初始化钩子，幂等。
}

QString FileStorage::get(const QString &key, const QString &fallback) const
{
    const QJsonValue value = m_data.value(key);
    return value.isString() ? value.toString() : fallback;
}

bool FileStorage::getBoolean(const QString &key, bool fallback) const
{
    const QJsonValue value = m_data.value(key);
    return value.isBool() ? value.toBool() : fallback;
}

double FileStorage::getNumber(const QString &key, double fallback) const
{
    const QJsonValue value = m_data.value(key);
    return value.isDouble() ? value.toDouble() : fallback;
}

QJsonObject FileStorage::getObject(const QString &key, const QJsonObject &fallback) const
{
    const QJsonValue value = m_data.value(key);
    return value.isObject() ? value.toObject() : fallback;
}

void FileStorage::set(const QString &key, const QJsonValue &value, bool external)
{
    Q_UNUSED(external);
    m_data.insert(key, value);
    emit didChangeStorage(StorageChangeEvent{key, external});
}

void FileStorage::remove(const QString &key, bool external)
{
    Q_UNUSED(external);
    m_data.remove(key);
    emit didChangeStorage(StorageChangeEvent{key, external});
}

void FileStorage::flush(int delay)
{
    Q_UNUSED(delay);
    if (m_filePath.isEmpty())
        return; // 没有数据目录：只保留内存态（构造时已告警）。
    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly))
    {
        qWarning().noquote() << "[storage]" << m_filePath << "写入失败:" << file.errorString();
        return;
    }
    file.write(QJsonDocument(m_data).toJson(QJsonDocument::Indented));
    if (!file.commit())
        qWarning().noquote() << "[storage]" << m_filePath << "提交失败:" << file.errorString();
}

void FileStorage::optimize()
{
    // 对位基准 optimize：文件后端无需压缩（JSON 文件整存整取）。
}

void FileStorage::close() { flush(); }

} // namespace nextpilot::plotscope::storage
