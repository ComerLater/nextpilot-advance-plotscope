#include "platform/extensionManagement/common/extensionManagementCLI.h"

#include "extensions.h"
#include "extensionsScannerService.h"

#include <cstdio>

namespace nextpilot::plotscope::workbench {

// 对位基准 listExtensions(showVersions, category?)：本仓以扫描根为输入（承载差异），
// showVersions 控制是否输出 version 段，category 预留给按类别过滤（当前扩展无 category 元数据）。
int ExtensionManagementCLI::listExtensions(const QString &root, bool showVersions, const QString &category)
{
    (void)category; // 本仓扩展 manifest 暂无 category 元数据，过滤为空操作（非丢弃语义）。
    const NativeScanReport report = scanNativeExtensions(root);
    for (const QString &dir : report.scannedDirs)
        std::printf("scanned %s\n", qPrintable(dir));
    for (const ParseIssue &issue : report.issues)
        std::printf("issue %s: %s\n", qPrintable(issue.keyPath), qPrintable(issue.message));
    // 对位基准 showVersions：为真时输出 version= 段；为假时省略（基准 listExtensions 行为）。
    for (const NativeExtensionCandidate &cand : report.candidates)
    {
        const QString ver = showVersions ? QStringLiteral(" version=%1").arg(cand.version) : QString();
        if (!cand.hasNative)
        {
            std::printf("extension %s%s kind=declarative\n", qPrintable(cand.identifier), qPrintable(ver));
            continue;
        }
        // 加载结果即为"能不能用"判据：role 全匹配且 probe 通过才打 role-ok。
        const NativeLoadResult loaded = loadNativeProvider(cand.mainFilePath, cand.native.providers);
        if (loaded.error.isEmpty())
        {
            for (const NativeProvider &p : loaded.providers)
                std::printf("extension %s%s kind=native provider=%s role-ok\n", qPrintable(cand.identifier),
                            qPrintable(ver), qPrintable(p.providerId));
        }
        else
        {
            std::printf("extension %s%s kind=native load-error: %s\n", qPrintable(cand.identifier), qPrintable(ver),
                        qPrintable(loaded.error));
        }
    }
    std::printf("extensions: %d candidates: %d issues: %d\n", static_cast<int>(report.scannedDirs.size()),
                static_cast<int>(report.candidates.size()), static_cast<int>(report.issues.size()));
    return 0;
}

} // namespace nextpilot::plotscope::workbench
