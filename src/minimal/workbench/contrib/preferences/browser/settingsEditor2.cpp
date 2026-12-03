#include "workbench/contrib/preferences/browser/settingsEditor2.h"

#include "workbench/contrib/preferences/browser/settingsWidgets.h"

namespace nextpilot::plotscope::workbench::settings {

bool SettingsEditorProvider::canOpen(const nextpilot::plotscope::workbench::IResourceEditorInput &ref) const
{
    // 只认 settings: 伪协议 + application/json。
    return ref.mime == QLatin1String("application/json") && ref.resource.startsWith(QLatin1String("settings:"));
}

QWidget *SettingsEditorProvider::createEditor(const nextpilot::plotscope::workbench::IResourceEditorInput &ref,
                                              QWidget *parent)
{
    auto *page = new SettingsEditorWidget(*m_svc, parent);
    page->setResource(ref);
    return page;
}

} // namespace nextpilot::plotscope::workbench::settings
