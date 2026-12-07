#pragma once

// 对位 VSCode base/common/event.ts：Event<T> / Emitter<T> 事件契约。
//
// 基准 Event<T> 是函数签名 `(listener, thisArgs?, disposables?) => IDisposable`；
// Emitter<T> 是生产者。C++ 承载：Event<T> 用 std::function 包装"注册监听返回 IDisposable"，
// Emitter<T> 内部持有 listener 表，fire() 逐个调用，返回句柄退订。
// 与 lifecycle.h 的 IDisposable/DisposableStore 同口径，无 Qt 依赖，headless 可用。
//
// 本文件原有的 Subscription（QMetaObject::Connection）保留，供既有 Qt signal 用户
// （PlotWorkspace 等）继续使用；新契约统一走 foundation::Event / foundation::Emitter。

#include "base/common/lifecycle.h"

#include <QMetaObject> // QMetaObject::Connection（既有 Subscription，保留）

#include <cstddef>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace nextpilot::plotscope::foundation {

// 既有：VSCode Event 模式的可撤销句柄（对标 vscode.Disposable）。
// 数据变更事件（onDidAddDocument 等）返回一个 Subscription；调用方用
// QObject::disconnect(subscription) 退订。
using Subscription = QMetaObject::Connection;

// 对位基准 event.ts:46 Event<T>。
// listener 签名 (const T&) -> void；注册返回 base::IDisposable，dispose 退订。
// 对位基准 'thisArgs?'：C++ 用 lambda 捕获代替，不额外提供 thisArgs 参数。
// 用 struct 包装以便对 void 偏特化（C++ 无 void 引用）。
template <typename T> struct EventType
{
    using Listener = std::function<void(const T &)>;
    using Fn = std::function<std::unique_ptr<base::IDisposable>(Listener)>;
};
template <typename T> using Event = typename EventType<T>::Fn;

template <> struct EventType<void>
{
    using Listener = std::function<void()>;
    using Fn = std::function<std::unique_ptr<base::IDisposable>(Listener)>;
};

// 对位基准 event.ts:1170 Emitter<T>：事件生产者。
// fire() 用快照遍历，支持回调中增删监听（对位基准 _deliveryQueue 快照语义）。
// shared_ptr<State> 让注册句柄在 Emitter 析构后 dispose 仍安全（对位基准 dispose 幂等）。
template <typename T> class Emitter final
{
public:
    using Listener = std::function<void(const T &)>;

    Emitter() = default;
    Emitter(const Emitter &) = delete;
    Emitter &operator=(const Emitter &) = delete;

    // 对位基准 Emitter.event：返回可注册的 Event<T>。
    Event<T> event() const
    {
        std::weak_ptr<State> weak = m_state;
        return [weak](Listener listener) -> std::unique_ptr<base::IDisposable> {
            auto state = weak.lock();
            if (!state)
                return base::toDisposable([] {});
            const std::size_t key = state->nextId++;
            state->listeners.emplace_back(key, std::move(listener));
            return base::toDisposable([weak, key] {
                if (auto s = weak.lock())
                {
                    auto &v = s->listeners;
                    for (auto it = v.begin(); it != v.end(); ++it)
                    {
                        if (it->first == key)
                        {
                            v.erase(it);
                            break;
                        }
                    }
                }
            });
        };
    }

    // 对位基准 Emitter.fire(event)：逐个通知。
    void fire(const T &value)
    {
        std::vector<Listener> snapshot;
        snapshot.reserve(m_state->listeners.size());
        for (const auto &entry : m_state->listeners)
            snapshot.push_back(entry.second);
        for (const auto &listener : snapshot)
            if (listener)
                listener(value);
    }

    // 对位基准 Emitter.dispose()：清空监听并标记。
    void dispose()
    {
        m_state->listeners.clear();
        m_disposed = true;
    }

    bool isDisposed() const { return m_disposed; }

private:
    struct State
    {
        std::vector<std::pair<std::size_t, Listener>> listeners;
        std::size_t nextId = 0;
    };
    std::shared_ptr<State> m_state = std::make_shared<State>();
    bool m_disposed = false;
};

// 对位基准 Event.None / Event<void>：永不触发的空事件（如无变更通知的只读模型）。
template <typename T> Event<T> eventNone()
{
    return
        [](std::function<void(const T &)>) -> std::unique_ptr<base::IDisposable> { return base::toDisposable([] {}); };
}

// C++ 无 void 引用：Event<void> / Emitter<void> 用零参数特化承载
// （对位基准 onCancellationRequested: Event<void>，listener 无参数）。
template <> class Emitter<void> final
{
public:
    using Listener = std::function<void()>;
    Emitter() = default;
    Emitter(const Emitter &) = delete;
    Emitter &operator=(const Emitter &) = delete;

    Event<void> event() const
    {
        std::weak_ptr<State> weak = m_state;
        return [weak](Listener listener) -> std::unique_ptr<base::IDisposable> {
            auto state = weak.lock();
            if (!state)
                return base::toDisposable([] {});
            const std::size_t key = state->nextId++;
            state->listeners.emplace_back(key, std::move(listener));
            return base::toDisposable([weak, key] {
                if (auto s = weak.lock())
                {
                    auto &v = s->listeners;
                    for (auto it = v.begin(); it != v.end(); ++it)
                        if (it->first == key)
                        {
                            v.erase(it);
                            break;
                        }
                }
            });
        };
    }

    void fire()
    {
        std::vector<Listener> snapshot;
        snapshot.reserve(m_state->listeners.size());
        for (const auto &entry : m_state->listeners)
            snapshot.push_back(entry.second);
        for (const auto &listener : snapshot)
            if (listener)
                listener();
    }

    void dispose()
    {
        m_state->listeners.clear();
        m_disposed = true;
    }
    bool isDisposed() const { return m_disposed; }

private:
    struct State
    {
        std::vector<std::pair<std::size_t, Listener>> listeners;
        std::size_t nextId = 0;
    };
    std::shared_ptr<State> m_state = std::make_shared<State>();
    bool m_disposed = false;
};

// Event<void> 的零参数特化。
inline Event<void> eventNoneVoid()
{
    return [](std::function<void()>) -> std::unique_ptr<base::IDisposable> { return base::toDisposable([] {}); };
}

} // namespace nextpilot::plotscope::foundation
