#pragma once

#include "workbench/browser/part.h"

#include <QList>
#include <QString>
#include <QStringList>

#include <functional>

class QWidget;

namespace ads {
class CDockWidget;
}

namespace nextpilot::plotscope::workbench {
enum class ViewContainerLocation;
}

namespace nextpilot::plotscope::workbench {

// Panel 部件（VSCode `src/vs/workbench/browser/parts/panel/panelPart.ts`）。
//
// 底部面板与右侧辅助栏的整组显隐，以及按区域查询已停靠页签的口径
// （标题/内容顺序/当前页）都在这里；具体停靠动作仍由 Layout 完成。
class PanelPart : public Part
{
public:
    // location -> 该区主 dock。
    using DockLookup =
        std::function<ads::CDockWidget *(nextpilot::plotscope::workbench::ViewContainerLocation location)>;
    // location -> 该区全部页签（按放置顺序）。
    using DocksLookup =
        std::function<QList<ads::CDockWidget *>(nextpilot::plotscope::workbench::ViewContainerLocation location)>;

    PanelPart();

    void attach(DockLookup dockOf, DocksLookup docksOf);

    // 底部 Panel（Ctrl+J）。右侧辅助栏已拆到独立 AuxiliaryBarPart（对位 VSCode 分 Part）。
    bool bottomPanelVisible() const;
    bool toggleBottomPanel();
    // 显式设置底部面板显隐：显示时保证最小可见高度，避免只露出页签条。
    bool setBottomPanelVisible(bool visible);
    // 高度：优先读实际停靠区，未显示时退回收起前记录。
    int panelHeight() const;
    void setPanelHeight(int height);

    int panelCount() const { return m_panelCount ? m_panelCount() : 0; }
    void setPanelCount(std::function<int()> count) { m_panelCount = std::move(count); }

    QWidget *panelWidget(nextpilot::plotscope::workbench::ViewContainerLocation location) const;
    QList<QWidget *> panelWidgets(nextpilot::plotscope::workbench::ViewContainerLocation location) const;
    QString panelTitle(nextpilot::plotscope::workbench::ViewContainerLocation location) const;
    QStringList panelTitles(nextpilot::plotscope::workbench::ViewContainerLocation location) const;
    QString activePanelTitle(nextpilot::plotscope::workbench::ViewContainerLocation location) const;
    QString visiblePanelTitle(nextpilot::plotscope::workbench::ViewContainerLocation location) const;
    QStringList contentsOrder(nextpilot::plotscope::workbench::ViewContainerLocation location) const;

protected:
    QWidget *createContent(QWidget *parent) override;

private:
    DockLookup m_dockOf;
    DocksLookup m_docksOf;
    std::function<int()> m_panelCount;
    int m_lastHeight = 0; // 收起前的高度，复原时用
};

} // namespace nextpilot::plotscope::workbench
