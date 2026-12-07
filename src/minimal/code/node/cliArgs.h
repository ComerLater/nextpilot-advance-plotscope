#pragma once

// CLI 参数解析：对位 VSCode `NativeParsedArgs` / `parseCLIProcessArgv`。
// 选项声明集中在这里，`cli_main.cpp` 只消费解析结果，不维护选项分支。

#include <QString>
#include <QStringList>
#include <QTextStream>

namespace nextpilot::plotscope::code::cli {

struct CliArgs
{
    bool help = false;
    bool version = false;
    bool listExtensions = false;
    bool status = false;
    bool contributions = false;
    bool smoke = false; // GUI 专属：建窗、跑一轮事件循环后退出
    bool mcp = false;   // GUI 入口专属：startup 后进入 MCP stdio 循环（不起窗口）
    bool verbose = false;
    QString extensionsDir;
    QStringList folders;         // 位置参数：工作区文件夹（缺省当前目录）
    QString contributedFlag;     // 命中贡献命令时记录的 --flag（见 workbench/common/cliCommands.h）
    QStringList contributedArgs; // 贡献命令 --flag 之后、下一个 --option 之前的位置参数
    QString error;
};

CliArgs parseCliArgs(const QStringList &arguments);
void printCliHelp(QTextStream &out);
void printCliVersion(QTextStream &out);

} // namespace nextpilot::plotscope::code::cli
