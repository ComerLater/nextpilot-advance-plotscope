#pragma once

// EditorResolverService（实现）：见 common/editorResolverService.h 的接口定义与基准对位。
// 与 editorService 同构：接口在 services/editor/common，实现在 services/editor/browser。

#include "workbench/services/editor/common/editorResolverService.h"
#include "platform/instantiation/common/instantiation.h"

#include <QHash>
#include <QList>

#include <memory>

namespace nextpilot::plotscope::workbench {

class EditorResolverService final : public IEditorResolverService
{
public:
    bool validate(const IExtensionContributions &doc, const QString &owner) const override;
    void declare(const IExtensionContributions &doc, const QString &owner) override;
    void undeclare(const QString &owner) override;

    QList<IWebviewEditor> allCustomEditors() const override { return m_editors; }
    QList<IWebviewEditor> customEditorsOf(const QString &owner) const override;
    QStringList declaredOwners() const override;
    QString editorOwner(const QString &viewType) const override;

    std::unique_ptr<base::IDisposable> registerEditor(const IWebviewEditor &editor,
                                                      CustomTextEditorProvider *provider) override;
    std::unique_ptr<base::IDisposable> registerEditor(const QString &viewType, CustomTextEditorProvider *provider,
                                                      const QString &owner) override;
    CustomTextEditorProvider *providerFor(const QString &viewType) const override;
    QString resolveEditor(const IResourceEditorInput &ref) const override;

private:
    struct ProviderEntry
    {
        CustomTextEditorProvider *provider = nullptr; // 借用，不拥有
        QString owner;
        bool disposed = false;
    };

    QList<IWebviewEditor> m_editors;
    QHash<QString, ProviderEntry> m_providers; // viewType -> provider + owner
};

} // namespace nextpilot::plotscope::workbench

// 服务标识：对位 VSCode `src/vs/workbench/services/editor/common/editorResolverService.ts`
// 的 `IEditorResolverService = createDecorator('editorResolverService')`。
namespace nextpilot::plotscope::workbench {
namespace Extensions {
constexpr ::nextpilot::plotscope::instantiation::ServiceIdentifier<
    ::nextpilot::plotscope::workbench::EditorResolverService>
    EditorResolverService{"editorResolverService"};
} // namespace Extensions
} // namespace nextpilot::plotscope::workbench
