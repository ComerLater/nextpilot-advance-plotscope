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

// ---------------------------------------------------------------------------
// Event 算子（对位基准 event.ts 的 Event 命名空间静态函数，event.ts:142/157/96/173/183/204/192）。
// 每个算子接收一个 Event 返回新 Event：注册时挂到源 Event，退订时统一 dispose。
// C++ 承载差异：基准 disposables?/DisposableStore 是可选泄漏防护，本仓由调用方把返回的
// IDisposable 交 DisposableStore 持有（不另设可选参数）；thisArgs 由 lambda 捕获代替。
// ---------------------------------------------------------------------------

// 对位基准 event.ts:142 map<I,O>：把事件负载映射成另一类型。
template <typename I, typename O> Event<O> mapEvent(Event<I> source, std::function<O(const I &)> map)
{
    return [source = std::move(source), map = std::move(map)](typename EventType<O>::Listener listener) {
        return source([listener = std::move(listener), map](const I &value) { listener(map(value)); });
    };
}

// 对位基准 event.ts:157 forEach<I>：每个事件先跑一次副作用，再原样透传。
template <typename I> Event<I> forEachEvent(Event<I> source, std::function<void(const I &)> each)
{
    return [source = std::move(source), each = std::move(each)](typename EventType<I>::Listener listener) {
        return source([listener = std::move(listener), each](const I &value) {
            each(value);
            listener(value);
        });
    };
}

// 对位基准 event.ts:96 once<T>：只触发一次监听后自动退订（对 listener 而言只发一次）。
template <typename T> Event<T> onceEvent(Event<T> source)
{
    return [source = std::move(source)](typename EventType<T>::Listener listener) {
        auto store = std::make_shared<base::DisposableStore>();
        // 用 shared_ptr<bool> 而非值捕获：Emitter.fire 快照拷贝 std::function，
        // 值捕获的 fired 每份拷贝独立，无法跨 fire 阻止重复（C++ 承载差异）。
        auto fired = std::make_shared<bool>(false);
        auto sub = source([listener = std::move(listener), store, fired](const T &value) {
            if (*fired)
                return;
            *fired = true;
            store->dispose();
            listener(value);
        });
        store->add(sub.release());
        return base::toDisposable([store] { store->dispose(); });
    };
}

// 对位基准 event.ts:173 filter<T>：谓词为真才透传。
template <typename T> Event<T> filterEvent(Event<T> source, std::function<bool(const T &)> predicate)
{
    return [source = std::move(source), predicate = std::move(predicate)](typename EventType<T>::Listener listener) {
        return source([listener = std::move(listener), predicate](const T &value) {
            if (predicate(value))
                listener(value);
        });
    };
}

// 对位基准 event.ts:183 signal<T>：丢弃负载，Event<T> → Event<void>。
template <typename T> Event<void> signalEvent(Event<T> source)
{
    return [source = std::move(source)](std::function<void()> listener) {
        return source([listener = std::move(listener)](const T &) { listener(); });
    };
}

// 对位基准 event.ts:204 reduce<I,O>：把事件序列折叠成累积值并发出。
template <typename I, typename O>
Event<O> reduceEvent(Event<I> source, std::function<O(const O &, const I &)> merge, O initial = {})
{
    return [source = std::move(source), merge = std::move(merge),
            initial = std::move(initial)](typename EventType<O>::Listener listener) mutable {
        // 累积值须放 shared_ptr：Emitter.fire 用 std::function 快照拷贝 listener，
        // 值捕获的 mutable 状态每份拷贝各自独立，无法跨 fire 累积（C++ 承载差异）。
        auto output = std::make_shared<O>(std::move(initial));
        return source([listener = std::move(listener), merge, output](const I &value) {
            *output = merge(*output, value);
            listener(*output);
        });
    };
}

// 对位基准 event.ts:192 any<T>：多个事件合并，任一触发即转发。
template <typename T> Event<T> anyEvent(std::vector<Event<T>> sources)
{
    return [sources = std::move(sources)](typename EventType<T>::Listener listener) {
        auto store = std::make_shared<base::DisposableStore>();
        for (auto &source : sources)
        {
            auto sub = source(listener);
            store->add(sub.release());
        }
        return base::toDisposable([store] { store->dispose(); });
    };
}

} // namespace nextpilot::plotscope::foundation
