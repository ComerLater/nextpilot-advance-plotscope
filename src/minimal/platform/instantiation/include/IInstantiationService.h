#pragma once

// VSCode `IInstantiationService` / `ServiceCollection` / `SyncDescriptor` 的 C++ 对位。
//
// 语义：
//   - `ServiceCollection` 只声明“这个标识对应实例还是描述符”，不拥有实例。
//   - `createInstance(descriptor)` 按描述符造一个新实例；调用方负责生命周期。
//   - `createChild(collection)` 建子作用域：先查子项，未命中再查父项；子项覆盖父项。
//     descriptor 在 child 构造期立即实例化，实例归 child，析构时经 `destroyRaw` 释放。
//   - `invokeFunction(fn)` 只把类型化 `ServicesAccessor` 交给回调，不暴露字符串 locator。
//   - `accessor()` 借用宿主生命周期；不得保存到超出 InstantiationService 的作用域。

#include "ServiceIdentifier.h"

#include <QHash>
#include <QString>

#include <functional>
#include <memory>
#include <utility>

namespace nextpilot::plotscope::instantiation {

class ServicesAccessor;
class InstantiationService;

class IDescriptor
{
public:
    virtual ~IDescriptor() = default;
    virtual void *createRaw(const ServicesAccessor &accessor) const = 0;
    // 与 createRaw 对称：容器释放 descriptor 造出的实例时按真实类型 delete。
    virtual void destroyRaw(void *instance) const = 0;
    virtual bool supportsDelayedInstantiation() const = 0;
    virtual QString typeTag() const = 0;
};

template <class T> class SyncDescriptor final : public IDescriptor
{
public:
    // 对位基准 `new SyncDescriptor(Ctor, args)`：构造期只存工厂，实例化时由容器把
    // `ServicesAccessor` 交给工厂（服务依赖经 accessor 取，不在构造参数里逐个传）。
    using Factory = std::function<T *(const ServicesAccessor &)>;

    // 对位基准 `new SyncDescriptor(ctor, args, supportsDelayedInstantiation)`：默认 Eager。
    explicit SyncDescriptor(Factory factory, bool supportsDelayedInstantiation = false)
        : m_factory(std::move(factory)), m_supportsDelayedInstantiation(supportsDelayedInstantiation)
    {
    }

    // 无依赖工厂（注册表/贡献这类不取服务的类型）。
    explicit SyncDescriptor(std::function<T *()> factory, bool supportsDelayedInstantiation = false)
        : m_factory([f = std::move(factory)](const ServicesAccessor &) { return f ? f() : nullptr; }),
          m_supportsDelayedInstantiation(supportsDelayedInstantiation)
    {
    }

    T *create(const ServicesAccessor &accessor) const { return m_factory ? m_factory(accessor) : nullptr; }
    void *createRaw(const ServicesAccessor &accessor) const override { return create(accessor); }
    void destroyRaw(void *instance) const override { delete static_cast<T *>(instance); }
    QString typeTag() const override { return ServiceTypeTag<T>::value(); }
    bool supportsDelayedInstantiation() const override { return m_supportsDelayedInstantiation; }

private:
    Factory m_factory;
    bool m_supportsDelayedInstantiation = false;
};

class ServiceCollection
{
public:
    // 对位基准 `_entries: Map<ServiceIdentifier, T | SyncDescriptor>`：一格存实例或描述符。
    struct Entry
    {
        void *instance = nullptr;
        std::shared_ptr<const IDescriptor> descriptor;
        QString typeTag;

        bool isDescriptor() const { return descriptor != nullptr; }
    };

    ServiceCollection() = default;
    // 对位基准 `constructor(...entries)`：先把条目灌进新集合。
    explicit ServiceCollection(const ServiceCollection &other) : m_entries(other.m_entries) {}

    template <class T> void set(const ServiceIdentifier<T> &id, T *instance)
    {
        Entry e;
        e.instance = instance;
        e.typeTag = id.typeTag();
        m_entries.insert(id.name(), e);
    }

    template <class T> void set(const ServiceIdentifier<T> &id, const SyncDescriptor<T> &descriptor)
    {
        Entry e;
        e.descriptor = std::make_shared<SyncDescriptor<T>>(descriptor);
        e.typeTag = id.typeTag();
        m_entries.insert(id.name(), e);
    }

    // descriptor 已擦除类型的入口：外部表（`registerSingleton`）逐条灌入时用。
    template <class T> void set(const ServiceIdentifier<T> &id, std::shared_ptr<const IDescriptor> descriptor)
    {
        Entry e;
        e.descriptor = std::move(descriptor);
        e.typeTag = id.typeTag();
        m_entries.insert(id.name(), e);
    }

    template <class T> bool has(const ServiceIdentifier<T> &id) const { return m_entries.contains(id.name()); }

    // 对位基准 `get<T>(id)`：命中的格（实例或描述符），未命中为 nullptr。
    template <class T> Entry *get(const ServiceIdentifier<T> &id)
    {
        return const_cast<Entry *>(static_cast<const ServiceCollection &>(*this).get(id));
    }
    template <class T> const Entry *get(const ServiceIdentifier<T> &id) const
    {
        auto it = m_entries.constFind(id.name());
        return it == m_entries.cend() ? nullptr : &it.value();
    }

    ServiceCollection clone() const { return ServiceCollection(*this); }

private:
    // 对位基准同文件内 `this._services._entries` 的直接访问：格读写只在本模块内。
    friend class InstantiationService;

