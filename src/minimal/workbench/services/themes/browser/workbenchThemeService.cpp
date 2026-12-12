#include "workbenchThemeService.h"
#include "base/browser/ui/themeIcon/themeIconRenderer.h"
#include "platform/theme/common/theme.h"
#include "platform/theme/common/colorUtils.h"

#include "platform/configuration/common/configuration.h"
#include "platform/configuration/common/configurationService.h"

#include <QApplication>
#include <QDebug>
#include <QFile>
#include <QHash>
#include <QList>
#include <QStyleFactory>

#include <optional>
#include <utility>

using namespace nextpilot::plotscope::foundation;
using namespace nextpilot::plotscope::configuration;

namespace nextpilot::plotscope::workbench {

namespace {
// 当前实例登记：只供绘制委托的静态兼容入口转发，主题/token 状态都在实例里。
// 用列表而不是单指针，避免两个实例生命周期重叠时后建者析构把存活实例静默降级。
QList<WorkbenchThemeService *> s_instances;
WorkbenchThemeService *currentInstance() { return s_instances.isEmpty() ? nullptr : s_instances.constLast(); }
} // namespace

namespace {
namespace themeApi = nextpilot::plotscope::theme;

// palette() 用到的 ColorId（对位 VSCode colors/*.ts 真实 ColorId；色表本体在 ColorRegistry）。
const QString kEditorBg = QStringLiteral("editor.background");
const QString kPanel = QStringLiteral("dropdown.background");
const QString kInputBg = QStringLiteral("input.background");
const QString kForeground = QStringLiteral("foreground");
const QString kDescriptionFg = QStringLiteral("descriptionForeground");
const QString kDisabledFg = QStringLiteral("disabledForeground");
const QString kIndentGuide = QStringLiteral("tree.indentGuidesStroke");
const QString kFocusBorder = QStringLiteral("focusBorder");
const QString kButtonFg = QStringLiteral("button.foreground");

// QSS 模板：颜色一律写成 $(token) 占位符，渲染时由 mapStyleSheet 替换。
// 遵守根 AGENTS §12.2：不给 QWidget 通配背景，只给顶层容器与明确命名的面板；
// 子控件默认透明，避免 QLabel 在 dock 选中行上盖出色块。
const QString kGlobalQss = QStringLiteral(R"(
QMainWindow, QDialog {
    background: $(editor.background);
    color: $(foreground);
}
QWidget#dockPanel, QFrame#panel {
    background: $(dropdown.background);
    color: $(foreground);
}
QMenu, QToolTip {
    background: $(dropdown.background);
    color: $(foreground);
    /* 基准 menu.border 深/浅都是 null：菜单不描边，靠底色与阴影分层。 */
    border: none;
}
QLabel, QCheckBox, QRadioButton, QGroupBox {
    color: $(foreground);
}
QLabel[secondary="true"], QLabel#textDim {
    color: $(descriptionForeground);
}
QLineEdit, QTextEdit, QPlainTextEdit, QSpinBox, QDoubleSpinBox, QComboBox {
    background: $(input.background);
    color: $(foreground);
    border: 1px solid $(panel.border);
    border-radius: 3px;
    padding: 2px 4px;
    selection-background-color: $(list.activeSelectionBackground);
    selection-color: $(list.activeSelectionForeground);
}
QLineEdit:focus, QTextEdit:focus, QPlainTextEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus {
    border-color: $(focusBorder);
}
QPushButton {
    background: $(dropdown.background);
    color: $(foreground);
    border: 1px solid $(panel.border);
    border-radius: 3px;
    padding: 4px 10px;
}
QPushButton:hover { border-color: $(focusBorder); }
QPushButton:checked, QPushButton:pressed {
    background: $(focusBorder);
    color: $(button.foreground);
}
/* 列表/树/表格不吃自己的底色：基准里这些视图是透明的，底色由所在 part
   （sideBar.background / panel.background）透出来，写死 input.background
   反而比所在区域亮一档、看着像另一块面板（[W5]）。 */
QTreeWidget, QTreeView, QTableView, QListView {
    background: transparent;
    color: $(foreground);
    border: none;
    gridline-color: $(panel.border);
    selection-background-color: $(list.activeSelectionBackground);
    selection-color: $(list.activeSelectionForeground);
}
QHeaderView::section {
    background: $(dropdown.background);
    color: $(descriptionForeground);
    border: 0;
    border-bottom: 1px solid $(panel.border);
    padding: 3px 6px;
}
QScrollBar:vertical, QScrollBar:horizontal {
    background: $(dropdown.background);
}
QScrollBar::handle {
    background: $(tree.indentGuidesStroke);
    border-radius: 3px;
}
QScrollBar::handle:hover { background: $(disabledForeground); }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; width: 0; }
QStatusBar { color: $(descriptionForeground); }
QSplitter::handle { background: $(panel.border); }
)");

