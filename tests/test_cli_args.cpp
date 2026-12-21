// CLI 产品适配层单测：shouldSpawnCliProcess 判据逐字对位 VSCode cli.ts:33-42。
// 对位基线：VSCode 1.148.0 (661626d0) src/vs/code/node/cli.ts
#include "cliArgs.h"

#include "platform/environment/common/argv.h"

#include <doctest/doctest.h>

namespace nextpilot::plotscope::code::cli {
namespace {

using environment::NativeParsedArgs;

// 每个判据字段单独置真，断言 shouldSpawnCliProcess 返回 true；全空返回 false。
// 逐字覆盖基准 8 字段：install-source / list-extensions / install-extension /
// uninstall-extension / update-extensions / locate-extension / add-mcp / telemetry。
TEST_CASE("cli.args: shouldSpawnCliProcess 无判据字段命中时返回 false")
{
    const NativeParsedArgs args;
    CHECK_FALSE(shouldSpawnCliProcess(args));
}

TEST_CASE("cli.args: shouldSpawnCliProcess 八字段判据逐字对位")
{
    {
        NativeParsedArgs a;
        a.install_source = QStringLiteral("ms-vscode");
        CHECK(shouldSpawnCliProcess(a));
    }
    {
        NativeParsedArgs a;
        a.list_extensions = true;
        CHECK(shouldSpawnCliProcess(a));
    }
    {
        NativeParsedArgs a;
        a.install_extension = {QStringLiteral("some.ext")};
        CHECK(shouldSpawnCliProcess(a));
    }
    {
        NativeParsedArgs a;
        a.uninstall_extension = {QStringLiteral("some.ext")};
        CHECK(shouldSpawnCliProcess(a));
    }
    {
        NativeParsedArgs a;
        a.update_extensions = true;
        CHECK(shouldSpawnCliProcess(a));
    }
    {
        NativeParsedArgs a;
        a.locate_extension = {QStringLiteral("some.ext")};
        CHECK(shouldSpawnCliProcess(a));
    }
    {
        NativeParsedArgs a;
        a.add_mcp = {QStringLiteral("{}")};
        CHECK(shouldSpawnCliProcess(a));
    }
    {
        NativeParsedArgs a;
        a.telemetry = true;
        CHECK(shouldSpawnCliProcess(a));
    }
}

// 回归：本地带参 flag 未登记进基准 OPTIONS 表，其值被 QCommandLineParser 误收进
// positional → folders → workspace root。修复后这些值必须从 folders 剔除，
// 且真实位置参数文件夹不受影响。
TEST_CASE("cli.args: --shot 值不污染 folders")
{
    const CliArgs args =
        parseCliArgs({QStringLiteral("plotscope"), QStringLiteral("--shot"), QStringLiteral("/tmp/out.png")});
    CHECK(args.shot == QStringLiteral("/tmp/out.png"));
    CHECK(args.folders.isEmpty());
}

TEST_CASE("cli.args: 四个本地带参 flag 组合均不污染 folders")
{
    const CliArgs args = parseCliArgs(
        {QStringLiteral("plotscope"), QStringLiteral("--shot"), QStringLiteral("/tmp/out.png"),
         QStringLiteral("--shot-command"), QStringLiteral("data.load"), QStringLiteral("--driver-script"),
         QStringLiteral("/tmp/scene.json"), QStringLiteral("--driver-out-dir"), QStringLiteral("/tmp/driver-out")});
    CHECK(args.shot == QStringLiteral("/tmp/out.png"));
    CHECK(args.shotCommand == QStringLiteral("data.load"));
    CHECK(args.driverScript == QStringLiteral("/tmp/scene.json"));
    CHECK(args.driverOutDir == QStringLiteral("/tmp/driver-out"));
    CHECK(args.folders.isEmpty());
}

TEST_CASE("cli.args: 真实位置参数文件夹保留，本地 flag 值单独剔除")
{
    const CliArgs args = parseCliArgs({QStringLiteral("plotscope"), QStringLiteral("/work/repo"),
                                       QStringLiteral("--shot"), QStringLiteral("/tmp/out.png")});
    CHECK(args.shot == QStringLiteral("/tmp/out.png"));
    REQUIRE(args.folders.size() == 1);
    CHECK(args.folders.first() == QStringLiteral("/work/repo"));
}

TEST_CASE("cli.args: 无本地 flag 时位置参数照常进 folders")
{
    const CliArgs args =
        parseCliArgs({QStringLiteral("plotscope"), QStringLiteral("/work/repo"), QStringLiteral("/work/other")});
    REQUIRE(args.folders.size() == 2);
    CHECK(args.folders[0] == QStringLiteral("/work/repo"));
    CHECK(args.folders[1] == QStringLiteral("/work/other"));
}

} // namespace
} // namespace nextpilot::plotscope::code::cli
