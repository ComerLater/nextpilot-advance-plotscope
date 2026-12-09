#pragma once

// 对位 VSCode base/common/lifecycle.ts:714 AsyncReferenceCollection<T> 与
// Promise<T> 的两条终态路径。C++ 无语言级 Promise，这里用"借条 + 两个事件"承载：
//   - acquire() 立刻返回 IReference，object() 未解析时为 nullptr；
//   - onDidResolve 只发一次，携带真正的 object；
//   - onDidReject 只发一次，携带失败/取消原因；
//   - dispose() 未解析=取消等待（发 reject），已解析=归还引用（引用计数减一）。
//
// 借条接口只有一个 IReference<T>（lifecycle.h），同步 ReferenceCollection 与异步
// AsyncReferenceCollection 共用它——对位基准两处 acquire() 都返回 IReference<T>
// （lifecycle.ts:690/723），差异只在 T 是否为 Promise。事件化是 C++ 承载 Promise
// 的语言差异，已在对齐文档登记。

#include "base/common/event.h"
#include "base/common/lifecycle.h"

#include <QString>

#include <memory>
#include <string>
#include <utility>

namespace nextpilot::plotscope::base {

// 每个 key 一份的延迟值：持有对象所有权 + 两个终态事件。
// 对位 ReferenceCollection<Promise<T>> 中的 Promise 格。
template <typename T> class Deferred final
{
public:
    void resolve(std::shared_ptr<T> object)
    {
        if (m_settled)
            return;
        m_settled = true;
        m_object = std::move(object);
        m_resolved.fire(AsyncResolvedEvent<T>{m_object.get()});
    }

    void reject(const QString &reason)
    {
        if (m_settled)
            return;
        m_settled = true;
        // Promise 保留 rejection 值：晚到的 .then(_, onRejected) 也要拿到原始原因，
        // 不能被占位符替换（对位 Promise 的 rejected 状态携带 reason）。
        m_reason = reason;
        m_rejected.fire(reason);
    }

    bool isSettled() const { return m_settled; }
    T *object() const { return m_object.get(); }
    // 所有权转移：已 resolve 时取回对象（调用方接管共享引用），Deferred 壳仍保持 settled。
    // 供"Deferred 事件携带裸指针、包装层需要共享接管"的桥接场景（textModelResolverService）。
    std::shared_ptr<T> takeObject()
    {
        return std::move(m_object);
    }
    // 已 settle 且为 reject 时返回原始原因；resolve 或未 settle 时为空。
    QString rejectionReason() const { return m_settled && !m_object ? m_reason : QString(); }

    foundation::Event<AsyncResolvedEvent<T>> onDidResolve() const { return m_resolved.event(); }
    foundation::Event<QString> onDidReject() const { return m_rejected.event(); }

private:
    std::shared_ptr<T> m_object;
    QString m_reason;
    bool m_settled = false;
    foundation::Emitter<AsyncResolvedEvent<T>> m_resolved;
    foundation::Emitter<QString> m_rejected;
};

// 异步借条：对位基准 AsyncReferenceCollection.acquire() 在 await 成功后返回的
// IReference<T>。持有一份同步 ReferenceCollection 引用；转发 Deferred 的两个终态
// 事件，失败时自动归还引用（对位基准 acquire 的 catch 分支）。
template <typename T> class AsyncReference final : public IReference<T>
{
public:
    using ResolveListener = typename foundation::EventType<AsyncResolvedEvent<T>>::Listener;
    using RejectListener = typename foundation::EventType<QString>::Listener;

    explicit AsyncReference(std::unique_ptr<IReference<Deferred<T>>> ref) : m_ref(std::move(ref))
    {
        if (!m_ref || !m_ref->object())
            return;
        Deferred<T> &deferred = *m_ref->object();
        m_resolveSub = deferred.onDidResolve()([this](const AsyncResolvedEvent<T> &e) { acceptResolved(e); });
        m_rejectSub = deferred.onDidReject()([this](const QString &reason) { acceptRejected(reason); });
        // 对位已 settled 的 Promise 上 .then()：晚订阅也立即拿到结果。
        if (deferred.isSettled())
        {
            if (T *object = deferred.object())
                acceptResolved(AsyncResolvedEvent<T>{object});
            else
                acceptRejected(deferred.rejectionReason()); // 保留原始原因，不用占位符
        }
    }

    AsyncReference(const AsyncReference &) = delete;
    AsyncReference &operator=(const AsyncReference &) = delete;

    T *object() override { return m_object; }

    foundation::Event<AsyncResolvedEvent<T>> onDidResolve() const override
    {
        return [this](ResolveListener listener) -> std::unique_ptr<base::IDisposable> {
            auto sub = m_resolved.event()(listener);
            if (m_settled && m_object)
                listener(AsyncResolvedEvent<T>{m_object});
            return sub;
        };
    }

    foundation::Event<QString> onDidReject() const override
    {
        return [this](RejectListener listener) -> std::unique_ptr<base::IDisposable> {
            auto sub = m_rejected.event()(listener);
            if (m_settled && !m_object)
                listener(m_reason);
            return sub;
        };
    }

    void dispose() override
    {
        if (m_disposed)
            return;
        if (!m_settled)
        {
            m_settled = true;
            m_reason = QStringLiteral("cancelled");
            m_rejected.fire(m_reason);
        }
        m_disposed = true;
        release();
    }

private:
    void acceptResolved(const AsyncResolvedEvent<T> &e)
    {
        if (m_settled || m_disposed)
            return;
        m_settled = true;
        m_object = e.object;
        m_resolved.fire(e); // 保留引用，直到调用方 dispose
    }

    void acceptRejected(const QString &reason)
    {
        if (m_settled || m_disposed)
            return;
        m_settled = true;
        m_reason = reason;
        m_rejected.fire(reason);
        m_disposed = true;
        release();
    }

    void release()
    {
        m_resolveSub.reset();
        m_rejectSub.reset();
        m_ref.reset();
    }

    std::unique_ptr<IReference<Deferred<T>>> m_ref;
    std::unique_ptr<IDisposable> m_resolveSub;
    std::unique_ptr<IDisposable> m_rejectSub;
    foundation::Emitter<AsyncResolvedEvent<T>> m_resolved;
    foundation::Emitter<QString> m_rejected;
    T *m_object = nullptr;
    QString m_reason;
    bool m_settled = false;
    bool m_disposed = false;
};

// 对位基准 AsyncReferenceCollection<T>（lifecycle.ts:719）：构造包装一个
// ReferenceCollection<Promise<T>>，acquire 取引用、await 成功后返回 IReference<T>，
// reject 时归还引用。C++ 承载：Promise<T> → Deferred<T>；组合而非继承（基准是
// `constructor(private referenceCollection)`），不引入 destroyReferencedObject 空实现。
template <typename T> class AsyncReferenceCollection
{
public:
    explicit AsyncReferenceCollection(ReferenceCollection<Deferred<T>> &collection) : m_collection(collection) {}

    std::unique_ptr<IReference<T>> acquire(const std::string &key)
    {
        auto ref = m_collection.acquire(key);
        return std::make_unique<AsyncReference<T>>(std::move(ref));
    }

private:
    ReferenceCollection<Deferred<T>> &m_collection;
};

} // namespace nextpilot::plotscope::base
