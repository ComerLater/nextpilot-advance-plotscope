// W50-3（IL27DH）右键菜单链路验收：
//   menuId.opaque / menuService.filtersAndOrders / contextMenu.rendersItems / contextMenu.explorerPlace
// 对位基准 platform/actions/common/{actions,menuService}.ts + platform/contextview/browser/{contextView,contextMenuService}.ts。

#include "platform/actions/common/actions.h"
#include "platform/actions/common/menusExtensionPoint.h"
#include "platform/contextkey/browser/contextKeyService.h"
#include "platform/contextview/browser/contextMenuService.h"
#include "platform/contextview/common/contextView.h"

#include <QApplication>
#include <QToolButton>
#include <QVBoxLayout>

#include "doctest_compat.h"

using namespace nextpilot::plotscope::workbench;
namespace ci = nextpilot::plotscope::commands;
namespace base = nextpilot::plotscope::base;
using namespace nextpilot::plotscope::workbench::actions;

namespace {
QApplication &app()
{
    static char arg0[] = "test_context_menu";
    static char *argv[] = {arg0};
    static int argc = 1;
    static QApplication instance(argc, argv);
    return instance;
}
} // namespace

TEST_CASE("menuId.opaque: MenuId 不透明 id + place→MenuId 单表")
{
    (void)app();
    // 对位基准 actions.ts:114/128/141/174 的 new MenuId('...') 不透明值。
    CHECK(MenuId::editorContext() == QStringLiteral("EditorContext"));
    CHECK(MenuId::editorTitleContext() == QStringLiteral("EditorTitleContext"));
    CHECK(MenuId::explorerContext() == QStringLiteral("ExplorerContext"));
    CHECK(MenuId::openEditorsContext() == QStringLiteral("OpenEditorsContext"));
    // 对位基准 menusExtensionPoint.ts:82/93/66 的 place→MenuId 单表。
    CHECK(menuIdForPlace(QStringLiteral("explorer/context")) == MenuId::explorerContext());
    CHECK(menuIdForPlace(QStringLiteral("editor/title/context")) == MenuId::editorTitleContext());
    CHECK(menuIdForPlace(QStringLiteral("editor/context")) == MenuId::editorContext());
    CHECK(menuIdForPlace(QStringLiteral("bogus/place")).isEmpty());
    CHECK(isKnownMenuPlace(QStringLiteral("explorer/context")));
    CHECK_FALSE(isKnownMenuPlace(QStringLiteral("bogus/place")));
}

TEST_CASE("menuService.filtersAndOrders: when 过滤 + compareMenuItems 排序")
{
    (void)app();
    auto &reg = menuRegistry();
    const QString mid = QStringLiteral("__test.menu.filter__");

    // 三个不同 group（基准 compareMenuItems 先按 group localeCompare），各带 order/title。
    RibbonMenuItem a(QStringLiteral("cmd.a"), QStringLiteral("z"), QStringLiteral(""), QVariant(), 2,
                     QStringLiteral("test"));
    a.label = QStringLiteral("A");
    RibbonMenuItem b(QStringLiteral("cmd.b"), QStringLiteral("a"), QStringLiteral("show == true"), QVariant(), 1,
                     QStringLiteral("test"));
    b.label = QStringLiteral("B");
    RibbonMenuItem c(QStringLiteral("cmd.c"), QStringLiteral("a"), QStringLiteral("show == false"), QVariant(), 0,
                     QStringLiteral("test"));
    c.label = QStringLiteral("C");
    auto d1 = reg.appendMenuItem(mid, a);
    auto d2 = reg.appendMenuItem(mid, b);
    auto d3 = reg.appendMenuItem(mid, c);

    ci::ContextKeyService ctx;
    ctx.set(ci::ContextKeyScope::Global, QStringLiteral("show"), true);
    // getMenuActions 对位基准 menuService.ts:39，contextMenuService.ts:91 从 menuId 取菜单项的入口。
    MenuService svc;
    const auto actions = svc.getMenuActions(mid, &ctx);

    // when=false 的 C 不出现；group 'a' < 'z'，故 B 在 A 前。
    REQUIRE(actions.size() == 2);
    CHECK(actions[0].command == QStringLiteral("cmd.b"));
    CHECK(actions[1].command == QStringLiteral("cmd.a"));
}

