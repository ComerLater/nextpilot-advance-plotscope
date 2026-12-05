// LuaEngine 在 Workbench Contribution 目标里的独立验收（doctest）：commands 通道 + 沙箱白名单。
// 编辑器接缝验收已迁到 test_script_debug.cpp（ICodeEditor 接缝 + DebugModel），本测试只验引擎。
#include "doctest/doctest.h"

#include "LuaEngine.h"
#include "platform/commands/common/commands.h"

#include <QVariant>
#include <QVariantMap>

namespace {

using nextpilot::plotscope::commands::ICommandService;

class FakeCommandService final : public ICommandService
{
public:
    // 对位基准 ICommandService：只有 executeCommand（注册归 CommandsRegistry 单例）。
    // 成功返回有效 QVariant；不支持的命令返回 invalid（对位 Promise.reject/undefined）。
    QVariant executeCommand(const QString &id, const QVariantMap &args) override
    {
        if (id == QStringLiteral("test.echo"))
            return QVariant(args);
        return QVariant();
    }
};

} // namespace

TEST_CASE("lua_engine: commands 通道与沙箱白名单")
{
    FakeCommandService commands;
    nextpilot::plotscope::script::LuaEngine engine(commands);

    CHECK(engine.runString(QStringLiteral("local r = app.call('test.echo', {x = 1}); assert(r.x == 1)").toUtf8()));
    CHECK(engine.runString(QStringLiteral("assert(string.format('%d', 3) == '3')").toUtf8()));
    CHECK(engine.runString(QStringLiteral("assert(table.concat({'a','b'}, '-') == 'a-b')").toUtf8()));
    CHECK(engine.runString(QStringLiteral("assert(math.floor(2.9) == 2)").toUtf8()));

    CHECK(!engine.runString(QStringLiteral("io.open('/tmp/ps-lua-sandbox')").toUtf8()));
    CHECK(!engine.runString(QStringLiteral("os.execute('true')").toUtf8()));
    CHECK(!engine.runString(QStringLiteral("loadfile('/tmp/ps-lua-sandbox')").toUtf8()));
    CHECK(!engine.runString(QStringLiteral("package.loaded").toUtf8()));
    CHECK(!engine.runString(QStringLiteral("debug.traceback()").toUtf8()));
    CHECK(!engine.runString(QStringLiteral("coroutine.create(function() end)").toUtf8()));
}
