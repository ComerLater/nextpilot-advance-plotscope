#pragma once

// 对位 VSCode base/common/lifecycle.ts：Disposable 家族（工作台基础设施）。
// C++ 承载：TS 的 IDisposable/toDisposable/DisposableStore 用 std::function + 容器实现，
// 无 Qt 依赖，headless 可用；方法名与语义对位基准。

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace nextpilot::plotscope::base {

// 对位基准 lifecycle.ts:312 IDisposable。
class IDisposable
{
public:
    virtual ~IDisposable() = default;
    // 撤销本次注册；幂等（二次调用无效果）。
    virtual void dispose() = 0;
};

// 对位基准 lifecycle.ts:405 toDisposable(fn)：把 lambda 包成 IDisposable。
class LambdaDisposable final : public IDisposable
{
public:
    explicit LambdaDisposable(std::function<void()> fn) : m_fn(std::move(fn)) {}
    void dispose() override
    {
        if (m_fn)
        {
            auto fn = std::move(m_fn);
            m_fn = nullptr;
            fn();
        }
    }

private:
    std::function<void()> m_fn;
};

inline std::unique_ptr<IDisposable> toDisposable(std::function<void()> fn)
{
    return std::make_unique<LambdaDisposable>(std::move(fn));
}

// 对位基准 lifecycle.ts:416 DisposableStore：持有并批量释放一组 IDisposable。
// C++ 持有 std::shared_ptr 以匹配基准"注册即移交所有权"语义（调用方 new 后交 store）。
class DisposableStore final : public IDisposable
{
public:
    DisposableStore() = default;
    DisposableStore(const DisposableStore &) = delete;
    DisposableStore &operator=(const DisposableStore &) = delete;

    template <typename T, typename = std::enable_if_t<std::is_base_of_v<IDisposable, std::decay_t<T>>>>
    T *add(T *disposable)
    {
        if (!disposable)
            return disposable;
        if (m_isDisposed)
        {
            // 对位基准 add()：已 dispose 时入参立即释放（避免泄漏）。
            disposable->dispose();
            return disposable;
        }
        m_disposables.emplace_back(disposable);
        return disposable;
    }

    template <typename T, typename = std::enable_if_t<std::is_base_of_v<IDisposable, std::decay_t<T>>>>
    std::shared_ptr<T> add(std::shared_ptr<T> disposable)
    {
        if (!disposable)
            return disposable;
        if (m_isDisposed)
        {
            disposable->dispose();
            return disposable;
        }
        m_disposables.emplace_back(disposable);
        return disposable;
    }

    // 对位基准 dispose()：幂等（_isDisposed 短路），标记后 clear 内容。
    void dispose() override
    {
        if (m_isDisposed)
            return;
        m_isDisposed = true;
        clear();
    }

    // 对位基准 clear()：只释放内容，不标记 disposed（可继续 add）。
    void clear()
    {
        auto disposables = std::move(m_disposables);
        m_disposables.clear();
        for (auto &d : disposables)
            if (d)
                d->dispose();
    }

    bool isDisposed() const { return m_isDisposed; }

private:
    std::vector<std::shared_ptr<IDisposable>> m_disposables;
    bool m_isDisposed = false;
};

// 对位基准 lifecycle.ts:565 MutableDisposable：持有可替换的单个 IDisposable。
template <typename T> class MutableDisposable final : public IDisposable
{
public:
    MutableDisposable() = default;
    MutableDisposable(const MutableDisposable &) = delete;
    MutableDisposable &operator=(const MutableDisposable &) = delete;

    // 对位基准 MutableDisposable.value setter：已 dispose 或与当前值相等时为 no-op。
    void set(std::shared_ptr<T> value)
    {
        if (m_isDisposed || value == m_value)
            return;
        if (m_value)
            m_value->dispose();
        m_value = std::move(value);
    }

    T *value() const { return m_isDisposed ? nullptr : m_value.get(); }

    void clear() { set(nullptr); }

    void dispose() override
    {
        if (m_isDisposed)
            return;
        m_isDisposed = true;
        if (m_value)
            m_value->dispose();
        m_value.reset();
    }

private:
    std::shared_ptr<T> m_value;
    bool m_isDisposed = false;
};

// 对位基准 lifecycle.ts:526 Disposable：register/dispose 成对，派生类经 register 托管。
class Disposable : public IDisposable
{
public:
    Disposable() = default;
    Disposable(const Disposable &) = delete;
    Disposable &operator=(const Disposable &) = delete;
    ~Disposable() override { dispose(); }

    template <typename T, typename = std::enable_if_t<std::is_base_of_v<IDisposable, std::decay_t<T>>>>
    T *registerDisposable(T *disposable)
    {
        return m_store.add(disposable);
    }

    void dispose() override { m_store.dispose(); }

private:
    DisposableStore m_store;
};

// 对位基准 lifecycle.ts:682 IReference<T> extends IDisposable：引用句柄。
// .object 指向被引用对象，dispose() 归还一次引用（幂等，由 ReferenceCollection 保证）。
// 与基准一致：调用方拿到 reference 后借 object，用完 dispose，不得直接持有对象所有权。
template <typename T> class IReference
{
public:
    virtual ~IReference() = default;
    virtual T &object() = 0;
    virtual const T &object() const = 0;
    virtual void dispose() = 0;
};

// 具体引用句柄：持 shared_ptr<State> 做一次归还，允许多份 reference 并存。
template <typename T> class Reference final : public IReference<T>
{
public:
    using ReleaseFn = std::function<void()>;
    Reference(T *object, ReleaseFn release) : m_object(object), m_release(std::move(release)) {}
    ~Reference() override
    {
        if (m_release)
            m_release();
    }
    Reference(const Reference &) = delete;
    Reference &operator=(const Reference &) = delete;

    T &object() override { return *m_object; }
    const T &object() const override { return *m_object; }
    void dispose() override
    {
        if (m_release)
        {
            auto fn = std::move(m_release);
            m_release = nullptr;
            fn();
        }
    }

private:
    T *m_object = nullptr;
    ReleaseFn m_release;
};

// 对位基准 lifecycle.ts:684 ReferenceCollection<T>：按 key 共享对象 + 引用计数。
// 逐字对齐 acquire 语义：references.get(key) → 无则 {counter:0, object:create()} →
// const {object} → dispose=createSingleCallFunction(--counter===0 ? destroy+delete) → counter++ →
// 返回 {object, dispose}。
//
// C++ 承载：整个集合状态装进 shared_ptr<State>（map + 两个虚钩子由派生类实现，钩子经 this
// 调用）。dispose 回调只持 weak_ptr<State> + key：State 已析构（collection 先死）则 no-op，
// 否则在 State 内完成 --counter / destroy / erase，避免 this 悬空。dispose 幂等由 Reference
// 的 ReleaseFn move 语义保证（见上）。
template <typename T> class ReferenceCollection
{
public:
    ReferenceCollection() : m_state(std::make_shared<State>()) {}
    virtual ~ReferenceCollection() = default;
    ReferenceCollection(const ReferenceCollection &) = delete;
    ReferenceCollection &operator=(const ReferenceCollection &) = delete;

    std::unique_ptr<IReference<T>> acquire(const std::string &key)
    {
        auto it = m_state->references.find(key);
        if (it == m_state->references.end())
            it = m_state->references.emplace(key, std::make_shared<Entry>(createReferencedObject(key))).first;

        const std::shared_ptr<Entry> reference = it->second; // const {object, counter}
        T *object = reference->object.get();
        ++reference->counter; // 对位基准 reference.counter++（在构造 dispose 之后、返回之前）

        std::weak_ptr<State> weakState = m_state;
        auto release = [this, weakState, key, reference] {
            auto state = weakState.lock();
            if (!state)
                return; // collection 已析构：对象随 State 一起释放，无需再 destroy
            if (--reference->counter == 0)
            {
                destroyReferencedObject(key, *reference->object);
                auto cur = state->references.find(key);
                if (cur != state->references.end() && cur->second == reference)
                    state->references.erase(cur);
            }
        };
        return std::make_unique<Reference<T>>(object, std::move(release));
    }

protected:
    virtual std::shared_ptr<T> createReferencedObject(const std::string &key) = 0;
    virtual void destroyReferencedObject(const std::string &key, T &object) = 0;

private:
    struct Entry
    {
        explicit Entry(std::shared_ptr<T> obj) : object(std::move(obj)) {}
        std::shared_ptr<T> object;
        std::size_t counter = 0;
    };
    struct State
    {
        std::unordered_map<std::string, std::shared_ptr<Entry>> references;
    };
    std::shared_ptr<State> m_state;
};

} // namespace nextpilot::plotscope::base
