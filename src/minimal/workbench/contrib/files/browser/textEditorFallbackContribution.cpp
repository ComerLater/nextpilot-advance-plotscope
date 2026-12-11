#include "textEditorFallbackContribution.h"

#include "explorerFileContrib.h"
#include "workbench/contrib/files/browser/editors/textFileEditorTracker.h"

#include "platform/actions/common/actions.h"         // MenuId::editorContext
#include "platform/contextview/common/contextView.h" // IContextMenuMenuDelegate / Extensions::ContextMenuService
#include "platform/contextkey/browser/contextKeyService.h"
#include "platform/files/common/files.h"
#include "platform/instantiation/common/instantiationService.h"
#include "platform/theme/common/themeService.h"
#include "workbench/services/editor/browser/editorResolverService.h"

#include <QDebug>
#include <QPoint>

namespace nextpilot::plotscope::workbench::files {

namespace {

// 判据探针：一个本地 .txt 资源的形态，等价于用户双击任意没被专门编辑器接管的文件。
// 故意不带 mime —— 只有"按 scheme=file 接管全部本地文件"的 Default 编辑器才算顶替者，
// 按单一后缀/mime 声明的编辑器（.csv/.plt/.raw 等）不参与这条裁决。
nextpilot::plotscope::workbench::IResourceEditorInput probeInput()
{
    nextpilot::plotscope::workbench::IResourceEditorInput probe;
    probe.resource = QStringLiteral("ps.textEditorFallback.probe.txt");
    return probe;
}

} // namespace

bool defaultFileEditorPresent(const EditorResolverService *resolver)
{
    if (!resolver)
        return false;
    const auto editors = resolver->getEditors(probeInput());
    for (const auto &e : editors)
        if (e.priority == EditorPriority::Default)
            return true;
    return false;
}

TextEditorFallbackContribution::TextEditorFallbackContribution(
    const nextpilot::plotscope::instantiation::ServicesAccessor &accessor)
{
    auto *resolver = accessor.get(Extensions::EditorResolverService);
    if (!resolver)
    {
        qWarning() << "files: EditorResolverService 未就绪，内置文本编辑器不装配";
        return;
    }

    // 已有 Default 优先的本地文件编辑器（产品里的 Scintilla）→ 内置文本编辑器让位，
    // 保证一个产品里只有 Scintilla 这一个文本编辑器。
    if (defaultFileEditorPresent(resolver))
        return;

    // 兜底：裸壳（没有 Scintilla 的装配）仍要能双击打开文件。
    // 对位基准 TextFileWorkingCopy：文本读盘经 platform IFileService 注入。
    auto *theme = accessor.get(Extensions::ThemeService);
    auto *ctxMenuSvc = accessor.get(Extensions::ContextMenuService);
    std::function<void(const QPoint &)> editorContextMenuHandler = [ctxMenuSvc](const QPoint &screenPos) {
        if (!ctxMenuSvc)
            return;
        auto &ctx = nextpilot::plotscope::commands::contextKeyService();
        ctx.set(nextpilot::plotscope::commands::ContextKeyScope::View, QStringLiteral("editorWritable"), true);
        struct EditorDelegate final : IContextMenuMenuDelegate
        {
            QPoint screenPos;
            QRect getAnchor() const override { return QRect(screenPos, QSize(1, 1)); }
            QString menuId() const override { return MenuId::editorContext(); }
        } delegate;
        delegate.screenPos = screenPos;
        ctxMenuSvc->showContextMenu(delegate);
    };

    m_provider = std::make_unique<TextEditorProvider>(theme, accessor.get(nextpilot::plotscope::files::kFileService),
                                                      std::move(editorContextMenuHandler));
    m_registration = resolver->registerEditor(fileExplorerTextEditor(), m_provider.get());
    if (!m_registration)
    {
        m_provider.reset();
        qWarning() << "files: 内置文本编辑器 provider 注册失败";
    }
}

TextEditorFallbackContribution::~TextEditorFallbackContribution() = default;

void TextEditorFallbackContribution::dispose()
{
    if (m_registration)
        m_registration->dispose();
    m_registration.reset();
    m_provider.reset();
}

} // namespace nextpilot::plotscope::workbench::files

namespace {

// 自注册 TU：对位基准 files.contribution.ts 里 TextFileEditorTracker 的装配（内置编辑器，
// 不是扩展点声明）。阶段取 BlockRestore，排在所有 BlockStartup 贡献之后，见头注释。
struct TextEditorFallbackContributionRegistrar
{
    TextEditorFallbackContributionRegistrar() noexcept
    {
        using namespace nextpilot::plotscope;
        workbench::registerWorkbenchContribution2(
            QStringLiteral("core.workbench.files.textEditor"),
            [](const instantiation::ServicesAccessor &a) {
                return std::make_unique<workbench::files::TextEditorFallbackContribution>(a).release();
            },
            workbench::WorkbenchPhase::BlockRestore);
    }
};
[[maybe_unused]] const TextEditorFallbackContributionRegistrar g_textEditorFallbackContributionRegistered;

} // namespace