QString themeName(WorkbenchThemeService::Theme theme)
{
    return theme == theme::ColorScheme::DARK ? QStringLiteral("dark") : QStringLiteral("light");
}

} // namespace

WorkbenchThemeService::WorkbenchThemeService(ConfigurationService &settings, QObject *parent)
    : QObject(parent), m_settings(settings)
{
    // 对位 colorRegistry.ts 模块加载即注册所有 colors/*。
    themeApi::ensureBuiltinColors();
    m_current = load();
    if (!s_instances.isEmpty())
        qWarning() << "[WorkbenchThemeService] multiple instances; static delegate follows the newest one";
    s_instances.append(this);
    // 对位 VSCode 的装配注入：主题服务由装配层登记为进程当前实例，业务模块只读回。
    setCurrentThemeService(this);
}

WorkbenchThemeService::~WorkbenchThemeService()
{
    s_instances.removeAll(this);
    if (currentThemeService() == this)
        setCurrentThemeService(nullptr);
}

QString WorkbenchThemeService::currentTheme() const { return currentName(); }

void WorkbenchThemeService::setTheme(const QString &id)
{
    if (id == QStringLiteral("dark"))
        setTheme(theme::ColorScheme::DARK);
    else if (id == QStringLiteral("light"))
        setTheme(theme::ColorScheme::LIGHT);
    else
        qWarning() << "[WorkbenchThemeService] unknown theme id" << id;
}

QMetaObject::Connection WorkbenchThemeService::onDidChangeTheme(std::function<void(const QString &themeId)> listener)
{
    return connect(this, &WorkbenchThemeService::themeChanged, this,
                   [listener = std::move(listener)](Theme theme) { listener(themeName(theme)); });
}

QString WorkbenchThemeService::currentName() const { return themeName(m_current); }

WorkbenchThemeService::Theme WorkbenchThemeService::load() const
{
    const QString name = m_settings.value(QString::fromLatin1(kThemeKey), QStringLiteral("light")).toString();
    return name == QStringLiteral("dark") ? theme::ColorScheme::DARK : theme::ColorScheme::LIGHT;
}

void WorkbenchThemeService::persist() const
{
    m_settings.setValue(QString::fromLatin1(kThemeKey), themeName(m_current));
}

void WorkbenchThemeService::applyCurrent()
{
    apply();
    emit themeChanged(m_current);
}

void WorkbenchThemeService::setTheme(Theme theme)
{
    if (theme == m_current)
        return;
    m_current = theme;
    persist();
    applyCurrent();
}

void WorkbenchThemeService::toggle()
{
    setTheme(m_current == theme::ColorScheme::DARK ? theme::ColorScheme::LIGHT : theme::ColorScheme::DARK);
}

WorkbenchThemeService::Theme WorkbenchThemeService::activeTheme()
{
    WorkbenchThemeService *instance = currentInstance();
    return instance ? instance->current() : theme::ColorScheme::LIGHT;
}

QColor WorkbenchThemeService::themeColor(const QString &token)
{
    WorkbenchThemeService *instance = currentInstance();
    return instance ? instance->color(token) : color(theme::ColorScheme::LIGHT, token);
}

QIcon WorkbenchThemeService::iconFor(const nextpilot::plotscope::base::ThemeIcon &icon)
{
    // 基准里颜色由 CSS 变量解析；Qt 侧在这里把 `ThemeIcon.color` 解成实色再交给渲染件
    // （渲染件是已批准的 Qt 适配特例，见 base/browser/ui/themeIcon/themeIconRenderer.h）。
    const QString token = icon.color ? icon.color->id : QStringLiteral("foreground");
    return nextpilot::plotscope::base::renderThemeIcon(icon, themeColor(token));
}

