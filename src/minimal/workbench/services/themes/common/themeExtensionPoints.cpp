#include "workbench/services/themes/common/themeExtensionPoints.h"

namespace nextpilot::plotscope::workbench {

ThemeExtensionRegistry &ThemeExtensionRegistry::instance()
{
    static ThemeExtensionRegistry registry;
    return registry;
}

void ThemeExtensionRegistry::registerTheme(const IThemeExtensionPoint &point)
{
    if (m_themes.contains(point.id))
        return; // 先到者为准，与 IconRegistry 一致
    m_themes.insert(point.id, point);
    m_onRegister.fire(point.id);
}

void ThemeExtensionRegistry::deregisterTheme(const QString &id)
{
    if (!m_themes.contains(id))
        return;
    m_themes.remove(id);
    m_onDeregister.fire(id);
}

QList<IThemeExtensionPoint> ThemeExtensionRegistry::getThemes() const { return m_themes.values(); }

std::optional<IThemeExtensionPoint> ThemeExtensionRegistry::getTheme(const QString &id) const
{
    auto it = m_themes.constFind(id);
    if (it == m_themes.constEnd())
        return std::nullopt;
    return it.value();
}

} // namespace nextpilot::plotscope::workbench
