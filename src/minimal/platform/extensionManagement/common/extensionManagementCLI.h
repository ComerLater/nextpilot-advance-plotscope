#pragma once

// 扩展管理命令行，对位 VSCode `src/vs/platform/extensionManagement/common/extensionManagementCLI.ts`
// 的 `ExtensionManagementCLI.listExtensions()`（`--list-extensions` 的判据输出）。
//
// 位置说明：VSCode 按 browser/node 分区放该类；本仓没有 node 概念（单进程 GUI + 一个 headless
// 产品各有入口），因此落在扩展服务的 browser 分区，与 `NativeExtensionLoader` 同目录。
// 本文件只承担 `--list-extensions`：扫描/校验/加载结果逐行打印，供 CI 断言。
//
// 未搬方法（非空壳，见 vscode-alignment 豁免表）：基准 installExtensions / updateExtensions /
// uninstallExtensions 依赖 ExtensionManagementService + gallery（远程扩展市场）与磁盘安装机制，
// 本仓扩展是同进程扫描的原生/declarative 扩展，无 gallery / 无安装通道——造空壳即"形似质不似"，
// 违背铁律，故不预留。root 参数为本仓承载差异（基准从 ExtensionManagementService 取已安装列表）。

#include <QString>

namespace nextpilot::plotscope::workbench {

// 对位基准 listExtensions(showVersions, category?, profileLocation?)：打印 scanned / issue /
// extension 三类明细与汇总行。返回 int 退出码承载基准 Promise<void>（语言差异）；恒返回 0。
// 单条 manifest 校验失败只影响该扩展（记 issue 并跳过），不中断整体输出。
class ExtensionManagementCLI
{
public:
    static int listExtensions(const QString &root, bool showVersions = false, const QString &category = QString());
};

} // namespace nextpilot::plotscope::workbench