    QHash<QString, Entry> m_entries;
};

class ServicesAccessor;

class IDescriptor
{
public:
    virtual ~IDescriptor() = default;
    virtual void *createRaw(const ServicesAccessor &accessor) const = 0;
    // 与 createRaw 对称：容器释放 descriptor 造出的实例时按真实类型 delete。
    virtual void destroyRaw(void *instance) const = 0;
    virtual bool supportsDelayedInstantiation() const = 0;
    virtual QString typeTag() const = 0;
};

template <class T> class SyncDescriptor final : public IDescriptor
{
public:
    // 对位基准 `new SyncDescriptor(Ctor, args)`：构造期只存工厂，实例化时由容器把
    // `ServicesAccessor` 交给工厂（服务依赖经 accessor 取，不在构造参数里逐个传）。
    using Factory = std::function<T *(const ServicesAccessor &)>;

    // 对位基准 `new SyncDescriptor(ctor, args, supportsDelayedInstantiation)`：默认 Eager。
    explicit SyncDescriptor(Factory factory, bool supportsDelayedInstantiation = false)
        : m_factory(std::move(factory)), m_supportsDelayedInstantiation(supportsDelayedInstantiation)
    {
    }

    // 无依赖工厂（注册表/贡献这类不取服务的类型）。
    explicit SyncDescriptor(std::function<T *()> factory, bool supportsDelayedInstantiation = false)
        : m_factory([f = std::move(factory)](const ServicesAccessor &) { return f ? f() : nullptr; }),
          m_supportsDelayedInstantiation(supportsDelayedInstantiation)
    {
    }

    T *create(const ServicesAccessor &accessor) const { return m_factory ? m_factory(accessor) : nullptr; }
    void *createRaw(const ServicesAccessor &accessor) const override { return create(accessor); }
    void destroyRaw(void *instance) const override { delete static_cast<T *>(instance); }
    QString typeTag() const override { return ServiceTypeTag<T>::value(); }
    bool supportsDelayedInstantiation() const override { return m_supportsDelayedInstantiation; }

private:
    Factory m_factory;
    bool m_supportsDelayedInstantiation = false;
};

class ServiceCollection
{
public:
    struct Entry
    {
        void *instance = nullptr;
        std::shared_ptr<const IDescriptor> descriptor;
        QString typeTag;

        bool isDescriptor() const { return descriptor != nullptr; }
    };

    template <class T> void set(const ServiceIdentifier<T> &id, T *instance)
    {
        Entry e;
        e.instance = instance;
        e.typeTag = id.typeTag();
        m_entries.insert(id.name(), e);
    }

    template <class T> void set(const ServiceIdentifier<T> &id, const SyncDescriptor<T> &descriptor)
    {
        Entry e;
        e.descriptor = std::make_shared<SyncDescriptor<T>>(descriptor);
        e.typeTag = id.typeTag();
        m_entries.insert(id.name(), e);
    }

    // 对位基准 `ServiceCollection.set(id, instanceOrDescriptor)` 的 descriptor 分支：
    // 外部表（`registerSingleton`）逐条灌入时用，键取 `id.name()`。
    template <class T> void set(const ServiceIdentifier<T> &id, std::shared_ptr<const IDescriptor> descriptor)
    {
        Entry e;
        e.descriptor = std::move(descriptor);
        e.typeTag = id.typeTag();
        m_entries.insert(id.name(), e);
    }

    template <class T> bool has(const ServiceIdentifier<T> &id) const { return m_entries.contains(id.name()); }

    const Entry *find(const QString &id) const
    {
        auto it = m_entries.constFind(id);
        return it == m_entries.cend() ? nullptr : &it.value();
    }

    const QHash<QString, Entry> &entries() const { return m_entries; }
    int size() const { return m_entries.size(); }
    bool isEmpty() const { return m_entries.isEmpty(); }
    void clear() { m_entries.clear(); }

private:
    QHash<QString, Entry> m_entries;
};

class ServicesAccessor
{
public:
    using Lookup = std::function<void *(const QString &, const QString &)>;

    explicit ServicesAccessor(Lookup lookup = {}) : m_lookup(std::move(lookup)) {}

    template <class T> T *get(const ServiceIdentifier<T> &id) const
    {
        return m_lookup ? static_cast<T *>(m_lookup(id.name(), id.typeTag())) : nullptr;
    }

private:
    Lookup m_lookup;
};

class IInstantiationService
{
public:
    virtual ~IInstantiationService() = default;

    virtual ServicesAccessor accessor() const = 0;
    virtual void *createInstanceRaw(const IDescriptor &descriptor) = 0;
    virtual std::unique_ptr<IInstantiationService> createChild(const ServiceCollection &services) = 0;

    template <class T> T *createInstance(const SyncDescriptor<T> &descriptor)
    {
        return static_cast<T *>(createInstanceRaw(descriptor));
    }

    template <class Fn> auto invokeFunction(Fn &&fn) -> decltype(fn(std::declval<ServicesAccessor &>()))
    {
        ServicesAccessor a = accessor();
        return fn(a);
    }
};

// 容器自身也是服务（基准 `serviceCollection.set(IInstantiationService, this)`）。
inline constexpr ServiceIdentifier<IInstantiationService> kInstantiationServiceId{"instantiation.service"};

} // namespace nextpilot::plotscope::instantiation
