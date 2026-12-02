#pragma once

// 对位 VSCode `src/vs/platform/instantiation/common/extensions.ts`：
// `registerSingleton(id, ctor)` 只把 descriptor 放进全局表；真正实例化发生在
// `Workbench.startup()` → `initServices()` 遍历 `getSingletonServiceDescriptors()` 之后。

#include "../include/IInstantiationService.h"

#include <QString>
#include <QVector>

#include <functional>
#include <memory>

namespace nextpilot::plotscope::instantiation {

struct SingletonServiceDescriptor
{
    // 对位基准 `[ServiceIdentifier, SyncDescriptor]`：表里存"怎么 set"，不存擦除后的字符串键。
    std::function<void(ServiceCollection &)> insert;
};

void registerSingletonService(const QString &id, const QString &typeTag, std::shared_ptr<const IDescriptor> descriptor);

const QVector<SingletonServiceDescriptor> &getSingletonServiceDescriptors();

template <class T> void registerSingleton(const ServiceIdentifier<T> &id, const SyncDescriptor<T> &descriptor)
{
    registerSingletonService(id.name(), id.typeTag(), std::make_shared<SyncDescriptor<T>>(descriptor));
}

} // namespace nextpilot::plotscope::instantiation
