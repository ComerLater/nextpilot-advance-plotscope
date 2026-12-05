// plotscope-minimal-cli —— minimal headless 入口。
// 对位 VSCode `src/vs/code/node/cli.ts`：入口解析参数并处理 --help/--version，
// 其余进程内命令交给 CliMain（对位 cliProcessMain.ts 的 CliMain）。

#include "cliArgs.h"
#include "cliProcessMain.h"

#include <QCoreApplication>
#include <QTextStream>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    // 两个 CLI 产物共用这份入口，产品名由 PS_PRODUCT_NAME 编译定义注入。
#ifdef PS_PRODUCT_NAME
    QCoreApplication::setApplicationName(QStringLiteral(PS_PRODUCT_NAME));
#else
    QCoreApplication::setApplicationName(QStringLiteral("plotscope-minimal-cli"));
#endif
    QCoreApplication::setApplicationVersion(QStringLiteral(PS_VERSION));

    const auto args = nextpilot::plotscope::code::cli::parseCliArgs(QCoreApplication::arguments());
    if (!args.error.isEmpty())
    {
        QTextStream err(stderr);
        err << args.error << '\n';
        nextpilot::plotscope::code::cli::printCliHelp(err);
        return 2;
    }

    if (args.help)
    {
        QTextStream out(stdout);
        nextpilot::plotscope::code::cli::printCliHelp(out);
        return 0;
    }

    if (args.version)
    {
        QTextStream out(stdout);
        nextpilot::plotscope::code::cli::printCliVersion(out);
        return 0;
    }

    nextpilot::plotscope::code::cli::CliMain process;
    return process.run(args);
}