namespace {
// 文件类型图标映射：照抄 VSCode Seti（extensions/theme-seti/icons/vs-seti-icon-theme.json）
// 的 languageIds / fileExtensions / fileNames 关联。优先级同基准 getIconClasses：
// 精确文件名 > 扩展名 > 语言。本表收录本仓实际出现的文件类型 + 常见源码。
// 值即 seti 基础图标名，用于 :/icons/filetype_<name>_light/dark.svg。
QString setiIconForName(const QString &fileName)
{
    const QString name = fileName.toLower();

    // 1) 精确文件名（基准 fileNames）。
    static const QHash<QString, QString> kFileNames = {
        // VSCode Seti 对这几个文件名无专属图标定义，按其 languageId / 语义落到下表图标。
        {QStringLiteral("cmakelists.txt"), QStringLiteral("default")}, // seti 无 cmake 图标
        {QStringLiteral("makefile"), QStringLiteral("makefile")},
        {QStringLiteral("dockerfile"), QStringLiteral("docker")},
        {QStringLiteral("readme.md"), QStringLiteral("info")},
        {QStringLiteral("license"), QStringLiteral("license")},
        {QStringLiteral(".gitignore"), QStringLiteral("ignored")},
        {QStringLiteral(".gitattributes"), QStringLiteral("git")},
    };
    if (kFileNames.contains(name))
        return kFileNames.value(name);

    // 2) 扩展名（基准 fileExtensions / languageIds 的扩展名形态）。
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    const QString ext = dot >= 0 ? name.mid(dot + 1) : QString();
    static const QHash<QString, QString> kExt = {
        {QStringLiteral("c"), QStringLiteral("c")},
        {QStringLiteral("h"), QStringLiteral("c")},
        {QStringLiteral("cpp"), QStringLiteral("cpp")},
        {QStringLiteral("cxx"), QStringLiteral("cpp")},
        {QStringLiteral("cc"), QStringLiteral("cpp")},
        {QStringLiteral("hpp"), QStringLiteral("cpp")},
        {QStringLiteral("hh"), QStringLiteral("cpp")},
        {QStringLiteral("hxx"), QStringLiteral("cpp")},
        {QStringLiteral("py"), QStringLiteral("python")},
        {QStringLiteral("lua"), QStringLiteral("lua")},
        {QStringLiteral("json"), QStringLiteral("json")},
        {QStringLiteral("md"), QStringLiteral("markdown")},
        {QStringLiteral("yml"), QStringLiteral("yml")},
        {QStringLiteral("yaml"), QStringLiteral("yml")},
        {QStringLiteral("xml"), QStringLiteral("xml")},
        {QStringLiteral("css"), QStringLiteral("css")},
        {QStringLiteral("qss"), QStringLiteral("css")},
        {QStringLiteral("html"), QStringLiteral("html")},
        {QStringLiteral("js"), QStringLiteral("javascript")},
        {QStringLiteral("ts"), QStringLiteral("typescript")},
        {QStringLiteral("sh"), QStringLiteral("shell")},
        {QStringLiteral("bat"), QStringLiteral("windows")},
        {QStringLiteral("ps1"), QStringLiteral("powershell")},
        {QStringLiteral("rs"), QStringLiteral("rust")},
        {QStringLiteral("java"), QStringLiteral("java")},
        {QStringLiteral("svg"), QStringLiteral("svg")},
        {QStringLiteral("png"), QStringLiteral("image")},
        {QStringLiteral("jpg"), QStringLiteral("image")},
        {QStringLiteral("zip"), QStringLiteral("zip")},
        {QStringLiteral("toml"), QStringLiteral("config")},
        {QStringLiteral("ini"), QStringLiteral("config")},
        {QStringLiteral("txt"), QStringLiteral("default")},
    };
    if (kExt.contains(ext))
        return kExt.value(ext);

    // 3) 兜底（基准 defaultIcon）。
    return QStringLiteral("default");
}
} // namespace

QString WorkbenchThemeService::fileIconIdFor(const QString &pathOrName)
{
    if (pathOrName.isEmpty())
        return QStringLiteral("default");
    // 只取最后一段，忽略目录（对位 getIconClasses 的 fileIconDirectoryRegex 取 basename）。
    const QString name = pathOrName.mid(pathOrName.lastIndexOf(QLatin1Char('/')) + 1);
    return setiIconForName(name);
}

QIcon WorkbenchThemeService::fileIconFor(const QString &pathOrName)
{
    const QString id = fileIconIdFor(pathOrName);
    const QString suffix = activeTheme() == theme::ColorScheme::DARK ? QStringLiteral("dark") : QStringLiteral("light");
    const QString path = QStringLiteral(":/icons/filetype_%1_%2.svg").arg(id, suffix);
    if (!QFile::exists(path))
        return QIcon(QStringLiteral(":/icons/filetype_default_%1.svg").arg(suffix));
    // 文件图标自带 Seti 官方配色，直接加载保留原色——不走 renderThemeIcon 的单色重着色
    // （对位基准：文件图标主题图标的 fontColor 不被 workbench.colorCustomizations 覆盖）。
    return QIcon(path);
}

