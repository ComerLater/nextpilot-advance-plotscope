#pragma once

// A8b-M3-a 第 2 笔：编辑器声明/注册的读回与打开经本服务——工作台不直接持有具体 registry。
// minimal 实现：workbench/services/editor/browser/EditorService（内部转 EditorResolverService）。
// VSCode 对位 `vscode.window.registerCustomEditorProvider` 的消费面 + customEditors 查询。

#include "workbench/common/contributions.h" // IWebviewEditor（纯数据）
#include "platform/instantiation/common/instantiation.h"
#include "platform/commands/common/commands.h"
#include "workbench/common/editor/editorInput.h"

#include <QList>
#include <QString>

class QWidget;

namespace nextpilot::plotscope::workbench {
class Workbench;
}

namespace nextpilot::plotscope::workbench {

class IEditorService
{
public:
    virtual ~IEditorService() = default;

    // 当前声明的全部自定义编辑器（跨 owner，按声明序；IEditorService 读回用）。
    virtual QList<nextpilot::plotscope::workbench::IWebviewEditor> customEditors() const = 0;

    // 资源 → viewType 匹配（selector 的 mime / filenamePattern，priority 降序；
    // 须有运行层 provider 才算命中）。未命中返回空串。
    virtual QString editorViewTypeFor(const workbench::IResourceEditorInput &ref) const = 0;

    // 按 viewType 取 provider（未注册返回 nullptr；借用指针）。
    virtual nextpilot::plotscope::workbench::CustomTextEditorProvider *providerFor(const QString &viewType) const = 0;

    // 打开编辑器内容（VSCode 对位 `IEditorService.openEditor`）：工作台侧实现负责
    // createEditor 转发与中央区摆放；viewType 未注册或 provider 拒开返回 nullptr。
    virtual QWidget *openEditor(const QString &viewType, const workbench::IResourceEditorInput &ref) = 0;

    // 保存指定输入承载的模型。对位 VSCode `IEditorService.save(editors, options)`：
    // 保存语义归 EditorInput（`editorInput.ts:249 save`），服务层只做输入合法性校验并转发。
    // 差异：C++ 无 editors 批量与 options，单输入 save 由命令层取 activeEditor 后传入。
    virtual bool save(const workbench::EditorInputPtr &input) = 0;
    // 另存指定输入到 ref。对位 VSCode `IEditorService.save(..., { saveAs: true })`：
    // 基准另存返回新的 EditorInput（new resource），由工作台替换旧 input；C++ 以
    // EditorInputPtr 承载同一语义：成功返回新输入，失败/取消返回 nullptr。
    virtual workbench::EditorInputPtr saveAs(const workbench::EditorInputPtr &input,
                                             const workbench::IResourceEditorInput &ref) = 0;
};

// 纯接口（无 QObject 基类）：registerSingleton 存接口地址，getService static_cast 恒安全。
} // namespace nextpilot::plotscope::workbench

// 服务标识（对位 VSCode 各服务文件内 Extensions 常量；去 k 前缀）。
namespace nextpilot::plotscope::workbench {
namespace Extensions {
constexpr ::nextpilot::plotscope::instantiation::ServiceIdentifier<::nextpilot::plotscope::workbench::IEditorService>
    EditorService{"editorService"};
} // namespace Extensions
} // namespace nextpilot::plotscope::workbench
