#include "workbench/services/editor/browser/editorResolverService.h"

#include <QDebug>
#include <QJsonObject>

#include <algorithm>

namespace nextpilot::plotscope::workbench {

using base::IDisposable;

namespace {
constexpr const char *kEditorAssociationsKey = "workbench.editorAssociations";
constexpr const char *kDefaultEditorId = "default";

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

// 关联设置条目的键形态：有后缀的写成 "*.csv"（同一后缀的所有文件），无后缀写文件全名。
QString associationPatternFor(const QString &resource)
{
    const int slash = qMax(resource.lastIndexOf(QLatin1Char('/')), resource.lastIndexOf(QLatin1Char('\\')));
    const QString name = slash >= 0 ? resource.mid(slash + 1) : resource;
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    if (dot <= 0 || dot == name.size() - 1)
        return name;
    return QLatin1Char('*') + name.mid(dot);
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

QString EditorResolverService::schemeOf(const IResourceEditorInput &ref)
{
    // 显式带 scheme 的资源（settings:、untitled: 等）取前缀；文件路径没有前缀，一律 file。
    const int colon = ref.resource.indexOf(QLatin1Char(':'));
    if (colon <= 0)
        return QStringLiteral("file");
    // Windows 盘符（"D:\..." / "c:/..."）：单字母 + 冒号是驱动器，不是 scheme。
    if (colon == 1 && ref.resource.at(0).isLetter())
        return QStringLiteral("file");
    const QString prefix = ref.resource.left(colon);
    for (const QChar c : prefix)
        if (!(c.isLetterOrNumber() || c == QLatin1Char('+') || c == QLatin1Char('-') || c == QLatin1Char('.')))
            return QStringLiteral("file");
    return prefix.toLower();
}

bool EditorResolverService::selectorMatches(const IWebviewEditor &editor, const IResourceEditorInput &ref)
{
    const QString scheme = schemeOf(ref);
    for (const auto &sel : editor.selector)
    {
        if (!sel.scheme.isEmpty())
        {
            if (sel.scheme.compare(scheme, Qt::CaseInsensitive) == 0)
                return true;
            continue;
        }
        if (!sel.mime.isEmpty() && sel.mime == ref.mime)
            return true;
        if (!sel.filenamePattern.isEmpty() && globMatch(sel.filenamePattern, ref.resource))
            return true;
    }
    return false;
}

QString EditorResolverService::editorAssociationFor(const IResourceEditorInput &ref) const
{
    if (m_configuration == nullptr || ref.resource.isEmpty())
        return QString();
    const QJsonValue value = m_configuration->getValue(QString::fromLatin1(kEditorAssociationsKey));
    if (!value.isObject())
        return QString();
    const QJsonObject associations = value.toObject();
    // 命中多条时取最具体的规则：整条路径相等优先，其次文件名精确，再次通配。
    QString best;
    int bestScore = -1;
    for (auto it = associations.constBegin(); it != associations.constEnd(); ++it)
    {
        if (!it.value().isString() || !globMatch(it.key(), ref.resource))
            continue;
        const bool hasWildcard = it.key().contains(QLatin1Char('*')) || it.key().contains(QLatin1Char('?'));
        const int score = hasWildcard ? 1 : 2;
        if (score > bestScore)
        {
            bestScore = score;
            best = it.value().toString();
        }
    }
    return best;
}

bool EditorResolverService::setEditorAssociation(const QString &filePattern, const QString &editorId)
{
    if (m_configuration == nullptr || filePattern.isEmpty() || editorId.isEmpty())
        return false;
    if (editorId != QLatin1String(kDefaultEditorId) && providerFor(editorId) == nullptr)
        return false;
    const QString key = QString::fromLatin1(kEditorAssociationsKey);
    QJsonObject associations = m_configuration->getValue(key).toObject();
    associations.insert(filePattern, editorId);
    m_configuration->updateValue(key, QJsonValue(associations), ConfigurationTarget::User);
    return true;
}

QString EditorResolverService::resolveWithoutAssociation(const IResourceEditorInput &ref) const
{
    // 与基准同序：default 优先的 customEditor 先接管，builtin 只做兜底，option 不参与。
    QString defaultHit;
    QString builtinHit;
    for (const auto &e : m_editors)
    {
        if (providerFor(e.viewType) == nullptr || !selectorMatches(e, ref))
            continue;
        if (e.priority == EditorPriority::Default && defaultHit.isEmpty())
            defaultHit = e.viewType;
        else if (e.priority == EditorPriority::Builtin && builtinHit.isEmpty())
            builtinHit = e.viewType;
    }
    return defaultHit.isEmpty() ? builtinHit : defaultHit;
}

QString EditorResolverService::resolveEditor(const IResourceEditorInput &ref) const
{
    const QString associated = editorAssociationFor(ref);
    if (!associated.isEmpty())
    {
        // "default" 表示用户显式退回内置编辑器。
        if (associated == QLatin1String(kDefaultEditorId))
        {
            for (const auto &e : m_editors)
                if (e.priority == EditorPriority::Builtin && providerFor(e.viewType) != nullptr &&
                    selectorMatches(e, ref))
                    return e.viewType;
            return QString();
        }
        if (providerFor(associated) != nullptr)
            return associated;
    }
    return resolveWithoutAssociation(ref);
}

QString EditorResolverService::resolveEditor(const IResourceEditorInput &ref, const QString &forceViewType) const
{
    if (forceViewType.isEmpty())
        return resolveEditor(ref);
    // forceOpenAs：跳过关联与优先级，只要该编辑器声明存在、provider 在位、selector 命中即可。
    if (providerFor(forceViewType) == nullptr)
        return QString();
    for (const auto &e : m_editors)
        if (e.viewType == forceViewType && selectorMatches(e, ref))
            return forceViewType;
    return QString();
}

QList<IWebviewEditor> EditorResolverService::getEditors(const IResourceEditorInput &ref) const
{
    // 候选顺序对位基准 `priorityToRank`（editorResolverService.ts:482-497，降序展示）：
    // default(4) → builtin(3) → option(1)。默认编辑器排在兜底编辑器之前，
    // option 只作 `Reopen Editor With...` 的末位备选。
    const auto rank = [](EditorPriority p) {
        switch (p)
        {
            case EditorPriority::Default: return 0;
            case EditorPriority::Builtin: return 1;
            case EditorPriority::Option: break;
        }
        return 2;
    };
    QList<IWebviewEditor> hits;
    for (const auto &e : m_editors)
        if (providerFor(e.viewType) != nullptr && selectorMatches(e, ref))
            hits.append(e);
    std::stable_sort(hits.begin(), hits.end(), [&](const IWebviewEditor &a, const IWebviewEditor &b) {
        return rank(a.priority) < rank(b.priority);
    });
    return hits;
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
