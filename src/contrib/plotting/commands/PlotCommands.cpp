#include "PlotCommands.h"

#include "PlotEditorProvider.h"
#include "PlotEditorWidget.h"

#include "platform/actions/common/actions.h"
#include "platform/commands/common/commands.h"
#include "platform/dialogs/common/dialogs.h"
#include "workbench/common/contributions.h"

namespace nextpilot::plotscope::plot {

namespace {
constexpr const char *kOwner = "core.plot";
constexpr const char *kRibbonPage = "ribbon.page.plot";
// 播放/截图导出不属绘图页：播放把会话级时间游标交给数据页，截图/导出把
// 文件产物交给文件页（页/组容器由 app.skeleton 声明，这里只挂条目）。
constexpr const char *kDataRibbonPage = "ribbon.page.data";
constexpr const char *kFileRibbonPage = "ribbon.page.file";
constexpr const char *kFileGroupExport = "ribbon.group.file.export";
constexpr const char *kFileGroupScreenshot = "ribbon.group.file.screenshot";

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

std::vector<std::unique_ptr<nextpilot::plotscope::base::IDisposable>>
registerPlotRibbon(const nextpilot::plotscope::instantiation::ServicesAccessor &accessor, PlotEditorProvider *provider)
{
    using namespace nextpilot::plotscope;
    std::vector<std::unique_ptr<nextpilot::plotscope::base::IDisposable>> tokens;
    using nextpilot::plotscope::commands::CommandPresentation;
    auto &menus = workbench::menuRegistry();
    auto &commands = commands::commandsRegistry();
    const QString owner = QString::fromLatin1(kOwner);

    // --- 页 + 组（对齐老架构的呈现分组，纯展示元数据）---
    // 绘图页只留绘图语义的组；播放组挂数据页、截图导出组挂文件页（W13）。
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
        {"ribbon.group.plot.type", "图表类型", 4}, {"ribbon.group.plot.series", "曲线与轴", 5},
    };
    for (const Group &g : kGroups)
        // g.label 是 UTF-8 中文字面量，必须 fromUtf8；fromLatin1 会逐字节解码成乱码。
        menus.registerMenuGroup(QString::fromLatin1(kRibbonPage), QString::fromLatin1(g.id), QString::fromUtf8(g.label),
                                g.order, owner);

    // 数据页 · 播放组（order 1，排在 常用 之后、数据源 之前）。
    // 不排在数据源之后：数据源是图库组，SARibbon 的布局按图库面板 sizeHint 估算宽度
    // （远大于它被 setMaximumWidth 夹住后的实绘宽度），排在它后面的组会被推到页外不可见。
    menus.registerMenuGroup(QString::fromLatin1(kDataRibbonPage), QStringLiteral("ribbon.group.plot.playback"),
                            QStringLiteral("播放"), 1, owner);

    // 当前激活绘图页；无页时命令优雅降级（handler 内自行判空）。
    auto active = [provider]() { return provider ? provider->activeEditor() : nullptr; };
    // 导出类命令的文件选择走 IFileDialogService 契约（与 dataload 同一铁律），
    // 原生对话框渲染由组合根注入；headless/测试容器未注册时返回 nullptr。
    auto *dialogs = accessor.get(workbench::Extensions::FileDialogService);

