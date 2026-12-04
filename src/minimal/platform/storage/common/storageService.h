#pragma once

// 对位 VSCode `platform/storage/common/storage.ts` 的 `IStorageService` + `AbstractStorageService`：
// 本类是基于本地文件系统的具体实现（基准对应物为 InMemoryStorageService / RemoteStorageService 等，
// 无裸 StorageService 名）；接口定义在 storage.h，本类名是 C++ 实现承载名。
#include "platform/storage/common/storage.h"

namespace nextpilot::plotscope::storage {

class StorageService final : public IStorageService
{
public:
    explicit StorageService(const QString &userDataDir);
    QString get(const QString &key, StorageScope scope, const QString &fallback = QString()) const override;
    bool getBoolean(const QString &key, StorageScope scope, bool fallback) const override;
    double getNumber(const QString &key, StorageScope scope, double fallback) const override;
    QJsonObject getObject(const QString &key, StorageScope scope,
                          const QJsonObject &fallback = QJsonObject{}) const override;
    void store(const QString &key, const QJsonValue &value, StorageScope scope) override;
    void remove(const QString &key, StorageScope scope) override;
    void flush() override;
    bool isNew(StorageScope scope) const override;

private:
    QString filePath(StorageScope scope) const;
    QJsonObject load(StorageScope scope, bool *missing) const;
    QString m_stateDir;
    QJsonObject m_data[2];
    bool m_isNew[2] = {true, true};
};

} // namespace nextpilot::plotscope::storage