TEST_CASE("contextMenu.rendersItems: getActions 两项 → ContextView 两项，点击首项 run 1 次")
{
    (void)app();
    int fired = 0;
    struct Delegate final : IContextMenuDelegate
    {
        int *fired;
        QRect getAnchor() const override { return QRect(10, 10, 1, 1); }
        std::vector<base::IAction> getActions() const override
        {
            base::IAction x;

            x.id = QStringLiteral("cmd.x");
            x.text = QStringLiteral("X");
            x.trigger = [this]() { ++(*fired); };
            base::IAction y;
            y.id = QStringLiteral("cmd.y");
            y.text = QStringLiteral("Y");
            return {x, y};
        }
    } delegate;
    delegate.fired = &fired;

    // 对位基准 ContextMenuHandler.render：ActionBar 渲染 delegate.getActions() 为视图项。
    const auto actions = delegate.getActions();
    ContextViewWidget view;
    view.render(actions, AnchorAlignment::LEFT);
    CHECK(view.actionCount() == 2);

    // 触发首项视图按钮（对位点击 → IAction.run）。
    const auto toolButtons = view.findChildren<QToolButton *>();
    REQUIRE(toolButtons.size() == 2);
    toolButtons.first()->click();
    CHECK(fired == 1);
}

TEST_CASE("contextMenu.explorerPlace: explorer/context 声明在 when 满足时可见")
{
    (void)app();
    auto &reg = menuRegistry();
    const QString mid = MenuId::explorerContext();
    RibbonMenuItem item(QStringLiteral("explorer.openWith"), QStringLiteral("navigation"),
                        QStringLiteral("available == true"), QVariant(), 20, QStringLiteral("test"));
    item.label = QStringLiteral("Open With...");
    auto d = reg.appendMenuItem(mid, item);

    ci::ContextKeyService ctx;
    MenuService svc;
    ctx.set(ci::ContextKeyScope::View, QStringLiteral("available"), true);
    auto visible = svc.getMenuActions(mid, &ctx);
    REQUIRE(visible.size() == 1);
    CHECK(visible.first().command == QStringLiteral("explorer.openWith"));
    CHECK(visible.first().label == QStringLiteral("Open With..."));

    ctx.set(ci::ContextKeyScope::View, QStringLiteral("available"), false);
    auto hidden = svc.getMenuActions(mid, &ctx);
    CHECK(hidden.size() == 0);

    // 编辑器页签右键（同一 menuId delegate 通道）：editor/title/context → EditorTitleContext，
    // 声明按 when 过滤出项。对位 issue W50-3 ③目标「编辑器页签右键条目来自 editor/title/context」。
    const QString editorMid = menuIdForPlace(QStringLiteral("editor/title/context"));
    CHECK(editorMid == MenuId::editorTitleContext());
    RibbonMenuItem reopen(QStringLiteral("workbench.action.reopenWithEditor"), QStringLiteral("navigation"),
                          QStringLiteral("activeEditor == true"), QVariant(), 10, QStringLiteral("test"));
    reopen.label = QStringLiteral("Reopen Editor With...");
    auto dr = reg.appendMenuItem(editorMid, reopen);
    ci::ContextKeyService editorCtx;
    editorCtx.set(ci::ContextKeyScope::View, QStringLiteral("activeEditor"), true);
    auto editorVisible = svc.getMenuActions(editorMid, &editorCtx);
    REQUIRE(editorVisible.size() == 1);
    CHECK(editorVisible.first().command == QStringLiteral("workbench.action.reopenWithEditor"));
    editorCtx.set(ci::ContextKeyScope::View, QStringLiteral("activeEditor"), false);
    CHECK(svc.getMenuActions(editorMid, &editorCtx).isEmpty());
}
