#pragma once

// EditorResolverService（实现）：见 common/editorResolverService.h 的接口定义与基准对位。
// 与 editorService 同构：接口在 services/editor/common，实现在 services/editor/browser。

#include "workbench/services/editor/common/editorResolverService.h"

#include <QHash>
#include <QList>

#include <memory>

namespace nextpilot::plotscope::workbench {

class EditorResolverService final : public IEditorResolverService
{
public:
    bool validate(const ContributesDoc &doc, const QString &owner) const override;
    void declare(const ContributesDoc &doc, const QString &owner) override;
    void undeclare(const QString &owner) override;

    QList<ContributedCustomEditor> allCustomEditors() const override { return m_editors; }
    QList<ContributedCustomEditor> customEditorsOf(const QString &owner) const override;
    QString editorOwner(const QString &viewType) const override;

    std::unique_ptr<base::IDisposable> registerEditor(const QString &viewType, IEditorProvider *provider,
                                                      const QString &owner) override;
    IEditorProvider *providerFor(const QString &viewType) const override;
    QString resolveEditor(const ResourceRef &ref) const override;

private:
    struct ProviderEntry
    {
        IEditorProvider *provider = nullptr; // 借用，不拥有
        QString owner;
        bool disposed = false;
    };

    QList<ContributedCustomEditor> m_editors;
    QHash<QString, ProviderEntry> m_providers; // viewType -> provider + owner
};

} // namespace nextpilot::plotscope::workbench
