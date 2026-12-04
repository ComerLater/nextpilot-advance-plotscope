#pragma once

// 对位 VSCode `vs/platform/extensionManagement/common/extensionManagement.ts:632
// IExtensionManagementService` 的**本地文件系统子集**：getInstalled / install(VSIX) /
// uninstall / getManifest / locate。C++ 承载同步返回（基准 Promise<T>）。
//
// 为什么只落本地子集：本仓扩展是 native/declarative（package.json + C++ 动态库），
// 无 JS 扩展宿主，`IExtensionGalleryService`（远程 marketplace 下载 JS 扩展）对位物
// 不存在且装了也用不了。故 install/update 只走本地 VSIX（本仓 VSIX = 含 package.json
// 的扩展目录），与基准 `installVSIX`（extensionManagementCLI.ts:263）同一条路径——
// 不是空壳，是基准 install 两条路径中本仓可落地的那条。
//
// 合法例外登记见 docs/design/vscode-alignment.md §3.1（本地 VSIX 承载 + 无 gallery）。

#include "workbench/services/extensions/common/extensions.h"

#include <QString>
#include <QStringList>

namespace nextpilot::plotscope::workbench {

// 对位基准 ILocalExtension（本仓用 NativeExtensionCandidate 承载 manifest 信息）。
struct LocalExtension
{
    QString identifier;     // 扩展 id（package.json 的 id）
    QString version;        // manifest.version
    QString location;       // 安装目录绝对路径（对位基准 location.fsPath）
    bool isBuiltin = false; // 本仓由内置 contribution 提供，VSIX 安装的一律 false
};

// 对位基准 IExtensionManagementService 的本地承载子集。
class LocalExtensionManagementService
{
public:
    explicit LocalExtensionManagementService(QString extensionsRoot);

    // 对位 getInstalled(ExtensionType.User, profileLocation?)：扫 root 下已安装扩展。
    QList<LocalExtension> getInstalled() const;

    // 对位 getManifest(vsix: URI)：读 VSIX 目录的 package.json → 候选；非法返回 false。
    bool getManifest(const QString &vsixDir, NativeExtensionCandidate *out) const;

    // 对位 install(vsix, options)：把通过校验的 VSIX 目录安装到 root/<id>。
    // 同名已安装且非 force → 失败（-1 语义由调用方转退出码）。返回安装后的目录，空=失败。
    QString install(const QString &vsixDir, bool force, QString *error = nullptr) const;

    // 对位 uninstall(local, options)：删除已安装扩展目录。返回是否成功。
    bool uninstall(const QString &identifier, QString *error = nullptr) const;

    // 对位 locateExtension 的数据源：某 id 的安装路径（未安装返回空）。
    QString locate(const QString &identifier) const;

    const QString &extensionsRoot() const { return m_root; }

private:
    QString m_root;
};

} // namespace nextpilot::plotscope::workbench
