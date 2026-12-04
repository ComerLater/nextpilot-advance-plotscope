#pragma once

// 对位 VSCode `base/parts/storage/common/storage.ts:77 IStorage`（AbstractStorageService 的后端抽象）。
// 基准 AbstractStorageService 的所有 get/store/remove 都不自己操作存储，而是转发给
// `getStorage(scope)` 返回的 IStorage；本仓把这一层骨架补齐，便于以后接多后端（文件 / 内存 / 远程）。
//
// 当前实现范围：仅 FileStorage（见 fileStorage.h/.cpp），基于本地 JSON 文件。
// 基准的异步语义（Promise/set/delete/flush 返回 Promise）在 C++ 同步承载下改为直接返回；
// onDidChangeStorage 用 Qt signal 承载（对位基准 Event<IStorageChangeEvent>）。

#include "platform/storage/common/storage.h"

#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QString>

namespace nextpilot::plotscope::storage {

// 对位基准 IStorageChangeEvent（storage.ts:57）。
struct StorageChangeEvent
{
    QString key;
    bool external = false;
};

// 对位基准 IStorage（base/parts/storage/common/storage.ts:77）。
// 基准方法 init/get/getBoolean/getNumber/getObject/set/delete/flush/optimize/close 均在这里对位；
// items/size 以 QJsonObject 承载（基准 Map<string,string>）。
class IStorage : public QObject
{
    Q_OBJECT
public:
    explicit IStorage(QObject *parent = nullptr) : QObject(parent) {}
    ~IStorage() override = default;

    // 对位基准 onDidChangeStorage。
    Q_SIGNAL void didChangeStorage(const StorageChangeEvent &event);

    // 对位基准 items / size。
    virtual QJsonObject items() const = 0;
    virtual int size() const = 0;

    // 对位基准 init()：初始化后端（本仓文件后端 = 加载 JSON）。
    virtual void init() = 0;

    virtual QString get(const QString &key, const QString &fallback = QString()) const = 0;
    virtual bool getBoolean(const QString &key, bool fallback) const = 0;
    virtual double getNumber(const QString &key, double fallback) const = 0;
    virtual QJsonObject getObject(const QString &key, const QJsonObject &fallback = QJsonObject{}) const = 0;

    virtual void set(const QString &key, const QJsonValue &value, bool external = false) = 0;
    virtual void remove(const QString &key, bool external = false) = 0;

    virtual void flush(int delay = 0) = 0;
    virtual void optimize() = 0;
    virtual void close() = 0;
};

} // namespace nextpilot::plotscope::storage
