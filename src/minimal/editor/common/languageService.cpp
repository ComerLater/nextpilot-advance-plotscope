#include "editor/common/languageService.h"

#include "platform/configuration/common/configuration.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>

#include <algorithm>

namespace nextpilot::plotscope::workbench {

namespace {

constexpr const char *kFilesAssociationsKey = "files.associations";

// 简单 glob：仅支持 '*'（任意段）与 '?'（单字符），大小写不敏感。
// 与 `editorResolverService.cpp` 的同名实现同语义（本仓无 base/common/glob 抽象，
// 基准 `glob.match` 的两个通配符被两个消费点各自承载）。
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

QString basenameOf(const QString &path)
{
    const int slash = qMax(path.lastIndexOf(QLatin1Char('/')), path.lastIndexOf(QLatin1Char('\\')));
    return slash >= 0 ? path.mid(slash + 1) : path;
}

// 对位基准 `getAssociationByPath` 的 filepattern 分支：pattern 含路径分隔符时
// 匹配完整 path，否则只匹配 basename。
bool filepatternMatches(const QString &pattern, const QString &path)
{
    const bool matchOnPath = pattern.contains(QLatin1Char('/')) || pattern.contains(QLatin1Char('\\'));
    return globMatch(pattern, matchOnPath ? path : basenameOf(path));
}

} // namespace

LanguageService::LanguageService(IConfigurationService *configuration) : m_configuration(configuration)
{
    updateMime();
}

LanguageService::~LanguageService() = default;

bool LanguageService::registerLanguage(const ILanguageContribution &def)
{
    if (def.id.isEmpty())
        return false;
    if (m_languages.contains(def.id))
        qWarning() << "LanguageService::registerLanguage: 语言 id 重复声明，后声明者优先:" << def.id;
    else
        m_order.append(def.id);
    m_languages.insert(def.id, def);
    rebuildAssociations();
    fireChanged();
    return true;
}

void LanguageService::unregisterLanguage(const QString &languageId)
{
    if (!m_languages.remove(languageId))
        return;
    m_order.removeAll(languageId);
    rebuildAssociations();
    fireChanged();
}

bool LanguageService::isRegisteredLanguageId(const QString &languageId) const
{
    return !languageId.isEmpty() && m_languages.contains(languageId);
}

QStringList LanguageService::getRegisteredLanguageIds() const { return m_order; }

QStringList LanguageService::getExtensions(const QString &languageId) const
{
    return m_languages.value(languageId).extensions;
}

QStringList LanguageService::getFilenames(const QString &languageId) const
{
    return m_languages.value(languageId).filenames;
}

QString LanguageService::mimeForLanguage(const QString &languageId) const
{
    const ILanguageContribution lang = m_languages.value(languageId);
    if (!lang.mimetypes.isEmpty())
        return lang.mimetypes.first();
    // 对位基准 `updateMime` 的 `|| 'text/x-' + langId` 分支。
    return QStringLiteral("text/x-") + languageId;
}

QString LanguageService::getMimeType(const QString &languageId) const
{
    if (!isRegisteredLanguageId(languageId))
        return QString();
    return mimeForLanguage(languageId);
}

QString LanguageService::getLanguageIdByLanguageName(const QString &languageName) const
{
    if (languageName.isEmpty())
        return QString();
    for (const QString &id : m_order)
        for (const QString &alias : m_languages.value(id).aliases)
            if (alias.compare(languageName, Qt::CaseInsensitive) == 0)
                return id;
    return QString();
}

void LanguageService::rebuildAssociations()
{
    m_associations.clear();
    // 顺序对位基准 LanguagesRegistry：按声明顺序展开，后声明者在同优先级下覆盖先声明者
    // （`getAssociationByPath` 正序遍历 + 直接赋值，等价于后写优先）。
    for (const QString &id : m_order)
    {
        const ILanguageContribution lang = m_languages.value(id);
        const QString mime = mimeForLanguage(id);
        for (const QString &filename : lang.filenames)
        {
            Association a;
            a.id = id;
            a.mime = mime;
            a.filename = filename;
            m_associations.append(a);
        }
        for (const QString &pattern : lang.filenamePatterns)
        {
            Association a;
            a.id = id;
            a.mime = mime;
            a.filepattern = pattern;
            m_associations.append(a);
        }
        for (const QString &extension : lang.extensions)
        {
            Association a;
            a.id = id;
            a.mime = mime;
            a.extension = extension.startsWith(QLatin1Char('.')) ? extension : QLatin1Char('.') + extension;
            m_associations.append(a);
        }
        if (!lang.firstLine.isEmpty())
        {
            Association a;
            a.id = id;
            a.mime = mime;
            a.firstline = lang.firstLine;
            m_associations.append(a);
        }
    }
}

const LanguageService::Association *LanguageService::associationByPath(const QList<Association> &associations,
                                                                       const QString &path) const
{
    if (path.isEmpty())
        return nullptr;
    const QString name = basenameOf(path);
    const Association *filenameMatch = nullptr;
    const Association *filepatternMatch = nullptr;
    const Association *extensionMatch = nullptr;

    // 对位基准 `getAssociationByPath`：filename 精确 > filepattern 最长 > extension 最长。
    for (const Association &a : associations)
    {
        if (!a.filename.isEmpty() && a.filename.compare(name, Qt::CaseSensitive) == 0)
            filenameMatch = &a;
        else if (!a.filepattern.isEmpty() && filepatternMatches(a.filepattern, path))
        {
            if (filepatternMatch == nullptr || a.filepattern.size() > filepatternMatch->filepattern.size())
                filepatternMatch = &a;
        }
        else if (!a.extension.isEmpty() && name.endsWith(a.extension, Qt::CaseInsensitive))
        {
            if (extensionMatch == nullptr || a.extension.size() > extensionMatch->extension.size())
                extensionMatch = &a;
        }
    }
    return filenameMatch ? filenameMatch : (filepatternMatch ? filepatternMatch : extensionMatch);
}

const LanguageService::Association *LanguageService::associationByFirstline(const QList<Association> &associations,
                                                                            const QString &firstLine) const
{
    if (firstLine.isEmpty())
        return nullptr;
    // 对位基准 `getAssociationByFirstline`：先剥 UTF8 BOM，再逐条 `firstLine.match(pattern)`。
    QString text = firstLine;
    if (text.startsWith(QChar(0xFEFF)))
        text.remove(0, 1);
    for (const Association &a : associations)
    {
        if (a.firstline.isEmpty())
            continue;
        const QRegularExpression re(a.firstline);
        if (!re.isValid())
            continue; // 对位基准 `try { new RegExp(...) } catch {}`：坏正则跳过，不抛。
        if (re.match(text).hasMatch())
            return &a;
    }
    return nullptr;
}

QString LanguageService::guessLanguageIdByFilepathOrFirstLine(const QString &path, const QString &firstLine) const
{
    // 三级对位基准 `getAssociations`：用户关联 → 已注册语言 → firstLine。
    if (const Association *hit = associationByPath(m_userAssociations, path))
        return hit->id;
    if (const Association *hit = associationByPath(m_associations, path))
        return hit->id;
    if (const Association *hit = associationByFirstline(m_associations, firstLine))
        return hit->id;
    return QString::fromLatin1(kPlaintextLanguageId);
}

std::unique_ptr<base::IDisposable> LanguageService::onDidChange(std::function<void()> listener)
{
    if (!listener)
        return nullptr;
    const quint64 id = m_nextListenerId++;
    m_listeners.insert(id, std::move(listener));
    return std::make_unique<base::LambdaDisposable>([this, id]() { m_listeners.remove(id); });
}

void LanguageService::fireChanged()
{
    // 遍历副本：监听器内可能再注册/撤销（对位 Event 的分发语义，不改迭代中的容器）。
    const QList<std::function<void()>> snapshot = m_listeners.values();
    for (const auto &listener : snapshot)
        listener();
}

void LanguageService::updateMime()
{
    m_userAssociations.clear();
    if (m_configuration != nullptr)
    {
        const QJsonValue value = m_configuration->getValue(QString::fromLatin1(kFilesAssociationsKey));
        if (value.isObject())
        {
            const QJsonObject associations = value.toObject();
            for (auto it = associations.constBegin(); it != associations.constEnd(); ++it)
            {
                if (!it.value().isString())
                {
                    // 对位基准：非 string 值打 warn 后跳过，不让一条脏值废掉整张表。
                    qWarning() << "LanguageService::updateMime: 忽略 files.associations 的非字符串值:" << it.key()
                               << it.value().type();
                    continue;
                }
                Association a;
                a.id = it.value().toString();
                a.mime = mimeForLanguage(a.id);
                a.filepattern = it.key();
                m_userAssociations.append(a);
            }
        }
    }
    fireChanged();
}

} // namespace nextpilot::plotscope::workbench
