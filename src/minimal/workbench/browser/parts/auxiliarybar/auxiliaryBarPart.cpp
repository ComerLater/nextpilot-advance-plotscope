#include "parts/auxiliarybar/auxiliaryBarPart.h"

// ADS（vendored）：用相对路径引入，避开与工作台目录同名文件的歧义。
#include "../../../../3rdparty/ads/src/DockAreaWidget.h"
#include "../../../../3rdparty/ads/src/DockWidget.h"

#include "workbench/common/views.h"

#include <QWidget>

namespace nextpilot::plotscope::workbench {

namespace {
namespace reg = nextpilot::plotscope::workbench;

bool areaVisible(ads::CDockWidget *dock)
{
    if (!dock)
        return false;
    if (ads::CDockAreaWidget *area = dock->dockAreaWidget())
        return area->isVisible();
    return dock->isVisible();
}

bool toggleArea(ads::CDockWidget *dock)
{
    if (!dock)
        return false;
    if (ads::CDockAreaWidget *area = dock->dockAreaWidget())
    {
        area->setVisible(!area->isVisible());
        return true;
    }
    return false;
}
} // namespace

AuxiliaryBarPart::AuxiliaryBarPart() : Part(QStringLiteral("workbench.auxiliaryBar")) {}

void AuxiliaryBarPart::attach(DockLookup dockOf) { m_dockOf = std::move(dockOf); }

bool AuxiliaryBarPart::isVisible() const
{
    return areaVisible(m_dockOf ? m_dockOf(reg::ViewContainerLocation::AuxiliaryBar) : nullptr);
}

bool AuxiliaryBarPart::hasViewContainer() const
{
    return m_dockOf && m_dockOf(reg::ViewContainerLocation::AuxiliaryBar) != nullptr;
}

bool AuxiliaryBarPart::toggle()
{
    return toggleArea(m_dockOf ? m_dockOf(reg::ViewContainerLocation::AuxiliaryBar) : nullptr);
}

QWidget *AuxiliaryBarPart::createContent(QWidget *parent) { return new QWidget(parent); }

} // namespace nextpilot::plotscope::workbench
