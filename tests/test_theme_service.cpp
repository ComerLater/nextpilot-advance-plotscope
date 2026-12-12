// A0-M6d 回归：WorkbenchThemeService 实现 IThemeService，主题状态与取色走实例；
// 全局 QSS 不再生成 SARibbon/ADS 选择器。

#include "workbenchThemeService.h"
#include "workbench/services/themes/common/themeExtensionPoints.h"
#include "platform/theme/common/themeService.h"
#include "platform/theme/common/colorUtils.h"
#include "platform/configuration/common/configuration.h"
#include "platform/configuration/common/configurationService.h"

#include <QApplication>
#include <QColor>
#include <QString>

#include <cstdio>

#include "doctest_compat.h"

TEST_CASE("test theme service")
{
    static char _arg0[] = "test";
    static char *_argv[] = {_arg0};
    int _argc = 1;
    QApplication app(_argc, _argv);

    nextpilot::plotscope::configuration::ConfigurationService settings;
    nextpilot::plotscope::workbench::WorkbenchThemeService theme(settings);

    // 默认 light，id 是 string；接口取到的就是实例本身。
    check(theme.currentTheme() == QStringLiteral("light"), "default theme id is light");
    nextpilot::plotscope::workbench::IThemeService *service = &theme;
    check(service->currentTheme() == QStringLiteral("light"), "IThemeService currentTheme");

    int changes = 0;
    QString lastId;
    auto connection = theme.onDidChangeTheme([&](const QString &id) {
        ++changes;
        lastId = id;
    });
    theme.setTheme(QStringLiteral("dark"));
    check(theme.currentTheme() == QStringLiteral("dark"), "setTheme dark");
    check(changes == 1 && lastId == QStringLiteral("dark"), "onDidChangeTheme id");

    // ColorId 对位基准 colors/*.ts（registerColor 注册，IColorTheme.getColor 解析）。
    for (const char *token : {"editor.background", "dropdown.background", "tree.indentGuidesStroke", "focusBorder",
                              "button.foreground", "foreground", "descriptionForeground", "disabledForeground"})
    {
        const QColor color = service->color(QString::fromLatin1(token));
        check(color.isValid() && color != QColor(QStringLiteral("#FF00FF")), "builtin token color valid");
    }

    // 主题服务不再产出第三方选择器：Ribbon/ADS 选择器归绑定器。
    const QString qss = theme.styleSheet();
    check(!qss.contains(QStringLiteral("SARibbonBar")), "theme qss has no SARibbonBar selector");
    check(!qss.contains(QStringLiteral("ads--")), "theme qss has no ADS selector");

    // ---- 基准色表机制断言（ColorRegistry + IColorTheme.getColor）----
    namespace themeApi = nextpilot::plotscope::theme;
    themeApi::ensureBuiltinColors(); // 幂等

    // registerColor 注册 + resolveDefaultColor 按 theme.type 解析（对位 colorUtils.ts:220）。
    themeApi::ColorDefaults custom;
    custom.light = themeApi::ColorValue{QColor(QStringLiteral("#010203"))};
    custom.dark = themeApi::ColorValue{QColor(QStringLiteral("#040506"))};
    themeApi::registerColor("test.custom", custom, "test only");
    const auto lightDefault = themeApi::resolveDefaultColorForScheme(themeApi::ColorScheme::LIGHT, "test.custom");
    const auto darkDefault = themeApi::resolveDefaultColorForScheme(themeApi::ColorScheme::DARK, "test.custom");
    check(lightDefault.has_value() && *lightDefault == QColor(QStringLiteral("#010203")), "resolveDefaultColor light");
    check(darkDefault.has_value() && *darkDefault == QColor(QStringLiteral("#040506")), "resolveDefaultColor dark");

    // 基准真实 ColorId 已注册（1:1 对位 colors/*.ts）。
    check(themeApi::resolveDefaultColorForScheme(themeApi::ColorScheme::DARK, "foreground").has_value(),
          "baseline foreground registered");
    check(themeApi::resolveDefaultColorForScheme(themeApi::ColorScheme::DARK, "editor.background").has_value(),
          "baseline editor.background registered");

    // IColorTheme.getColor：useDefault=false 在未覆盖时返回空（对位 themeService.ts:55）。
    check(!theme.getColor("foreground", false).has_value(), "getColor useDefault=false no override");
    check(theme.getColor("foreground", true).has_value(), "getColor useDefault=true fallback");
    check(!theme.defines("foreground"), "defines false for registry default");

    // 未知 token 哨兵（本仓诊断契约：洋红，一眼可见）。
    check(theme.color(QStringLiteral("no_such_token")) == QColor(QStringLiteral("#FF00FF")),
          "unknown token magenta sentinel");

    QObject::disconnect(connection);
    theme.setTheme(QStringLiteral("light"));
    check(theme.currentTheme() == QStringLiteral("light"), "setTheme light");

    // --- 主题深度项：colorCustomizations 覆盖链（对位 workbench.colorCustomizations）---
    using namespace nextpilot::plotscope::workbench;
    const QString token = QStringLiteral("editor.background");
    const QColor before = theme.color(token);
    IColorCustomizations customizations;
    customizations.insert(token, QStringLiteral("#123456"));
    theme.setColorCustomizations(customizations);
    check(theme.color(token) == QColor(QStringLiteral("#123456")), "colorCustomizations overrides token");
    check(theme.defines(token), "defines true for customized token");
    check(theme.colorCustomizations().value(token) == QStringLiteral("#123456"), "colorCustomizations readback");
    // 清除覆盖后回落原默认色。
    theme.setColorCustomizations(IColorCustomizations{});
    check(theme.color(token) == before, "colorCustomizations cleared falls back to default");

    // --- 主题包注册表（对位 IThemeExtensionPoint + ThemeExtensionRegistry）---
    auto &registry = ThemeExtensionRegistry::instance();
    const QString themeId = QStringLiteral("test.theme.deep");
    registry.deregisterTheme(themeId); // 清残留（进程级单例）
    int registered = 0;
    auto regSub = registry.onDidRegisterTheme()([&](const QString &) { ++registered; });
    IThemeExtensionPoint point;
    point.id = themeId;
    point.label = QStringLiteral("Deep Test");
    point.path = QStringLiteral("themes/deep.json");
    point.uiTheme = nextpilot::plotscope::theme::ThemeTypeSelector::VS_DARK;
    registry.registerTheme(point);
    check(registered == 1, "ThemeExtensionRegistry onDidRegisterTheme");
    check(registry.getThemes().size() >= 1, "ThemeExtensionRegistry getThemes");
    check(registry.getTheme(themeId).has_value(), "ThemeExtensionRegistry getTheme");
    check(registry.getTheme(themeId)->path == QStringLiteral("themes/deep.json"), "theme extension path");
    // 先到者为准：重复注册不覆盖、不发事件。
    IThemeExtensionPoint dup = point;
    dup.path = QStringLiteral("other.json");
    registry.registerTheme(dup);
    check(registered == 1, "duplicate theme register no event");
    check(registry.getTheme(themeId)->path == QStringLiteral("themes/deep.json"), "first registration wins");
    int deregistered = 0;
    auto deregSub = registry.onDidDeregisterTheme()([&](const QString &) { ++deregistered; });
    registry.deregisterTheme(themeId);
    check(deregistered == 1, "ThemeExtensionRegistry onDidDeregisterTheme");
    check(!registry.getTheme(themeId).has_value(), "theme deregistered");
    regSub->dispose();
    deregSub->dispose();

    // --- icon theme 契约结构（对位 IFileIconTheme / IProductIconTheme）---
    IFileIconTheme fileIcons;
    fileIcons.id = QStringLiteral("file-icons.test");
    fileIcons.hasFileIcons = true;
    fileIcons.hasFolderIcons = true;
    check(fileIcons.hasFileIcons && fileIcons.hasFolderIcons, "IFileIconTheme fields");
    IProductIconTheme productIcons;
    productIcons.id = QStringLiteral("product-icons.test");
    check(productIcons.id == QStringLiteral("product-icons.test"), "IProductIconTheme id");

    // --- 文件类型图标：对位 VSCode Seti 的 resource -> 图标映射（getIconClasses）---
    // 扩展名映射（languageIds/fileExtensions）。
    check(WorkbenchThemeService::fileIconIdFor("main.cpp") == QStringLiteral("cpp"), "file icon cpp");
    check(WorkbenchThemeService::fileIconIdFor("header.h") == QStringLiteral("c"), "file icon h -> c");
    check(WorkbenchThemeService::fileIconIdFor("foo.hpp") == QStringLiteral("cpp"), "file icon hpp -> cpp");
    check(WorkbenchThemeService::fileIconIdFor("mod.lua") == QStringLiteral("lua"), "file icon lua");
    check(WorkbenchThemeService::fileIconIdFor("main.py") == QStringLiteral("python"), "file icon python");
    check(WorkbenchThemeService::fileIconIdFor("data.json") == QStringLiteral("json"), "file icon json");
    check(WorkbenchThemeService::fileIconIdFor("README.md") == QStringLiteral("info"), "file icon readme -> info");
    check(WorkbenchThemeService::fileIconIdFor("notes.md") == QStringLiteral("markdown"), "file icon md");
    check(WorkbenchThemeService::fileIconIdFor("cfg.yml") == QStringLiteral("yml"), "file icon yaml -> yml");
    check(WorkbenchThemeService::fileIconIdFor("build.sh") == QStringLiteral("shell"), "file icon shell");
    // 精确文件名优先于扩展名。
    check(WorkbenchThemeService::fileIconIdFor("Makefile") == QStringLiteral("makefile"), "file icon Makefile");
    check(WorkbenchThemeService::fileIconIdFor("CMakeLists.txt") == QStringLiteral("default"),
          "file icon CMakeLists -> default (seti 无 cmake 图标)");
    check(WorkbenchThemeService::fileIconIdFor("/a/b/Dockerfile") == QStringLiteral("docker"), "file icon 取 basename");
    // 未知类型回落 default。
    check(WorkbenchThemeService::fileIconIdFor("blob.unknownext") == QStringLiteral("default"), "file icon default");
    check(WorkbenchThemeService::fileIconIdFor(QString()) == QStringLiteral("default"), "file icon empty -> default");
    // 注：fileIconFor 加载 :/icons 资源，本测试 target 不含 icons.qrc（图标资源随 ps_workbench_browser
    // 进入产品二进制），彩色图标的实际渲染由 GUI 冒烟截图验证，此处只断言映射纯逻辑。
}
