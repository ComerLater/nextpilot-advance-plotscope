#pragma once

// 对位 VSCode base/common/lifecycle.ts：Disposable 家族（工作台基础设施）。
// C++ 承载：TS 的 IDisposable/toDisposable/DisposableStore 用 std::function + 容器实现，
// 无 Qt 依赖，headless 可用；方法名与语义对位基准。

#include <functional>
#include <memory>
#include <type_traits>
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

} // namespace nextpilot::plotscope::base
