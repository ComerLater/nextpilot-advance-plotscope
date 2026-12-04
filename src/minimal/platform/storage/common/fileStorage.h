#pragma once

// 对位基准具体存储后端：AbstractStorageService 子类的 getStorage(scope) 返回 IStorage，
// 本仓当前唯一后端是基于本地 JSON 文件的 FileStorage。
// 基准对应物：InMemoryStorageService / RemoteStorageService 内部持有的 Storage + StorageDatabase；
// 本仓以单类承载"文件数据库 + Storage"两层，属 C++ 单进程承载（见 storageBackend.h 注释）。

#include "platform/storage/common/storageBackend.h"

#include <QDir>
#include <QJsonObject>
#include <QString>

namespace nextpilot::plotscope::storage {

// 对位基准 IStorage：本地 JSON 文件后端。每个 scope 一个文件（application.json / workspace.json）。
class FileStorage : public IStorage
{
    Q_OBJECT
public:
    explicit FileStorage(const QString &filePath, QObject *parent = nullptr);

    QJsonObject items() const override;
    int size() const override;
    void init() override;

    QString get(const QString &key, const QString &fallback = QString()) const override;
    bool getBoolean(const QString &key, bool fallback) const override;
    double getNumber(const QString &key, double fallback) const override;
    QJsonObject getObject(const QString &key, const QJsonObject &fallback = QJsonObject{}) const override;

    void set(const QString &key, const QJsonValue &value, bool external = false) override;
    void remove(const QString &key, bool external = false) override;

    void flush(int delay = 0) override;
    void optimize() override;
    void close() override;

    // 该存储文件本次启动前是否不存在（对位基准 isNew）。
    bool isNew() const { return m_isNew; }

private:
    QJsonObject load(bool *missing) const;

    QString m_filePath;
    QJsonObject m_data;
    bool m_isNew = true;
};

} // namespace nextpilot::plotscope::storage
