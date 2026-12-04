#include "markersView.h"

#include "workbench.h"
#include "log/common/logService.h"
#include "workbenchThemeService.h"

#include <QBrush>
#include <QColor>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace nextpilot::plotscope::workbench {

using nextpilot::plotscope::log::Message;
using nextpilot::plotscope::workbench::Workbench;

MarkerSeverity severityFromLevel(const QString &level)
{
    if (level == QStringLiteral("error"))
        return MarkerSeverity::Error;
    if (level == QStringLiteral("warn"))
        return MarkerSeverity::Warning;
    if (level == QStringLiteral("info"))
        return MarkerSeverity::Info;
    if (level == QStringLiteral("debug"))
        return MarkerSeverity::Hint;
    return MarkerSeverity::Hint;
}

QString severityToString(MarkerSeverity severity)
{
    switch (severity)
    {
        case MarkerSeverity::Error: return QStringLiteral("Error");
        case MarkerSeverity::Warning: return QStringLiteral("Warning");
        case MarkerSeverity::Info: return QStringLiteral("Info");
        case MarkerSeverity::Hint:
        default: return QStringLiteral("Hint");
    }
}

namespace {

// 级别 → 语义 token（视图不认色值，§12.1）。对位 VSCode markers 的 severity 着色。
QString severityColor(const WorkbenchThemeService &theme, const QString &level)
{
    if (level == QStringLiteral("error"))
        return theme.color(QStringLiteral("errorForeground")).name();
    if (level == QStringLiteral("warn"))
        return theme.color(QStringLiteral("editorWarning.foreground")).name();
    return theme.color(QStringLiteral("descriptionForeground")).name();
}

// 问题面板只收 Warning/Error（对位 VSCode Problems 默认过滤）。
bool isProblemLevel(const QString &level)
{
    return level == QStringLiteral("warn") || level == QStringLiteral("error");
}

} // namespace

// 视图工厂（导出）：工作台装配经 registerViewProvider 注册（owner core.workbench）。
QWidget *createMarkersView(Workbench &workbench, ICommands &, QWidget *parent)
{
    return new MarkersView(workbench, parent);
}

MarkersView::MarkersView(Workbench &workbench, QWidget *parent) : QWidget(parent), m_workbench(workbench)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 4, 6, 4);
    layout->setSpacing(4);

    auto *bar = new QHBoxLayout();
    bar->setSpacing(6);
    m_summary = new QLabel(this);
    bar->addWidget(m_summary);
    bar->addStretch(1);
    auto *clearBtn = new QPushButton(QStringLiteral("清空"), this);
    clearBtn->setToolTip(QStringLiteral("清空问题（共享消息流同步清空，输出面板一并清掉）"));
    connect(clearBtn, &QPushButton::clicked, this, &MarkersView::clearProblems);
    bar->addWidget(clearBtn);
    layout->addLayout(bar);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(4);
    m_table->setHorizontalHeaderLabels(
        {QStringLiteral("级别"), QStringLiteral("来源"), QStringLiteral("描述"), QStringLiteral("定位")});
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_table->verticalHeader()->setVisible(false);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    layout->addWidget(m_table, 1);

    // 增量渲染：与输出面板订阅同一条 messageAppended 信号，不轮询、不持副本。
    connect(&m_workbench, &Workbench::messageAppended, this,
            [this](const QString &level, const QString &source, const QString &text, const QString &locator) {
                appendMessage(level, source, text, locator);
            });

    reloadFromLog();
    updateSummary();
}

void MarkersView::reloadFromLog()
{
    m_table->setRowCount(0);
    for (const Message &m : m_workbench.log().all())
        appendMessage(m.level, m.source, m.text, m.locator);
}

void MarkersView::appendMessage(const QString &level, const QString &source, const QString &text,
                                const QString &locator)
{
    if (!isProblemLevel(level))
        return;
    const int row = m_table->rowCount();
    m_table->insertRow(row);

    const WorkbenchThemeService *theme = m_workbench.themeManager();
    auto *levelItem = new QTableWidgetItem(severityToString(severityFromLevel(level)));
    if (theme)
        levelItem->setForeground(QBrush(QColor(severityColor(*theme, level))));
    m_table->setItem(row, 0, levelItem);
    m_table->setItem(row, 1, new QTableWidgetItem(source));
    m_table->setItem(row, 2, new QTableWidgetItem(text));
    m_table->setItem(row, 3, new QTableWidgetItem(locator));
    updateSummary();
}

void MarkersView::clearProblems()
{
    // 与输出面板同一份消息流：清空即全局清空，避免"输出清了、问题还挂着"的错位。
    m_workbench.log().clear();
    m_table->setRowCount(0);
    updateSummary();
}

void MarkersView::updateSummary() { m_summary->setText(QStringLiteral("%1 条").arg(m_table->rowCount())); }

int MarkersView::rowCount() const { return m_table ? m_table->rowCount() : 0; }

} // namespace nextpilot::plotscope::workbench
