#pragma once

// 测试用最小 IStorageService：只承载内存键值（生产路径由 platform/storage 的
// StorageService 提供；headless 单测通过它满足契约并验证读写语义）。

#include "platform/storage/common/storage.h"

#include <QHash>
#include <QJsonObject>
#include <QJsonValue>

namespace nextpilot::plotscope::testing {

class TestStorageService final : public storage::IStorageService
{
public:
    QString get(const QString &key, storage::StorageScope, const QString &fallback = QString()) const override
    {
        return values.contains(key) ? values.value(key).toString() : fallback;
    }
    bool getBoolean(const QString &key, storage::StorageScope, bool fallback) const override
    {
        return values.contains(key) ? values.value(key).toBool() : fallback;
    }
    double getNumber(const QString &key, storage::StorageScope, double fallback) const override
    {
        return values.contains(key) ? values.value(key).toDouble() : fallback;
    }
    QJsonObject getObject(const QString &key, storage::StorageScope,
                          const QJsonObject &fallback = QJsonObject{}) const override
    {
        return values.contains(key) ? values.value(key).toObject() : fallback;
    }
    void store(const QString &key, const QJsonValue &value, storage::StorageScope) override
    {
        values.insert(key, value);
    }
    void remove(const QString &key, storage::StorageScope) override { values.remove(key); }
    void flush() override {}
    bool isNew(storage::StorageScope) const override { return values.isEmpty(); }

    QHash<QString, QJsonValue> values;
};

} // namespace nextpilot::plotscope::testing
