#pragma once

// 对位 VSCode `IAction`（vs/base/common/actions.ts:31）：动作条目的纯数据描述。
// 只放数据与纯逻辑，不含 QWidget；QAction 创建归 base/browser/ui/actionbar/actionbar.h。
// Qt 类型（QIcon/QString）是 C++ 实现形式差异（纯数据，等价基准的字符串/主题图标 id）。

#include <QIcon>
#include <QString>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace nextpilot::plotscope::base {

struct IAction
{
    QString id;
    QString text;
    QString toolTip;
    QIcon icon;
    bool checkable = false;
    QString shortcut;
    std::function<void()> trigger;

    // 对位基准 SubmenuAction.actions（vs/base/common/actions.ts:280 `readonly IAction[] actions`）。
    // 非空 = 本项是 submenu（对位基准 `action instanceof SubmenuAction`）；空 = 普通动作。
    // 用 shared_ptr 承载递归子项：本仓 IAction 是值语义 POD、在 std::vector<IAction> 中按值传递，
    // shared_ptr 让子项可递归共享而不触发 std::vector 的不完整类型/切片问题（C++ 承载差异）。
    std::shared_ptr<std::vector<IAction>> actions;
};

// 对位基准 `SubmenuAction implements IAction`（vs/base/common/actions.ts:273）：
// 构造 id/label/actions 并把 actions 挂到基类字段；`run()` 在基准是空函数，本仓 trigger 不设即空。
// C++ 承载：基准是独立 class、靠 instanceof 判别；本仓做成派生类型 + isSubmenuAction 判别
// （IAction 无虚函数、值语义，不用 dynamic_cast，避免把整套容器改成指针）。
struct SubmenuAction : public IAction
{
    SubmenuAction(QString id_, QString label_, std::vector<IAction> children)
    {
        this->id = std::move(id_);
        this->text = std::move(label_);
        this->actions = std::make_shared<std::vector<IAction>>(std::move(children));
    }
};

// 对位基准 `action instanceof SubmenuAction`（menuEntryActionViewItem.ts:147/671）：
// 判别一项是否为 submenu（基准靠子类 instanceof，本仓靠 actions 非空）。
inline bool isSubmenuAction(const IAction &action) { return action.actions && !action.actions->empty(); }

} // namespace nextpilot::plotscope::base
