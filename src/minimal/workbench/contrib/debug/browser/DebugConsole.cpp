#include "DebugConsole.h"

#include "workbench.h"
#include "log/common/logService.h"
#include "workbenchThemeService.h"

#include <QDateTime>
#include <QFont>
#include <QHBoxLayout>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace nextpilot::plotscope::workbench {

using nextpilot::plotscope::log::Message;
using nextpilot::plotscope::workbench::Workbench;

// 视图工厂（导出）：工作台装配经 registerViewProvider 注册（owner core.workbench）。
QWidget *createDebugConsole(Workbench &workbench, ICommands &, QWidget *parent)
{
    return new DebugConsole(workbench, parent);
}

DebugConsole::DebugConsole(Workbench &workbench, QWidget *parent) : QWidget(parent), m_workbench(workbench)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 4, 6, 4);
    layout->setSpacing(4);

    auto *bar = new QHBoxLayout();
    bar->setSpacing(6);
    auto *clearBtn = new QPushButton(QStringLiteral("清空"), this);
    clearBtn->setToolTip(QStringLiteral("清空调试事件（共享消息流同步清空）"));
    connect(clearBtn, &QPushButton::clicked, this, &DebugConsole::clearConsole);
    bar->addStretch(1);
    bar->addWidget(clearBtn);
    layout->addLayout(bar);

    m_view = new QPlainTextEdit(this);
    m_view->setReadOnly(true);
    m_view->setUndoRedoEnabled(false);
    m_view->setMaximumBlockCount(log::LogService::kMaxMessages);
    QFont mono(QStringLiteral("monospace"));
    mono.setStyleHint(QFont::TypeWriter);
    m_view->setFont(mono);
    layout->addWidget(m_view, 1);

    // 增量渲染：与输出/问题面板订阅同一条 messageAppended 信号。
    connect(&m_workbench, &Workbench::messageAppended, this,
            [this](const QString &level, const QString &source, const QString &text, const QString &locator) {
                appendMessage(level, source, text, locator);
            });

    reloadFromLog();
    if (m_view->document()->isEmpty())
        m_view->setPlainText(QStringLiteral("-- 调试控制台：显示断点暂停/单步/结束事件；"
                                            "表达式求值由宿主扩展提供。"));
}

void DebugConsole::reloadFromLog()
{
    m_view->clear();
    for (const Message &m : m_workbench.log().all())
        appendMessage(m.level, m.source, m.text, m.locator);
}

void DebugConsole::appendMessage(const QString &level, const QString &source, const QString &text,
                                 const QString &locator)
{
    Q_UNUSED(source);
    if (level != QStringLiteral("debug"))
        return;
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    const WorkbenchThemeService *theme = m_workbench.themeManager();
    const QString color = theme ? theme->color(QStringLiteral("textMuted")).name() : QStringLiteral("#888888");
    m_view->appendHtml(
        QStringLiteral("<span style=\"color:%1\">[%2]</span> %3").arg(color, stamp, text.toHtmlEscaped()));
    if (!locator.isEmpty())
        m_view->appendPlainText(QStringLiteral("    %1").arg(locator));
}

void DebugConsole::clearConsole()
{
    m_workbench.log().clear();
    m_view->clear();
}

} // namespace nextpilot::plotscope::workbench
