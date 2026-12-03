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

class QLabel;
class QTableWidget;

namespace nextpilot::plotscope::workbench {
class Workbench;
}

namespace nextpilot::plotscope::workbench {

// 对位 VSCode `MarkerSeverity`（platform/markers/common/markers.ts:62）。
// 取 1/2/4/8 的位值，compare 按严重度降序。
enum class MarkerSeverity
{
    Hint = 1,
    Info = 2,
    Warning = 4,
    Error = 8,
};

// level 字符串 → MarkerSeverity（未识别按 Hint）。
MarkerSeverity severityFromLevel(const QString &level);
// severity → 显示名（Error/Warning/Info/Hint），对位 MarkerSeverity.toString。
QString severityToString(MarkerSeverity severity);

class ProblemsView final : public QWidget
{
    Q_OBJECT
public:
    explicit ProblemsView(Workbench &workbench, QWidget *parent = nullptr);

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
QWidget *createProblemsView(Workbench &workbench, ICommands &exec, QWidget *parent);

} // namespace nextpilot::plotscope::workbench
