#pragma once

// 问题面板（workbench.panel.markers）：对位 VSCode
// `workbench/contrib/markers/browser/markersView.ts` 的最小可用形态。
//
// 数据模型沿用 VSCode 的 MarkerSeverity 分级（Hint/Info/Warning/Error），
// 本仓消息流的 level（info/warn/error/debug）映射到 severity；数据源是
// Workbench 的 LogService（与输出面板同一条消息流），零业务依赖。
// 清单只留 Warning/Error，可逐条看来源/描述/定位——这是 VSCode Problems 的核心价值。

#include <QWidget>
#include <QString>
#include "platform/commands/common/commands.h"
// MarkerSeverity 契约归位到 platform/markers/common（对位 markers.ts:62）。
#include "platform/markers/common/markers.h"

class QLabel;
class QTableWidget;

namespace nextpilot::plotscope::workbench {
class Workbench;
}

namespace nextpilot::plotscope::workbench {

// 从 platform 层引入基准对位符号，保留 workbench 侧既有调用名。
using nextpilot::plotscope::markers::MarkerSeverity;
using nextpilot::plotscope::markers::severityFromLevel;
// 本仓 severityToString 即基准 MarkerSeverity.toString 的 C++ 命名。
inline QString severityToString(MarkerSeverity severity) { return nextpilot::plotscope::markers::toString(severity); }

class MarkersView final : public QWidget
{
    Q_OBJECT
public:
    explicit MarkersView(Workbench &workbench, QWidget *parent = nullptr);

    // 追加一条（仅 Warning/Error 入表；公开供单测直接喂数据）。
    void appendMessage(const QString &level, const QString &source, const QString &text, const QString &locator);
    void clearProblems();
    int rowCount() const;

private:
    void reloadFromLog();
    void updateSummary();

    Workbench &m_workbench;
    QTableWidget *m_table = nullptr;
    QLabel *m_summary = nullptr;
};

// 视图工厂（导出）：工作台装配经 registerViewProvider 注册（owner core.workbench）。
QWidget *createMarkersView(Workbench &workbench, ICommands &exec, QWidget *parent);

} // namespace nextpilot::plotscope::workbench
