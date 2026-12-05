#include "PlotEditorContribution.h"

#include "PlotEditorProvider.h"
#include "PlotEditorWidget.h"
#include "platform/actions/common/actions.h"
#include "platform/commands/common/commands.h"
#include "platform/theme/common/colorUtils.h"
#include "platform/theme/common/themeService.h"
#include "workbench/common/contributions.h"
#include "editor/browser/services/contribution.h"
#include "workbench/services/editor/browser/editorResolverService.h"
#include "workbench/services/statusbar/browser/statusbar.h"

#include <QDebug>
#include <QFileDialog>

namespace nextpilot::plotscope::plot {

namespace {
constexpr const char *kOwner = "core.plot";
constexpr const char *kViewType = "workbench.editor.plot";
constexpr const char *kFilenamePattern = "*.psplot";
} // namespace

PlotEditorContribution::PlotEditorContribution(const nextpilot::plotscope::instantiation::ServicesAccessor &accessor)
{
    using namespace nextpilot::plotscope;
    m_registry = accessor.get(workbench::Extensions::EditorResolverService);
    auto *theme = accessor.get(workbench::Extensions::ThemeService);
    if (!m_registry)
        return;

    workbench::IExtensionContributions doc;
    workbench::IWebviewEditor editor;
    editor.viewType = QString::fromLatin1(kViewType);
    editor.displayName = QStringLiteral("Plot");
    workbench::ContributedEditorSelector selector;
    selector.filenamePattern = QString::fromLatin1(kFilenamePattern);
    editor.selector.append(selector);
    editor.priority = 10;
    doc.customEditors.append(editor);

    if (!m_registry->validate(doc, QString::fromLatin1(kOwner)))
        qWarning() << "[PlotEditorContribution] customEditor 声明失败";
    else
        m_registry->declare(doc, QString::fromLatin1(kOwner));

    m_provider = std::make_unique<PlotEditorProvider>(theme);
    m_registration =
        m_registry->registerEditor(QString::fromLatin1(kViewType), m_provider.get(), QString::fromLatin1(kOwner));

    // 绘图语义色：工作台 contrib 直接 registerColor（对位 VSCode debug/testing/chat
    // 内置贡献），不经 toolbox contributes，也不撞 registerExtension 守卫。
    registerColors();

    // 状态栏项走 VSCode 服务契约 addEntry。
    m_statusbar = accessor.get(workbench::Extensions::StatusbarService);
    registerStatusbar();
    registerRibbon();
}

void PlotEditorContribution::dispose()
{
    unregisterColors();
    unregisterRibbon();
    if (m_cursorStatus)
    {
        m_cursorStatus->dispose();
        m_cursorStatus = nullptr;
    }
    if (m_registration)
        m_registration->dispose();
    m_registration.reset();
    m_provider.reset();
    if (m_registry)
        m_registry->undeclare(QString::fromLatin1(kOwner));
}

// 绘图 Ribbon：VSCode 1:1 契约——
//   页/组 = MenuRegistry.registerMenu/registerMenuGroup（展示元数据，不含命令）；
//   按钮 = MenuRegistry.appendMenuItem(MenuId::menubar(pageId), RibbonMenuItem{commandId, group,...})；
//   命令 = commandsRegistry().registerCommand(commandId, handler) → IDisposable。
// 全程不碰老 PlotModule/Intent/Dataset 门面；handler 只作用于当前激活的 PlotEditorWidget。
namespace {
constexpr const char *kRibbonPage = "ribbon.page.plot";

// 一个按钮 = 一条命令 + 一个菜单项；handler 对当前激活绘图页调用方法。
struct PlotAction
{
    const char *id;
    const char *label;
    const char *group;
    const char *icon;
    int order;
    bool large = false;
    bool checkable = false;
    const char *gallery = nullptr;
    // 命令行为：返回 true 表示需要当前 editor，false 表示无 editor 时静默跳过。
    std::function<void(PlotEditorWidget *)> handler;
};

struct PlotChartType
{
    const char *kind;
    const char *label;
    int order;
};
} // namespace

// 绘图语义色 token：名字用 charts.* 前缀对齐 VSCode 官方色卡命名空间，
// 只注册官方 charts.* 没有的 id（官方只有 foreground/lines/red/blue/yellow/orange/green/purple）。
// 网格线色不走新 token——VSCode 官方 charts.lines 就是"图表水平线颜色"（半透明前景，
// 比曲线淡一档），直接复用即可，既 1:1 对齐又不会和数据直线撞色；老 AxesView 注释写
// "plot.grid" 却实际取 charts.lines，正是这种错位。
// 注册走 platform/theme 的公开函数 registerColor（colorRegistry），与 VSCode 内置
// workbench contrib（debug/browser/debugColors.ts、testing/browser/theme.ts 等）一致——
// 它们都是代码里直接 registerColor，不经扩展 contributes 清单。
// 兜底色对齐老 plotting 历史硬编码实色，深浅各给一档。
namespace {
constexpr const char *kChartCursor = "charts.cursor";
constexpr const char *kChartAB = "charts.abMeasure";

using namespace nextpilot::plotscope::theme;

ColorDefaults chartColor(const char *light, const char *dark)
{
    return ColorDefaults{ColorValue{QString::fromLatin1(light)}, ColorValue{QString::fromLatin1(dark)}, std::nullopt,
                         std::nullopt};
}
} // namespace

void PlotEditorContribution::registerColors()
{
    registerColor(QString::fromLatin1(kChartCursor),
                  chartColor("#c77700", "#f2b134"), // 游标/十字线：亮底深橙、暗底亮橙
                  QStringLiteral("Cursor line color in charts."));
    registerColor(QString::fromLatin1(kChartAB), chartColor("#c77700", "#f2b134"), // A-B 测量线：与游标同族
                  QStringLiteral("A-B measurement line color in charts."));
    // 网格线色用官方 charts.lines，不注册 charts.grid——见上方说明。
}

void PlotEditorContribution::unregisterColors()
{
    // deregisterColor 按 id 精确撤销（VSCode ColorRegistry 对位），不留悬挂默认值。
    theme::getColorRegistry().deregisterColor(QString::fromLatin1(kChartCursor));
    theme::getColorRegistry().deregisterColor(QString::fromLatin1(kChartAB));
}

void PlotEditorContribution::registerStatusbar()
{
    if (!m_statusbar)
        return;
    using namespace nextpilot::plotscope;
    workbench::IStatusbarEntry entry;
    entry.text = QStringLiteral("游标: --");
    entry.tooltip = QStringLiteral("当前游标时间");
    entry.extensionId = QStringLiteral("plot");
    m_cursorStatus =
        m_statusbar->addEntry(entry, QStringLiteral("plot.axes.cursor"), workbench::StatusbarAlignment::RIGHT, 20);
    // 游标读数变化时刷新状态栏文本（provider 把各 editor 的回调汇到这里）。
    m_provider->setCursorTimeCallback([this](double t) {
        if (!m_cursorStatus)
            return;
        workbench::IStatusbarEntry updated;
        updated.text = QStringLiteral("游标: %1 s").arg(t, 0, 'f', 3);
        updated.tooltip = QStringLiteral("当前游标时间");
        updated.extensionId = QStringLiteral("plot");
        m_cursorStatus->update(updated);
    });
}

void PlotEditorContribution::registerRibbon()
{
    using namespace nextpilot::plotscope;
    using nextpilot::plotscope::commands::CommandPresentation;
    auto &menus = workbench::menuRegistry();
    auto &commands = commands::commandsRegistry();
    const QString owner = QString::fromLatin1(kOwner);

    // --- 页 + 7 组（对齐老架构的呈现分组，纯展示元数据）---
    menus.registerMenu(QString::fromLatin1(kRibbonPage), QStringLiteral("绘图"), 3, owner);
    struct Group
    {
        const char *id;
        const char *label;
        int order;
    };
    static const Group kGroups[] = {
        {"ribbon.group.plot.figure", "页面", 0},   {"ribbon.group.plot.layout", "布局", 1},
        {"ribbon.group.plot.display", "显示", 2},  {"ribbon.group.plot.tool", "交互", 3},
        {"ribbon.group.plot.playback", "播放", 4}, {"ribbon.group.plot.action", "导出", 5},
        {"ribbon.group.plot.type", "图表类型", 6}, {"ribbon.group.plot.series", "曲线与轴", 7},
    };
    for (const Group &g : kGroups)
        // g.label 是 UTF-8 中文字面量，必须 fromUtf8；fromLatin1 会逐字节解码成乱码。
        menus.registerMenuGroup(QString::fromLatin1(kRibbonPage), QString::fromLatin1(g.id), QString::fromUtf8(g.label),
                                g.order, owner);

    // 当前激活绘图页；无页时命令优雅降级（handler 内自行判空）。
    auto active = [this]() { return m_provider ? m_provider->activeEditor() : nullptr; };

    static const PlotAction kActions[] = {
        // 页面组
        {"plot.page.new", "新建页", "ribbon.group.plot.figure", "plus", 0, true, false, nullptr,
         [](PlotEditorWidget *w) { w->newPage(); }},
        {"plot.page.close", "删除页", "ribbon.group.plot.figure", "trash", 1, true, false, nullptr,
         [](PlotEditorWidget *w) { w->closeCurrentPage(); }},
        {"plot.document.undo", "撤销", "ribbon.group.plot.figure", "undo", 2, false, false, nullptr,
         [](PlotEditorWidget *w) { w->undoDocument(); }},
        // 布局组
        {"plot.layout.2x1", "2×1", "ribbon.group.plot.layout", "grid", 0, true, false, nullptr,
         [](PlotEditorWidget *w) { w->setGridLayout(2, 1); }},
        {"plot.layout.3x2", "3×2", "ribbon.group.plot.layout", "grid", 1, true, false, nullptr,
         [](PlotEditorWidget *w) { w->setGridLayout(3, 2); }},
        {"plot.layout.add", "添加", "ribbon.group.plot.layout", "plus", 2, false, false, nullptr,
         [](PlotEditorWidget *w) { w->addAxes(); }},
        {"plot.layout.remove", "删除", "ribbon.group.plot.layout", "trash", 3, false, false, nullptr,
         [](PlotEditorWidget *w) { w->removeAxes(); }},
        {"plot.layout.splitH", "左右", "ribbon.group.plot.layout", "split_h", 4, false, false, nullptr,
         [](PlotEditorWidget *w) { w->splitHorizontal(); }},
        {"plot.layout.splitV", "上下", "ribbon.group.plot.layout", "split_v", 5, false, false, nullptr,
         [](PlotEditorWidget *w) { w->splitVertical(); }},
        {"plot.layout.pickGrid", "网格…", "ribbon.group.plot.layout", "grid", 6, false, false, nullptr,
         [](PlotEditorWidget *w) { w->pickGridLayout(); }},
        // 显示组
        {"plot.display.grid", "网格", "ribbon.group.plot.display", "grid_lines", 0, false, true, nullptr,
         [](PlotEditorWidget *w) { w->setGridVisible(true); }},
        {"plot.display.box", "边框", "ribbon.group.plot.display", "box", 1, false, true, nullptr,
         [](PlotEditorWidget *w) { w->setBoxVisible(true); }},
        {"plot.display.legend", "图例", "ribbon.group.plot.display", "legend", 2, false, true, nullptr,
         [](PlotEditorWidget *w) { w->setLegendVisible(true); }},
        {"plot.display.autoscale", "重绘", "ribbon.group.plot.display", "plot_refresh", 3, true, false, nullptr,
         [](PlotEditorWidget *w) { w->autoScale(); }},
        // 交互组：三态工具 + 单步缩放/恢复 + A/B + 书签（对齐老 plot.tool/ab/bookmark）
        {"plot.bookmark.add", "标记", "ribbon.group.plot.tool", "marker", 0, false, false, nullptr,
         [](PlotEditorWidget *w) { w->addBookmark(); }},
        {"plot.ab.toggle", "AB", "ribbon.group.plot.tool", "ruler", 1, false, true, nullptr,
         [](PlotEditorWidget *w) { w->toggleAB(); }},
        {"plot.tool.pan", "移动", "ribbon.group.plot.tool", "hand", 2, false, true, nullptr,
         [](PlotEditorWidget *w) { w->setTool(QStringLiteral("pan")); }},
        {"plot.tool.zoomInMode", "放大", "ribbon.group.plot.tool", "zoom_in", 3, false, true, nullptr,
         [](PlotEditorWidget *w) { w->setTool(QStringLiteral("zoomIn")); }},
        {"plot.tool.zoomOutMode", "缩小", "ribbon.group.plot.tool", "zoom_out", 4, false, true, nullptr,
         [](PlotEditorWidget *w) { w->setTool(QStringLiteral("zoomOut")); }},
        {"plot.tool.stepIn", "放大+", "ribbon.group.plot.tool", "zoom_in", 5, false, false, nullptr,
         [](PlotEditorWidget *w) { w->zoomIn(); }},
        {"plot.tool.stepOut", "缩小-", "ribbon.group.plot.tool", "zoom_out", 6, false, false, nullptr,
         [](PlotEditorWidget *w) { w->zoomOut(); }},
        {"plot.tool.reset", "恢复", "ribbon.group.plot.tool", "fit", 7, false, false, nullptr,
         [](PlotEditorWidget *w) { w->resetView(); }},
        {"plot.view.undo", "撤销视图", "ribbon.group.plot.tool", "undo", 8, false, false, nullptr,
         [](PlotEditorWidget *w) { w->undoViewState(); }},
        // 播放组（会话级时间游标，迁入的老 GUI 能力）
        {"plot.play.toggle", "播放/暂停", "ribbon.group.plot.playback", "play", 0, false, false, nullptr,
         [](PlotEditorWidget *w) { w->togglePlay(); }},
        {"plot.play.replay", "回到起点", "ribbon.group.plot.playback", "replay", 1, false, false, nullptr,
         [](PlotEditorWidget *w) { w->setCurrentTime(0.0); }},
        {"plot.play.step", "单步", "ribbon.group.plot.playback", "step", 2, false, false, nullptr,
         [](PlotEditorWidget *w) { w->stepForward(); }},
        {"plot.play.loop", "循环", "ribbon.group.plot.playback", "loop", 3, false, true, nullptr,
         [](PlotEditorWidget *w) { w->setLooping(!w->isLooping()); }},
        // 导出组
        {"plot.screenshot", "截图", "ribbon.group.plot.action", "screenshot", 0, false, false, nullptr,
         [](PlotEditorWidget *w) {
             const QString path =
                 QFileDialog::getSaveFileName(w, QStringLiteral("截图"), QString(), QStringLiteral("PNG (*.png)"));
             if (!path.isEmpty())
                 w->screenshot(path);
         }},
        {"plot.export.png", "导出 PNG", "ribbon.group.plot.action", "export", 1, false, false, nullptr,
         [](PlotEditorWidget *w) {
             const QString path =
                 QFileDialog::getSaveFileName(w, QStringLiteral("导出 PNG"), QString(), QStringLiteral("PNG (*.png)"));
             if (!path.isEmpty())
                 w->exportPng(path);
         }},
        {"plot.export.csv", "导出 CSV", "ribbon.group.plot.action", "export_data", 2, false, false, nullptr,
         [](PlotEditorWidget *w) {
             const QString path =
                 QFileDialog::getSaveFileName(w, QStringLiteral("导出 CSV"), QString(), QStringLiteral("CSV (*.csv)"));
             if (!path.isEmpty())
                 w->exportCsv(path);
         }},
    };

    // 图表类型组（12 种，进 gallery）。
    static const PlotChartType kChartTypes[] = {
        {"timeseries", "时间序列", 0}, {"xy", "XY 曲线", 1},      {"scatter", "散点图", 2},    {"traj3d", "3D 轨迹", 3},
        {"map", "GPS 地图", 4},        {"bar", "柱状图", 10},     {"histogram", "直方图", 11}, {"fft", "频谱 FFT", 12},
        {"surface3d", "3D 曲面", 20},  {"horizon", "地平仪", 30}, {"compass", "罗盘", 31},     {"gauge", "仪表盘", 32},
    };

    auto registerOne = [&](const QString &id, const QString &label, const QString &group, const QString &icon,
                           int order, bool large, bool checkable, const QString &gallery,
                           std::function<void(PlotEditorWidget *)> handler) {
        // 命令元数据（供 Ribbon 取标题/图标 + 命令面板）。
        CommandPresentation meta;
        meta.id = id;
        meta.title = label;
        meta.category = QStringLiteral("绘图");
        meta.icon = icon;
        meta.provider = owner;
        commands.addCommandPresentation(meta);
        // 命令 handler：执行时经 accessor 现取 provider → 当前激活页（不捕获构造期裸指针）。
        auto reg = commands.registerCommand(
            id, [active, handler](const instantiation::ServicesAccessor &, const QVariantMap &) {
                if (PlotEditorWidget *w = active())
                    handler(w);
                return QVariant(true);
            });
        if (reg)
            m_ribbonDisposables.push_back(std::move(reg));
        // 菜单项：menubar/<page> / group / commandId。
        auto item = menus.appendMenuItem(workbench::MenuId::menubar(QString::fromLatin1(kRibbonPage)),
                                         workbench::RibbonMenuItem(id, group, QString(), QVariant(), order, owner,
                                                                   label, icon, id, checkable, large, gallery));
        if (item)
            m_ribbonDisposables.push_back(std::move(item));
    };

    for (const PlotAction &a : kActions)
        registerOne(QString::fromLatin1(a.id), QString::fromUtf8(a.label), QString::fromLatin1(a.group),
                    QString::fromLatin1(a.icon), a.order, a.large, a.checkable,
                    a.gallery ? QString::fromLatin1(a.gallery) : QString(), a.handler);
    for (const PlotChartType &t : kChartTypes)
    {
        const QString kind = QString::fromLatin1(t.kind);
        registerOne(QStringLiteral("plot.type.") + kind, QString::fromUtf8(t.label),
                    QStringLiteral("ribbon.group.plot.type"), QString(), t.order, false, false,
                    QStringLiteral("常用图表"), [kind](PlotEditorWidget *w) { w->setChartType(kind); });
    }

    m_ribbonRegistered = true;
}

void PlotEditorContribution::unregisterRibbon()
{
    if (!m_ribbonRegistered)
        return;
    using namespace nextpilot::plotscope;
    const QString owner = QString::fromLatin1(kOwner);
    // 先按 token 撤销命令与菜单项（VSCode IDisposable 语义）。
    for (auto &d : m_ribbonDisposables)
        if (d)
            d->dispose();
    m_ribbonDisposables.clear();
    // 元数据与页/组展示按 owner 整批撤。
    commands::commandsRegistry().removeCommandPresentations(owner);
    workbench::menuRegistry().removeMenuMetadata(owner);
    m_ribbonRegistered = false;
}

} // namespace nextpilot::plotscope::plot

namespace {

// 自注册 TU：静态对象在加载期把本贡献注册进 workbench（对位 VSCode 的模块副作用导入）。
// 构造函数标 noexcept —— registerWorkbenchContribution2 只是往 registry 塞 descriptor，
// 不抛异常；同时满足 clang-tidy 23 的 bugprone-throwing-static-initialization（静态初
// 始化不可抛），避免在升级后的 CI 上报 finding。
struct PlotPageContributionRegistrar
{
    PlotPageContributionRegistrar() noexcept
    {
        using namespace nextpilot::plotscope;
        workbench::registerWorkbenchContribution2(
            QStringLiteral("core.plot"),
            instantiation::SyncDescriptor<workbench::IWorkbenchContribution>(
                [](const instantiation::ServicesAccessor &a) { return new plot::PlotEditorContribution(a); }),
            workbench::LifecyclePhase::Starting);
    }
};
[[maybe_unused]] const PlotPageContributionRegistrar g_plotPageContributionRegistered;

} // namespace
