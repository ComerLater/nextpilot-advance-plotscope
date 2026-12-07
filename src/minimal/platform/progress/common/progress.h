#pragma once

// 对位 VSCode platform/progress/common/progress.ts：IProgressService / IProgress / IProgressStep。
// C++ 承载：基准 withProgress(options, task: Promise<R>) → 同步 task(cb) -> R，cb 报进度；
// onDidCancel 保留为可选回调。方法/类型名逐字对齐基准，供 data.load 统一进度语义。

#include "platform/instantiation/common/instantiation.h"

#include <functional>
#include <memory>
#include <string>

namespace nextpilot::plotscope::progress {

// 对位基准 ProgressLocation（progress.ts enum）：本仓取 Window/Notification/Explorer。
enum class ProgressLocation
{
    Explorer = 1,
    Extensions = 5,
    Window = 10,
    Notification = 15,
    Dialog = 20
};

// 对位基准 IProgressOptions（progress.ts:56）。
struct IProgressOptions
{
    ProgressLocation location = ProgressLocation::Window;
    std::string title;
    int total = 0; // 0 = 不定
    bool cancellable = false;
};

// 对位基准 IProgressStep（progress.ts:75）：一次进度增量。
struct IProgressStep
{
    int increment = 0;
    int total = 0;
};

// 对位基准 IProgress<T>（progress.ts:93）：report(step)。
template <typename T = void> class IProgress
{
public:
    virtual ~IProgress() = default;
    virtual void report(const IProgressStep &step) = 0;
};

// 对位基准 IProgressService（progress.ts:21）；服务 id 对位
// `createDecorator<IProgressService>('progressService')`（progress.ts:16）。
// task 签名 (IProgress&)->R；onDidCancel 可选。C++ 同步返回 R（Promise→同步承载差异）。
//
// 1:1 要点：本仓把 IProgressService 做成真正可 DI 的服务接口（对位基准 @IProgressService
// 注入），注册进 ServiceCollection 后由 accessor.get(kProgressService) 取用。因 C++ 模板
// 成员不能虚，withProgress<R> 保留为非虚便利包装；创建进度报告器的职责下沉到纯虚
// createReporter()，使接口可被具体服务实现、可被服务定位器持有。
class IProgressService
{
public:
    virtual ~IProgressService() = default;

    template <typename R>
    R withProgress(const IProgressOptions &options, const std::function<R(IProgress<> &)> &task,
                   const std::function<void()> &onDidCancel = {})
    {
        std::unique_ptr<IProgress<>> reporter = createReporter(options);
        if (options.cancellable && onDidCancel)
            setCancellation(*reporter, onDidCancel);
        return task(*reporter);
    }

protected:
    // 对位基准 withProgress 内部创建 IProgress 报告器的职责；由具体服务实现。
    virtual std::unique_ptr<IProgress<>> createReporter(const IProgressOptions &options) = 0;
    virtual void setCancellation(IProgress<> &, const std::function<void()> &) {}

    // 最小报告器：聚合进度步骤；本仓 statusbar 消费者读取 total/current。
    class ProgressReporter final : public IProgress<>
    {
    public:
        explicit ProgressReporter(const IProgressOptions &options) : m_total(options.total) {}
        void report(const IProgressStep &step) override
        {
            if (step.total > 0)
                m_total = step.total;
            m_current += step.increment;
        }
        void setCancellationCallback(std::function<void()> cb) { m_onCancel = std::move(cb); }
        int total() const { return m_total; }
        int current() const { return m_current; }
        void cancel()
        {
            if (m_onCancel)
                m_onCancel();
        }

    private:
        int m_total = 0;
        int m_current = 0;
        std::function<void()> m_onCancel;
    };
};

// 对位基准 ProgressService（progress.ts:645 的默认 @IProgressService 实现）。
class ProgressService final : public IProgressService
{
protected:
    std::unique_ptr<IProgress<>> createReporter(const IProgressOptions &options) override
    {
        return std::make_unique<ProgressReporter>(options);
    }
    void setCancellation(IProgress<> &reporter, const std::function<void()> &onDidCancel) override
    {
        if (auto *r = dynamic_cast<ProgressReporter *>(&reporter))
            r->setCancellationCallback(onDidCancel);
    }
};

} // namespace nextpilot::plotscope::progress

// 服务标识：对位基准 createDecorator<IProgressService>('progressService')（progress.ts:16）。
namespace nextpilot::plotscope::instantiation {
inline constexpr ServiceIdentifier<progress::IProgressService> kProgressService{"progressService"};
} // namespace nextpilot::plotscope::instantiation
