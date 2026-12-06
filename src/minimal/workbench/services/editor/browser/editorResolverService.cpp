#include "workbench/services/editor/browser/editorResolverService.h"

#include <limits>

#include <QDebug>

namespace nextpilot::plotscope::workbench {

using base::IDisposable;

namespace {
// 简单 glob：仅支持 '*'（任意段）与 '?'（单字符），大小写不敏感。
bool globMatch(const QString &pattern, const QString &text)
{
    auto match = [](auto self, int pi, int ti, const QString &p, const QString &t) -> bool {
        while (pi < p.size())
        {
            const QChar pc = p.at(pi);
            if (pc == QLatin1Char('*'))
            {
                if (pi + 1 == p.size())
                    return true;
                for (int k = ti; k <= t.size(); ++k)
                    if (self(self, pi + 1, k, p, t))
                        return true;
                return false;
            }
            if (ti >= t.size())
                return false;
            const QChar tc = t.at(ti);
            const bool ok = (pc == QLatin1Char('?')) || pc.toLower() == tc.toLower();
            if (!ok)
                return false;
            ++pi;
            ++ti;
        }
        return ti == t.size();
    };
    return match(match, 0, 0, pattern, text);
}
} // namespace

bool EditorResolverService::validate(const IExtensionContributions &doc, const QString &owner) const
{
    if (owner.isEmpty())
        return false;
    for (const auto &candidate : doc.customEditors)
        for (const auto &existing : m_editors)
            if (!candidate.viewType.isEmpty() && candidate.viewType == existing.viewType && existing.owner != owner)
            {
                qWarning() << "EditorResolverService::validate: customEditor viewType 已被其他 owner 声明:"
                           << candidate.viewType << "existing=" << existing.owner << "new=" << owner;
                return false;
            }
    return true;
}

void EditorResolverService::declare(const IExtensionContributions &doc, const QString &owner)
{
    if (owner.isEmpty())
        return;
    for (const auto &e : doc.customEditors)
    {
        auto withOwner = e;
        withOwner.owner = owner;
        m_editors.append(withOwner);
    }
}

void EditorResolverService::undeclare(const QString &owner)
{
    for (int i = m_editors.size() - 1; i >= 0; --i)
        if (m_editors.at(i).owner == owner)
            m_editors.removeAt(i);
}

std::unique_ptr<IDisposable> EditorResolverService::registerEditor(const IWebviewEditor &editor,
                                                                   CustomTextEditorProvider *provider)
{
    // 对位 VSCode `registerEditor(globPattern, editorInfo, options, factoryObject): IDisposable`：
    // 一次调用完成 selector 声明 + provider 注册，返回句柄精确撤销这一条。
    const QString &viewType = editor.viewType;
    if (viewType.isEmpty() || provider == nullptr || editor.selector.isEmpty())
        return nullptr;
    // viewType 跨 owner 全局唯一：已声明或已注册一律拒（承载基准的 throw）。
    if (!editorOwner(viewType).isEmpty() || m_providers.contains(viewType))
        return nullptr;

    IWebviewEditor declared = editor;
    declared.owner = editor.owner.isEmpty() ? viewType : editor.owner;
    m_editors.append(declared);
    m_providers.insert(viewType, ProviderEntry{provider, declared.owner, false});

    class Handle final : public IDisposable
    {
    public:
        Handle(EditorResolverService *reg, QString viewType) : m_reg(reg), m_viewType(std::move(viewType)) {}
        void dispose() override
        {
            if (m_reg && !m_viewType.isEmpty())
            {
                m_reg->m_providers.remove(m_viewType);
                for (int i = m_reg->m_editors.size() - 1; i >= 0; --i)
                    if (m_reg->m_editors.at(i).viewType == m_viewType)
                        m_reg->m_editors.removeAt(i);
                m_viewType.clear();
            }
        }

    private:
        EditorResolverService *m_reg;
        QString m_viewType;
    };
    return std::make_unique<Handle>(this, viewType);
}

// 扩展点解析路径：声明已由 declare 写入，这里仅为该 viewType 挂 provider。
std::unique_ptr<IDisposable>
EditorResolverService::registerEditor(const QString &viewType, CustomTextEditorProvider *provider, const QString &owner)
{
    if (viewType.isEmpty() || provider == nullptr || owner.isEmpty())
        return nullptr;
    if (editorOwner(viewType) != owner)
        return nullptr;
    if (m_providers.contains(viewType))
        return nullptr; // 先到者为准
    m_providers.insert(viewType, ProviderEntry{provider, owner, false});

    class Handle final : public IDisposable
    {
    public:
        Handle(EditorResolverService *reg, QString viewType) : m_reg(reg), m_viewType(std::move(viewType)) {}
        void dispose() override
        {
            if (m_reg && !m_viewType.isEmpty())
            {
                m_reg->m_providers.remove(m_viewType);
                m_viewType.clear();
            }
        }

    private:
        EditorResolverService *m_reg;
        QString m_viewType;
    };
    return std::make_unique<Handle>(this, viewType);
}

CustomTextEditorProvider *EditorResolverService::providerFor(const QString &viewType) const
{
    auto it = m_providers.constFind(viewType);
    return it == m_providers.constEnd() ? nullptr : it.value().provider;
}

QString EditorResolverService::resolveEditor(const IResourceEditorInput &ref) const
{
    // priority 降序取第一个「有声明、运行层 provider 在位且 canOpen」的 viewType。
    // 只看 selector 会让 settings 这类声明抢走普通 JSON 文件：它的 selector 是
    // application/json，但 canOpen 只接 settings: URI。
    // 哨兵必须是 int 最小值：-1 会把 priority < -1 的声明（如 settings -10）整段排除。
    QString best;
    int bestPriority = std::numeric_limits<int>::min();
    for (const auto &e : m_editors)
    {
        if (e.priority < bestPriority)
            continue;
        bool hit = false;
        for (const auto &sel : e.selector)
        {
            if (!sel.mime.isEmpty() && sel.mime == ref.mime)
            {
                hit = true;
                break;
            }
            if (!sel.filenamePattern.isEmpty() && globMatch(sel.filenamePattern, ref.resource))
            {
                hit = true;
                break;
            }
        }
        auto *provider = providerFor(e.viewType);
        if (!hit || provider == nullptr || !provider->canOpen(ref))
            continue;
        best = e.viewType;
        bestPriority = e.priority;
    }
    return best;
}

QList<IWebviewEditor> EditorResolverService::customEditorsOf(const QString &owner) const
{
    QList<IWebviewEditor> out;
    for (const auto &e : m_editors)
        if (e.owner == owner)
            out.append(e);
    return out;
}

QStringList EditorResolverService::declaredOwners() const
{
    QStringList out;
    for (const auto &e : m_editors)
        if (!e.owner.isEmpty() && !out.contains(e.owner))
            out.append(e.owner);
    return out;
}

QString EditorResolverService::editorOwner(const QString &viewType) const
{
    for (const auto &e : m_editors)
        if (e.viewType == viewType)
            return e.owner;
    return QString();
}

} // namespace nextpilot::plotscope::workbench