QColor WorkbenchThemeService::resolvedColor(const QString &token)
{
    WorkbenchThemeService *instance = currentInstance();
    return instance ? instance->color(token) : color(theme::ColorScheme::LIGHT, token);
}

void WorkbenchThemeService::setExtensionTokens(const QList<nextpilot::plotscope::workbench::ThemeTokenSpec> &tokens)
{
    // 基础表由装配期直接灌入；owner 表由 contributes.themeTokens 挂载（VSCode 扩展色路径）。
    // 两者分开存，主题刷新只替换基础表，不冲掉扩展声明。
    m_baseExtTokens = tokens;
    rebuildExtensionTokens();
}

void WorkbenchThemeService::rebuildExtensionTokens()
{
    m_extTokens.clear();
    const auto insert = [this](const nextpilot::plotscope::workbench::ThemeTokenSpec &spec) {
        QColor c(spec.fallback);
        if (!c.isValid())
            return; // 兜底色非法就不登记：宁可不出现，也不登记一个洋红
        m_extTokens.insert(spec.id, c);
    };
    for (const auto &spec : m_baseExtTokens)
        insert(spec);
    for (const auto &declared : m_ownerExtTokens)
        for (const auto &spec : declared)
            insert(spec);
}

void WorkbenchThemeService::registerExtensionTokens(
    const QString &owner, const QList<nextpilot::plotscope::workbench::ThemeTokenSpec> &tokens)
{
    if (owner.isEmpty())
        return;
    m_ownerExtTokens.insert(owner, tokens);
    rebuildExtensionTokens();
}

void WorkbenchThemeService::registerExtensionColors(const QString &owner,
                                                    const QList<nextpilot::plotscope::workbench::IColor> &colors)
{
    if (owner.isEmpty())
        return;
    m_ownerExtColors.insert(owner, colors);
    rebuildExtensionColors();
}

void WorkbenchThemeService::rebuildExtensionColors()
{
    m_extColors.clear();
    for (const auto &declaredList : m_ownerExtColors)
        for (const auto &declared : declaredList)
        {
            const QColor light(declared.light);
            const QColor dark(declared.dark);
            if (light.isValid() && dark.isValid())
                m_extColors.insert(declared.id, qMakePair(light, dark));
        }
}

void WorkbenchThemeService::unregisterExtensionColors(const QString &owner)
{
    if (m_ownerExtColors.remove(owner) == 0)
        return;
    rebuildExtensionColors();
}

void WorkbenchThemeService::unregisterExtensionTokens(const QString &owner)
{
    if (m_ownerExtTokens.remove(owner) == 0)
        return;
    rebuildExtensionTokens();
}

// ---- theme::IColorTheme（对位 themeService.ts IColorTheme）----

themeApi::ColorScheme WorkbenchThemeService::type() const { return m_current; }

bool WorkbenchThemeService::defines(const themeApi::ColorIdentifier &id) const
{
    // 基准 defines：主题是否显式给出该色（覆盖注册表默认）。
    // 本仓：用户 customizations / 扩展 contributes 命中即定义。
    return m_colorCustomizations.contains(id) || m_extTokens.contains(id) || m_extColors.contains(id);
}

std::optional<QColor> WorkbenchThemeService::getColor(const themeApi::ColorIdentifier &id, bool useDefault) const
{
    // 对位基准 IColorTheme.getColor：主题覆盖优先；未命中且 useDefault 则回退 registry defaults。
    // 优先级（对位 themeConfiguration 的 colorCustomizations 覆盖规则）：
    //   0) 用户 workbench.colorCustomizations（最高，用户意图）
    //   1) 扩展语义 token（兜底色）
    //   2) 扩展 contributes.colors（dark/light 双值）
    auto customIt = m_colorCustomizations.constFind(id);
    if (customIt != m_colorCustomizations.constEnd())
        return QColor(customIt.value());
    auto tokenIt = m_extTokens.constFind(id);
    if (tokenIt != m_extTokens.constEnd())
        return tokenIt.value();
    auto colorIt = m_extColors.constFind(id);
    if (colorIt != m_extColors.constEnd())
        return m_current == themeApi::ColorScheme::DARK ? colorIt.value().second : colorIt.value().first;
    if (!useDefault)
        return std::nullopt;
    // 回退：ColorRegistry 默认色（基准 resolveDefaultColor）。
    return themeApi::getColorRegistry().resolveDefaultColor(id, *this);
}

