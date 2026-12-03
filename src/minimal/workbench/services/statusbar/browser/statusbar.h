#pragma once

// 状态栏服务契约：对位 VSCode `vs/workbench/services/statusbar/browser/statusbar.ts:17`
// 的 `IStatusbarService extends IStatusbarEntryContainer`，以及容器接口
// `vs/workbench/browser/parts/statusbar/statusbarPart.ts:43` 的 `IStatusbarEntryContainer`。
// 方法集、参数、语义按基准照抄；DOM 专属概念（HTMLElement/AuxiliaryWindow）在本仓单
// QStatusBar 场景无对位实体，属"基准有本仓无"的内容裁剪。

#include <QString>

#include "base/common/lifecycle.h"
#include "editor/browser/services/contribution.h"
#include "platform/instantiation/common/instantiation.h"

namespace nextpilot::plotscope::workbench {

// statusbar.ts:114 `IStatusbarStyleOverride`：priority 小者优先。
struct IStatusbarStyleOverride
{
    int priority = 0;
    QString foreground;
    QString background;
    QString border;
};

// statusbar.ts:232 `IStatusbarEntryAccessor`：addEntry 返回的更新句柄（只留 update，
// dispose 由 base::IDisposable 提供；本仓 StatusBarItem 同时实现两者）。
class IStatusbarEntryAccessor : public nextpilot::plotscope::base::IDisposable
{
public:
    ~IStatusbarEntryAccessor() override = default;
    virtual void update(const IStatusbarEntry &properties) = 0;
};

// statusbarPart.ts:43 `IStatusbarEntryContainer` + statusbar.ts:17 `IStatusbarService`。
class IStatusbarService : public nextpilot::plotscope::base::IDisposable
{
public:
    ~IStatusbarService() override = default;

    // --- IStatusbarEntryContainer（statusbarPart.ts:43-111）---

    // addEntry(entry, id, alignment, priority) → IStatusbarEntryAccessor（statusbarPart.ts:59）。
    virtual IStatusbarEntryAccessor *addEntry(const IStatusbarEntry &entry, const QString &id,
                                              StatusbarAlignment alignment, int priority = 0) = 0;

    // isEntryVisible(id)（statusbarPart.ts:75）。
    virtual bool isEntryVisible(const QString &id) const = 0;
    // updateEntryVisibility(id, visible)（statusbarPart.ts:80）。
    virtual void updateEntryVisibility(const QString &id, bool visible) = 0;
    // overrideEntry(id, override) → IDisposable（statusbarPart.ts:85/258）。
    virtual nextpilot::plotscope::base::IDisposable *overrideEntry(const QString &id,
                                                                   const IStatusbarEntry &override) = 0;
    // overrideStyle(style) → IDisposable（statusbarPart.ts:110/789）。
    virtual nextpilot::plotscope::base::IDisposable *overrideStyle(const IStatusbarStyleOverride &style) = 0;

    // focus 相关（statusbarPart.ts:90-105）：本仓单 QStatusBar，未 attach 时 no-op。
    virtual void focus(bool preserveEntryFocus = true) = 0;
    virtual void focusNextEntry() = 0;
    virtual void focusPreviousEntry() = 0;
    virtual bool isEntryFocused() const = 0;

    // --- 本仓写入面（推模式，保留既有消费者；基准 statusbar.ts 无独立 push 面）---
    // 条目文案（推模式，不节流——限频是生产方的事）。
    virtual void updateEntry(const QString &id, const QString &text) = 0;
    // 瞬时消息（对位 QStatusBar::showMessage 的短时提示）。
    virtual void flash(const QString &text) = 0;
};

} // namespace nextpilot::plotscope::workbench

// 服务标识（对位 VSCode 各服务文件内 Extensions 常量；去 k 前缀）。
namespace nextpilot::plotscope::workbench {
namespace Extensions {
constexpr ::nextpilot::plotscope::instantiation::ServiceIdentifier<::nextpilot::plotscope::workbench::IStatusbarService>
    StatusbarService{"statusbarService"};
} // namespace Extensions
} // namespace nextpilot::plotscope::workbench
