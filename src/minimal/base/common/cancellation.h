#pragma once

// 对位 VSCode base/common/cancellation.ts：CancellationToken / CancellationTokenSource。
// C++ 承载：Event<void> 用零参数特化 Emitter<void> 承载；None/Cancelled 用函数局部
// static 单例（对位基准 Object.freeze 的共享不可变对象）；无 Qt 依赖，headless 可用。
// 方法/成员名逐字对齐基准：isCancellationRequested / onCancellationRequested /
// throwIfCanceled / cancel / dispose / token / parent 联动。

#include "base/common/event.h"
#include "base/common/errors.h"
#include "base/common/lifecycle.h"

#include <memory>

namespace nextpilot::plotscope::foundation {

// 对位基准 CancellationToken 接口（cancellation.ts:10）。
// onCancellationRequested 只 fire 一次；取消后注册的监听也应被通知一次（Cancelled 语义）。
class CancellationToken
{
public:
    virtual ~CancellationToken() = default;
    virtual bool isCancellationRequested() const = 0;
    virtual Event<void> onCancellationRequested() const = 0;
};

// 对位基准 MutableToken：可被 cancel 的 token，内部 Emitter 只 fire 一次。
class MutableToken final : public CancellationToken
{
public:
    bool isCancellationRequested() const override { return m_cancelled; }

    Event<void> onCancellationRequested() const override
    {
        return [this](std::function<void()> listener) -> std::unique_ptr<base::IDisposable> {
            // 已取消：对位基准 shortcutEvent——立即（同步）通知一次。
            if (m_cancelled)
            {
                listener();
                return base::toDisposable([] {});
            }
            return m_emitter.event()(std::move(listener));
        };
    }

    void cancel()
    {
        if (m_cancelled)
            return;
        m_cancelled = true;
        m_emitter.fire();
    }

    void dispose() { m_emitter.dispose(); }

private:
    Emitter<void> m_emitter;
    bool m_cancelled = false;
};

// 对位基准 CancellationToken.None / CancellationToken.Cancelled：共享单例。
class NoneToken final : public CancellationToken
{
public:
    bool isCancellationRequested() const override { return false; }
    Event<void> onCancellationRequested() const override { return eventNoneVoid(); }
};

class CancelledToken final : public CancellationToken
{
public:
    bool isCancellationRequested() const override { return true; }
    Event<void> onCancellationRequested() const override
    {
        return [](std::function<void()> listener) -> std::unique_ptr<base::IDisposable> {
            listener();
            return base::toDisposable([] {});
        };
    }
};

// 对位基准 namespace CancellationToken 的静态成员（用函数返回引用，C++ 无 namespace 属性）。
inline CancellationToken &cancellationTokenNone()
{
    static NoneToken instance;
    return instance;
}
inline CancellationToken &cancellationTokenCancelled()
{
    static CancelledToken instance;
    return instance;
}

// 对位基准 CancellationToken.throwIfCanceled。
inline void throwIfCanceled(const CancellationToken &token)
{
    if (token.isCancellationRequested())
        throw CancellationError();
}

// 对位基准 CancellationTokenSource（cancellation.ts:160）。
// parent 联动：parent 取消 → 本 source 取消；token 惰性创建；dispose(cancel) 可选先取消。
class CancellationTokenSource final
{
public:
    explicit CancellationTokenSource(const CancellationToken *parent = nullptr)
    {
        if (parent)
            m_parentListener = parent->onCancellationRequested()([this]() { cancel(); });
    }
    ~CancellationTokenSource() { dispose(false); }
    CancellationTokenSource(const CancellationTokenSource &) = delete;
    CancellationTokenSource &operator=(const CancellationTokenSource &) = delete;

    // 对位基准 get token()：lazy，首次访问才创建 MutableToken。
    CancellationToken &token()
    {
        if (!m_token)
            m_token = std::make_shared<MutableToken>();
        return *m_token;
    }

    // 对位基准 cancel()：未取过 token 时用 Cancelled 单例；已取则 cancel MutableToken。
    void cancel()
    {
        if (!m_token)
            m_token = std::make_shared<MutableToken>();
        if (auto mutableToken = std::dynamic_pointer_cast<MutableToken>(m_token))
            mutableToken->cancel();
        // 若 m_token 是 Cancelled 单例则已取消，无需动作。
    }

    // 对位基准 dispose(cancel=false)：可选先取消；解绑 parent；释放 token。
    void dispose(bool cancel = false)
    {
        if (cancel)
            this->cancel();
        if (m_parentListener)
        {
            m_parentListener->dispose();
            m_parentListener.reset();
        }
        if (auto mutableToken = std::dynamic_pointer_cast<MutableToken>(m_token))
            mutableToken->dispose();
        m_token.reset();
    }

private:
    std::shared_ptr<CancellationToken> m_token;
    std::unique_ptr<base::IDisposable> m_parentListener;
};

} // namespace nextpilot::plotscope::foundation
