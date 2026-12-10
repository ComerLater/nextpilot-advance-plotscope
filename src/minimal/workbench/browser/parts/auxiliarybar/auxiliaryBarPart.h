#pragma once

#include "workbench/browser/part.h"

#include <functional>

namespace ads {
class CDockWidget;
}

namespace nextpilot::plotscope::workbench {

enum class ViewContainerLocation;

// 对位 VSCode src/vs/workbench/browser/parts/auxiliarybar/auxiliaryBarPart.ts 的
// AuxiliaryBarPart：右侧辅助栏部件的显隐契约。
//
// 本仓差异（合法例外）：基准 AuxiliaryBarPart extends AbstractPaneCompositePart（含复合视图容器
// 管理、badge、位置）——本仓无该基类体系，停靠由 Layout + ADS 承载（ads 例外）。
// 故本 Part 只承担显隐契约，视图容器/页签仍由 Layout 按 ViewContainerLocation::AuxiliaryBar 管理。
class AuxiliaryBarPart : public Part
{
public:
    // location -> 该区主 dock（由 Layout 注入）。
    using DockLookup = std::function<ads::CDockWidget *(ViewContainerLocation location)>;

    AuxiliaryBarPart();

    void attach(DockLookup dockOf);

    // 对位基准 isVisible() / setHidden()/toggle 的显隐面。
    bool isVisible() const;
    bool toggle();

    // 该位置是否已有视图容器（dock）。空壳时显隐无从谈起：没有容器就没有可渲染的区域。
    bool hasViewContainer() const;

protected:
    QWidget *createContent(QWidget *parent) override;

private:
    DockLookup m_dockOf;
};

} // namespace nextpilot::plotscope::workbench
