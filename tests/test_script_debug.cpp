// IL0JGB：Lua 脚本调试贡献验收（doctest）。
// 覆盖三件事：
//   1. VSCode 原生 debug 命令 id 由 ScriptDebugContribution 注册（逐字对齐 debugCommands.ts）；
//   2. Ribbon 呈现与菜单项按 owner 登记/撤销（对位 VSCode contributes.commands/menus）；
//   3. Scintilla 编辑器实现 IDebugEditor 调试接缝（断点 1 基 / 当前行 / 暂停行）。
// 命令 id 与接口都是对位基准的公开契约，测试只经公开 API 断言，不碰实现细节。

#include "doctest/doctest.h"

#include "ScriptDebugContribution.h"
#include "ScintillaEditorWidget.h"
#include "platform/actions/common/actions.h"
#include "platform/commands/common/commands.h"
#include "platform/instantiation/common/instantiation.h"
#include "platform/log/common/logService.h"
#include "workbench/common/editor/debugEditor.h"

#include <QApplication>
#include <QFile>
#include <QTemporaryDir>

#include <memory>

namespace {

using namespace nextpilot::plotscope;
using nextpilot::plotscope::instantiation::InstantiationService;
using nextpilot::plotscope::instantiation::ServiceCollection;

class FakeCommandService final : public commands::ICommandService
{
public:
    QVariant executeCommand(const QString &id, const QVariantMap &args) override
    {
        if (id == QStringLiteral("test.echo"))
            return QVariant(args);
        return QVariant();
    }
};

// 进程级命令表是单例；某条命令是否由本 contribution 注册，用注册前后的 hasHandler 差量判定。
// 命令 id 逐字对齐 VSCode debugCommands.ts:72-73 / debugBrowser.ts。
const char *const kDebugCommandIds[] = {
    "workbench.action.debug.start",    "workbench.action.debug.run",           "workbench.action.debug.continue",
    "workbench.action.debug.stepOver", "workbench.action.debug.stepInto",      "workbench.action.debug.stepOut",
    "workbench.action.debug.stop",     "editor.debug.action.toggleBreakpoint",
};

} // namespace

TEST_CASE("script_debug: VSCode debug 命令与 Ribbon 由 contribution 注册并可撤销")
{
    FakeCommandService fake;
    log::LogService log;
    auto collection = std::make_shared<ServiceCollection>();
    commands::ICommandService *commandService = &fake;
    collection->set(workbench::Extensions::CommandService, commandService);
    collection->set(workbench::Extensions::LogService, &log);
    InstantiationService services(collection);

    // 记录注册前状态：命令可能被别的 target 注册过，用差量判定本 contribution 的登记。
    QHash<QString, bool> before;
    for (const char *id : kDebugCommandIds)
        before[QString::fromLatin1(id)] = commands::commandsRegistry().hasHandler(QString::fromLatin1(id));

    {
        contrib::scripting::ScriptDebugContribution contribution(services.accessor());

        for (const char *id : kDebugCommandIds)
        {
            const QString qid = QString::fromLatin1(id);
            CHECK(commands::commandsRegistry().hasHandler(qid));
            const auto *meta = commands::commandsRegistry().getCommandPresentation(qid);
            CHECK(meta != nullptr);
            CHECK(meta->provider == QStringLiteral("core.scriptDebug"));
        }
        // Ribbon 页/组与菜单项按 owner 登记。
        const auto items =
            workbench::menuRegistry().getMenuItems(workbench::MenuId::menubar(QStringLiteral("ribbon.page.script")));
        CHECK(!items.isEmpty());
    }

    // dispose 后：本 contribution 新增的命令被撤销；原本就有的保持原状。
    for (const char *id : kDebugCommandIds)
    {
        const QString qid = QString::fromLatin1(id);
        CHECK(commands::commandsRegistry().hasHandler(qid) == before[qid]);
    }
}

TEST_CASE("script_debug: Scintilla 编辑器实现 IDebugEditor 调试接缝（行号 1 基）")
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    static int argc = 1;
    static char arg0[] = "ps_test_script_debug";
    static char *argv[] = {arg0, nullptr};
    static QApplication app(argc, argv);

    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString path = dir.path() + QStringLiteral("/debug.lua");
    {
        QFile f(path);
        REQUIRE(f.open(QIODevice::WriteOnly));
        CHECK(f.write("local a = 1\nlocal b = 2\nprint(a + b)\n") > 0);
    }
    workbench::IResourceEditorInput ref{path, QStringLiteral("text/x-lua"), QStringLiteral("debug.lua")};
    scintillaeditor::ScintillaEditorWidget editor(nullptr, ref);

    auto *dbg = qobject_cast<workbench::IDebugEditor *>(&editor);
    REQUIRE(dbg != nullptr);
    CHECK(dbg->debugName() == QStringLiteral("debug.lua"));
    CHECK(dbg->debugSource().contains("local a = 1"));

    // 断点 1 基：切第 2 行 → 查询/枚举命中；再切 → 取消。
    CHECK(dbg->toggleBreakpoint(2));
    CHECK(dbg->hasBreakpoint(2));
    CHECK(dbg->breakpoints() == QList<int>{2});
    CHECK(!dbg->toggleBreakpoint(2));
    CHECK(!dbg->hasBreakpoint(2));

    // -1 = 当前光标行：光标置第 3 行起点（offset 24）→ 切断点命中第 3 行。
    editor.send(SCI_GOTOPOS, 24);
    CHECK(dbg->toggleBreakpoint(-1));
    CHECK(dbg->hasBreakpoint(3));

    // 暂停行 1 基高亮，0 清除；两次调用不抛错。
    dbg->setDebugLine(3);
    dbg->setDebugLine(0);
}
