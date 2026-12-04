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
        if (disposable)
            m_disposables.emplace_back(disposable);
        return disposable;
    }

    template <typename T, typename = std::enable_if_t<std::is_base_of_v<IDisposable, std::decay_t<T>>>>
    std::shared_ptr<T> add(std::shared_ptr<T> disposable)
    {
        if (disposable)
            m_disposables.emplace_back(disposable);
        return disposable;
    }

    void dispose() override
    {
        // 对位基准 clear()：先清空容器再逐个释放，避免重入。
        auto disposables = std::move(m_disposables);
        m_disposables.clear();
        for (auto &d : disposables)
            if (d)
                d->dispose();
    }

    void clear() { dispose(); }
    bool isDisposed() const { return m_disposables.empty(); }

private:
    std::vector<std::shared_ptr<IDisposable>> m_disposables;
};

// 对位基准 lifecycle.ts:565 MutableDisposable：持有可替换的单个 IDisposable。
template <typename T> class MutableDisposable final : public IDisposable
{
public:
    MutableDisposable() = default;
    MutableDisposable(const MutableDisposable &) = delete;
    MutableDisposable &operator=(const MutableDisposable &) = delete;

    void set(std::shared_ptr<T> value)
    {
        if (m_value)
            m_value->dispose();
        m_value = std::move(value);
    }

    T *value() const { return m_value.get(); }

    void clear()
    {
        if (m_value)
            m_value->dispose();
        m_value.reset();
    }

    void dispose() override { clear(); }

private:
    std::shared_ptr<T> m_value;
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