void WorkbenchThemeService::setColorCustomizations(const IColorCustomizations &customizations)
{
    if (m_colorCustomizations == customizations)
        return;
    m_colorCustomizations = customizations;
    // 对位基准：设置变更触发主题重应用（onDidChangeTheme），让所有消费方刷新取色。
    applyCurrent();
}

QColor WorkbenchThemeService::color(const QString &token) const
{
    // 便捷包装（本仓 IThemeService::color 返回 QColor）：委托 getColor，未知色给洋红哨兵。
    return getColor(token).value_or(QColor(QStringLiteral("#FF00FF")));
}

QColor WorkbenchThemeService::color(Theme theme, const QString &token)
{
    // 指定主题离线解析：按 scheme 查 registry defaults。
    return themeApi::resolveDefaultColorForScheme(theme, token).value_or(QColor(QStringLiteral("#FF00FF")));
}

QColor WorkbenchThemeService::seriesColor(int index, Theme theme)
{
    // 数据系列色（charts.* 系列）：按索引循环取基准 charts 色板。
    static const char *kSeries[] = {"charts.blue",   "charts.red",    "charts.green", "charts.orange",
                                    "charts.purple", "charts.yellow", "charts.lines", "charts.foreground"};
    const QString id = QString::fromLatin1(kSeries[((index % 8) + 8) % 8]);
    const QColor base = themeApi::resolveDefaultColorForScheme(theme, id).value_or(QColor());
    return adaptColor(base, theme);
}

QColor WorkbenchThemeService::adaptColor(const QColor &c, Theme theme)
{
    // 按主题微调保证可读：对位基准 lessProminent/lighten/darken 的 HSL 变换。
    return theme == themeApi::ColorScheme::DARK ? themeApi::colorLighten(c, 0.18) : themeApi::colorDarken(c, 0.12);
}

QString WorkbenchThemeService::mapStyleSheet(const QString &fragment) const
{
    QString out = fragment;
    // 遍历 registry 全部 ColorContribution，把 $(ColorId) 换成当前主题实色。
    for (const themeApi::ColorContribution &c : themeApi::getColorRegistry().getColors())
        out.replace(QStringLiteral("$(") + c.id + QStringLiteral(")"), color(c.id).name());
    return out;
}

QString WorkbenchThemeService::styleSheet() const { return mapStyleSheet(kGlobalQss); }

QPalette WorkbenchThemeService::palette() const
{
    // Fusion 风格完全服从 palette，故画布/SARibbon 等吃 palette 的控件靠它换肤。
    QPalette p;
    p.setColor(QPalette::Window, color(kEditorBg));
    p.setColor(QPalette::WindowText, color(kForeground));
    p.setColor(QPalette::Base, color(kInputBg));
    p.setColor(QPalette::AlternateBase, color(kPanel));
    p.setColor(QPalette::Text, color(kForeground));
    p.setColor(QPalette::Button, color(kPanel));
    p.setColor(QPalette::ButtonText, color(kForeground));
    p.setColor(QPalette::Light, color(kDescriptionFg));
    p.setColor(QPalette::Midlight, color(kPanel));
    p.setColor(QPalette::Mid, color(kIndentGuide));
    p.setColor(QPalette::Dark, color(kEditorBg));
    p.setColor(QPalette::Highlight, color(kFocusBorder));
    p.setColor(QPalette::HighlightedText, color(kButtonFg));
    p.setColor(QPalette::ToolTipBase, color(kPanel));
    p.setColor(QPalette::ToolTipText, color(kForeground));
    p.setColor(QPalette::PlaceholderText, color(kDisabledFg));
    p.setColor(QPalette::Disabled, QPalette::Text, color(kDisabledFg));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, color(kDisabledFg));
    p.setColor(QPalette::Disabled, QPalette::WindowText, color(kDisabledFg));
    return p;
}

void WorkbenchThemeService::apply()
{
    auto *app = qobject_cast<QApplication *>(QCoreApplication::instance());
    if (!app)
        return;
    // Fusion：完全服从 palette 的风格，避免原生风格残留浅色；配色全部走 token。
    if (auto *fusion = QStyleFactory::create(QStringLiteral("Fusion")))
        app->setStyle(fusion);
    app->setPalette(palette());
    app->setStyleSheet(styleSheet());
}

} // namespace nextpilot::plotscope::workbench
