#pragma once

// 对位 VSCode `IAction`（vs/base/common/actions.ts:31）：动作条目的纯数据描述。
// 只放数据与纯逻辑，不含 QWidget；QAction 创建归 base/browser/ui/actionbar/actionbar.h。
// Qt 类型（QIcon/QString）是 C++ 实现形式差异（纯数据，等价基准的字符串/主题图标 id）。

#include <QIcon>
#include <QString>
#include <functional>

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
};

} // namespace nextpilot::plotscope::base