    static const PlotAction kActions[] = {
        // 页面组
        {"plot.page.new", "新建页", "ribbon.group.plot.figure", "newpage", 0, true, false, nullptr,
         [](PlotEditorWidget *w) { w->newPage(); }},
        {"plot.page.close", "删除页", "ribbon.group.plot.figure", "page_close", 1, true, false, nullptr,
         [](PlotEditorWidget *w) { w->closeCurrentPage(); }},
        {"plot.document.undo", "撤销", "ribbon.group.plot.figure", "undo", 2, false, false, nullptr,
         [](PlotEditorWidget *w) { w->undoDocument(); }},
        // 布局组
        {"plot.layout.2x1", "2×1", "ribbon.group.plot.layout", "grid_2x1", 0, true, false, nullptr,
         [](PlotEditorWidget *w) { w->setGridLayout(2, 1); }},
        {"plot.layout.3x2", "3×2", "ribbon.group.plot.layout", "grid_3x2", 1, true, false, nullptr,
         [](PlotEditorWidget *w) { w->setGridLayout(3, 2); }},
        {"plot.layout.add", "添加", "ribbon.group.plot.layout", "axes_add", 2, false, false, nullptr,
         [](PlotEditorWidget *w) { w->addAxes(); }},
        {"plot.layout.remove", "删除", "ribbon.group.plot.layout", "axes_remove", 3, false, false, nullptr,
         [](PlotEditorWidget *w) { w->removeAxes(); }},
        {"plot.layout.splitH", "左右", "ribbon.group.plot.layout", "split_h", 4, false, false, nullptr,
         [](PlotEditorWidget *w) { w->splitHorizontal(); }},
        {"plot.layout.splitV", "上下", "ribbon.group.plot.layout", "split_v", 5, false, false, nullptr,
         [](PlotEditorWidget *w) { w->splitVertical(); }},
        {"plot.layout.pickGrid", "网格…", "ribbon.group.plot.layout", "grid_pick", 6, false, false, nullptr,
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
        {"plot.tool.stepIn", "放大+", "ribbon.group.plot.tool", "zoom_step_in", 5, false, false, nullptr,
         [](PlotEditorWidget *w) { w->zoomIn(); }},
        {"plot.tool.stepOut", "缩小-", "ribbon.group.plot.tool", "zoom_step_out", 6, false, false, nullptr,
         [](PlotEditorWidget *w) { w->zoomOut(); }},
        {"plot.tool.reset", "恢复", "ribbon.group.plot.tool", "fit", 7, false, false, nullptr,
         [](PlotEditorWidget *w) { w->resetView(); }},
        {"plot.view.undo", "撤销视图", "ribbon.group.plot.tool", "undo_view", 8, false, false, nullptr,
         [](PlotEditorWidget *w) { w->undoViewState(); }},
        // 播放组（会话级时间游标，迁入的老 GUI 能力）
        {"plot.play.toggle", "播放/暂停", "ribbon.group.plot.playback", "play", 0, false, false, nullptr,
         [](PlotEditorWidget *w) { w->togglePlay(); }},
        {"plot.play.replay", "回到起点", "ribbon.group.plot.playback", "replay", 1, false, false, nullptr,
         [](PlotEditorWidget *w) { w->setCurrentTime(0.0); }},
        {"plot.play.step", "单步", "ribbon.group.plot.playback", "step_fwd", 2, false, false, nullptr,
         [](PlotEditorWidget *w) { w->stepForward(); }},
        {"plot.play.loop", "循环", "ribbon.group.plot.playback", "loop", 3, false, true, nullptr,
         [](PlotEditorWidget *w) { w->setLooping(!w->isLooping()); }},
        // 导出组（文件页）：截图进「截图」组（与工作台整窗截图同名，故标「绘图截图」区分），
        // PNG/CSV 进「导出」组，排在骨架条目之后。
        {"plot.screenshot", "绘图截图", "ribbon.group.file.screenshot", "screenshot_plot", 1, false, false, nullptr,
         [dialogs](PlotEditorWidget *w) {
             if (!dialogs)
                 return;
             dialogs::ISaveDialogOptions options;
             options.title = QStringLiteral("截图");
             options.filters = QList<dialogs::FileFilter>{{{QStringLiteral("*.png")}, QStringLiteral("PNG 图片")}};
             const std::optional<foundation::URI> picked = dialogs->showSaveDialog(options);
             if (picked && !picked->path().isEmpty())
                 w->screenshot(picked->path());
         }},
        {"plot.export.png", "导出 PNG", "ribbon.group.file.export", "export", 2, false, false, nullptr,
         [dialogs](PlotEditorWidget *w) {
             if (!dialogs)
                 return;
             dialogs::ISaveDialogOptions options;
             options.title = QStringLiteral("导出 PNG");
             options.filters = QList<dialogs::FileFilter>{{{QStringLiteral("*.png")}, QStringLiteral("PNG 图片")}};
             const std::optional<foundation::URI> picked = dialogs->showSaveDialog(options);
             if (picked && !picked->path().isEmpty())
                 w->exportPng(picked->path());
         }},
        {"plot.export.csv", "导出 CSV", "ribbon.group.file.export", "export_data", 3, false, false, nullptr,
         [dialogs](PlotEditorWidget *w) {
             if (!dialogs)
                 return;
             dialogs::ISaveDialogOptions options;
             options.title = QStringLiteral("导出 CSV");
             options.filters = QList<dialogs::FileFilter>{{{QStringLiteral("*.csv")}, QStringLiteral("CSV 数据")}};
             const std::optional<foundation::URI> picked = dialogs->showSaveDialog(options);
             if (picked && !picked->path().isEmpty())
                 w->exportCsv(picked->path());
         }},
    };

    // 图表类型组（12 种，进 gallery）。
    static const PlotChartType kChartTypes[] = {
        {"timeseries", "时间序列", 0}, {"xy", "XY 曲线", 1},      {"scatter", "散点图", 2},    {"traj3d", "3D 轨迹", 3},
        {"map", "GPS 地图", 4},        {"bar", "柱状图", 10},     {"histogram", "直方图", 11}, {"fft", "频谱 FFT", 12},
        {"surface3d", "3D 曲面", 20},  {"horizon", "地平仪", 30}, {"compass", "罗盘", 31},     {"gauge", "仪表盘", 32},
    };

    // 组 → 页：绘图页只收绘图语义组；播放组挂数据页；文件组（截图/导出）挂文件页。
    // 组归属是数据面事实（RibbonMenuItem.group），页只是挂载点，故按组前缀判页。
    auto pageOfGroup = [](const QString &group) -> QString {
        if (group.startsWith(QLatin1String("ribbon.group.file.")))
            return QString::fromLatin1(kFileRibbonPage);
        if (group == QLatin1String("ribbon.group.plot.playback"))
            return QString::fromLatin1(kDataRibbonPage);
        return QString::fromLatin1(kRibbonPage);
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
            tokens.push_back(std::move(reg));
        // 菜单项：menubar/<page> / group / commandId。page 由组归属推出。
        auto item = menus.appendMenuItem(workbench::MenuId::menubar(pageOfGroup(group)),
                                         workbench::RibbonMenuItem(id, group, QString(), QVariant(), order, owner,
                                                                   label, icon, id, checkable, large, gallery));
        if (item)
            tokens.push_back(std::move(item));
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

    return tokens;
}

} // namespace nextpilot::plotscope::plot
