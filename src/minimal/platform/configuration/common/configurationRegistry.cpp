#include "platform/configuration/common/configurationRegistry.h"

#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>

// === ConfigurationScope 7 值 1:1（对位基准 configurationRegistry.ts:193/1235）===
namespace nextpilot::plotscope::configuration {

ConfigurationScope parseScope(const QString &scope)
{
    // 对位基准 parseScope 的 switch + default→WINDOW。用 compare 不区分大小写以兼容
    // contributes 里出现的 "APPLICATION"/"machine-overridable" 等大小写变体。
    const QString s = scope.trimmed();
    if (s.compare(QStringLiteral("application"), Qt::CaseInsensitive) == 0)
        return ConfigurationScope::Application;
    if (s.compare(QStringLiteral("machine"), Qt::CaseInsensitive) == 0)
        return ConfigurationScope::Machine;
    if (s.compare(QStringLiteral("application-machine"), Qt::CaseInsensitive) == 0)
        return ConfigurationScope::ApplicationMachine;
    if (s.compare(QStringLiteral("resource"), Qt::CaseInsensitive) == 0)
        return ConfigurationScope::Resource;
    if (s.compare(QStringLiteral("machine-overridable"), Qt::CaseInsensitive) == 0)
        return ConfigurationScope::MachineOverridable;
    if (s.compare(QStringLiteral("language-overridable"), Qt::CaseInsensitive) == 0)
        return ConfigurationScope::LanguageOverridable;
    return ConfigurationScope::Window; // 含 "window" 与所有未知值（基准 default 分支）。
}

QString configurationScopeToString(ConfigurationScope scope)
{
    switch (scope)
    {
        case ConfigurationScope::Application: return QStringLiteral("application");
        case ConfigurationScope::Machine: return QStringLiteral("machine");
        case ConfigurationScope::ApplicationMachine: return QStringLiteral("application-machine");
        case ConfigurationScope::Window: return QStringLiteral("window");
        case ConfigurationScope::Resource: return QStringLiteral("resource");
        case ConfigurationScope::LanguageOverridable: return QStringLiteral("language-overridable");
        case ConfigurationScope::MachineOverridable: return QStringLiteral("machine-overridable");
    }
    return QStringLiteral("window");
}

ConfigurationStorageLayer storageLayerFor(ConfigurationScope scope)
{
    switch (scope)
    {
        case ConfigurationScope::Application:
        case ConfigurationScope::Machine:
        case ConfigurationScope::ApplicationMachine: return ConfigurationStorageLayer::App;
        case ConfigurationScope::Window: return ConfigurationStorageLayer::Workspace;
        case ConfigurationScope::Resource:
        case ConfigurationScope::LanguageOverridable: return ConfigurationStorageLayer::Document;
        case ConfigurationScope::MachineOverridable:
            // 机器级但可被 workspace/folder 覆盖：本仓无 remote 层，收敛到 workspace 承载。
            return ConfigurationStorageLayer::Workspace;
    }
    return ConfigurationStorageLayer::App;
}

} // namespace nextpilot::plotscope::configuration

namespace nextpilot::plotscope::workbench {

ConfigurationRegistry &ConfigurationRegistry::instance()
{
    static ConfigurationRegistry self;
    return self;
}

IConfigurationNode ConfigurationRegistry::registerConfiguration(const IConfigurationNode &configuration, bool validate)
{
    (void)validate; // 字段白名单校验在 contributes 解析层完成（对位基准 validate 参数语义）。
    m_nodes.push_back(configuration);
    fireSchemaChanged();
    return configuration;
}

void ConfigurationRegistry::registerConfigurations(const QList<IConfigurationNode> &configurations, bool validate)
{
    (void)validate; // 字段白名单校验在 contributes 解析层完成（对位基准 validate 参数语义）。
    for (const IConfigurationNode &node : configurations)
        m_nodes.push_back(node);
    if (!configurations.isEmpty())
        fireSchemaChanged();
}

void ConfigurationRegistry::deregisterConfigurations(const QList<IConfigurationNode> &configurations)
{
    for (const IConfigurationNode &node : configurations)
    {
        for (int i = m_nodes.size() - 1; i >= 0; --i)
            if (m_nodes[i].id == node.id)
                m_nodes.removeAt(i);
    }
    if (!configurations.isEmpty())
        fireSchemaChanged();
}

void ConfigurationRegistry::registerOverrideIdentifiers(const QStringList &identifiers)
{
    for (const QString &id : identifiers)
        if (!m_overrideIdentifiers.contains(id))
            m_overrideIdentifiers.push_back(id);
}

QList<IConfigurationNode> ConfigurationRegistry::getConfigurations() const { return m_nodes; }

QHash<QString, IRegisteredConfigurationPropertySchema> ConfigurationRegistry::getConfigurationProperties() const
{
    QHash<QString, IRegisteredConfigurationPropertySchema> result;
    int order = 0;
    for (const IConfigurationNode &node : m_nodes)
    {
        for (const IConfigurationPropertySchema &prop : node.properties)
        {
            IRegisteredConfigurationPropertySchema registered;
            static_cast<IConfigurationPropertySchema &>(registered) = prop;
            registered.orderRegistered = order++;
            result.insert(prop.key, registered);
        }
    }
    return result;
}

QStringList ConfigurationRegistry::getOverrideIdentifiers() const { return m_overrideIdentifiers; }

std::unique_ptr<base::IDisposable> ConfigurationRegistry::onDidSchemaChange(SchemaChangeCallback callback)
{
    const quint64 id = m_nextCallbackId++;
    m_schemaChangeCallbacks.emplace_back(id, std::move(callback));
    return base::toDisposable([this, id]() {
        for (auto it = m_schemaChangeCallbacks.begin(); it != m_schemaChangeCallbacks.end(); ++it)
            if (it->first == id)
            {
                m_schemaChangeCallbacks.erase(it);
                break;
            }
    });
}

void ConfigurationRegistry::fireSchemaChanged()
{
    // 快照遍历：回调内 dispose 订阅不会使当前迭代失效。
    auto snapshot = m_schemaChangeCallbacks;
    for (const auto &entry : snapshot)
        if (entry.second)
            entry.second();
}

// === 基准 configurationRegistry.ts 自由函数，一比一补齐 ===

QString getConfigurationExperimentName(const QString &key, const std::optional<QString> &experimentName)
{
    return experimentName.value_or(QStringLiteral("config.") + key);
}

QString getConfigurationKeyExperimentName(const QString &key, const std::optional<QString> &experimentName,
                                          const QString &objectKey)
{
    return getConfigurationExperimentName(key, experimentName) + QLatin1Char('.') + objectKey;
}

bool isConfigurationDefaultSourceEquals(const std::optional<ConfigurationDefaultSource> &a,
                                        const std::optional<ConfigurationDefaultSource> &b)
{
    if (!a && !b)
        return true;
    if (!a || !b)
        return false;
    const QString *sa = std::get_if<QString>(&*a);
    const QString *sb = std::get_if<QString>(&*b);
    if (sa || sb)
        return sa && sb && *sa == *sb;
    const auto *ia = std::get_if<IExtensionInfo>(&*a);
    const auto *ib = std::get_if<IExtensionInfo>(&*b);
    return ia && ib && ia->id == ib->id;
}

QStringList overrideIdentifiersFromKey(const QString &key)
{
    QStringList ids;
    // 对位基准 configurationRegistry.ts:1141：先以 OVERRIDE_PROPERTY_PATTERN（自带 ^$ 锚点）
    // 做全键 test，非覆盖键（如 "foo[bar]"）基准直接返回空数组，不做局部匹配。
    static const QRegularExpression overrideRe(OVERRIDE_PROPERTY_PATTERN);
    if (!overrideRe.match(key).hasMatch())
        return ids;
    static const QRegularExpression re(QStringLiteral("\\[([^\\]]+)\\]"));
    QRegularExpressionMatchIterator it = re.globalMatch(key);
    while (it.hasNext())
    {
        const QString id = it.next().captured(1).trimmed();
        if (!id.isEmpty() && !ids.contains(id))
            ids.push_back(id);
    }
    return ids;
}

QString keyFromOverrideIdentifiers(const QStringList &overrideIdentifiers)
{
    QString result;
    for (const QString &id : overrideIdentifiers)
        result += QLatin1Char('[') + id + QLatin1Char(']');
    return result;
}

QVariant getDefaultValue(const QString &type)
{
    const QString t = type.section(QLatin1Char('|'), 0, 0).trimmed();
    if (t == QLatin1String("boolean"))
        return false;
    if (t == QLatin1String("integer") || t == QLatin1String("number"))
        return 0;
    if (t == QLatin1String("string"))
        return QString();
    if (t == QLatin1String("array"))
        return QJsonArray{};
    if (t == QLatin1String("object"))
        return QJsonObject{};
    return QVariant(); // 基准 default: null
}

QHash<QString, IRegisteredConfigurationPropertySchema>
getAllConfigurationProperties(const QList<IConfigurationNode> &configurationNode)
{
    QHash<QString, IRegisteredConfigurationPropertySchema> result;
    for (const IConfigurationNode &node : configurationNode)
    {
        for (const IConfigurationPropertySchema &p : node.properties)
        {
            IRegisteredConfigurationPropertySchema rp;
            static_cast<IConfigurationPropertySchema &>(rp) = p;
            result.insert(p.key, rp);
        }
        const QHash<QString, IRegisteredConfigurationPropertySchema> sub = getAllConfigurationProperties(node.allOf);
        for (auto it = sub.constBegin(); it != sub.constEnd(); ++it)
            result.insert(it.key(), it.value());
    }
    return result;
}

QList<QPair<QString, std::optional<QString>>> getScopes()
{
    QList<QPair<QString, std::optional<QString>>> scopes;
    const QHash<QString, IRegisteredConfigurationPropertySchema> props =
        ConfigurationRegistry::instance().getConfigurationProperties();
    for (auto it = props.constBegin(); it != props.constEnd(); ++it)
    {
        std::optional<QString> scope;
        if (!it.value().scope.isEmpty())
            scope = it.value().scope;
        scopes.append(qMakePair(it.key(), scope));
    }
    // 对位基准 getScopes：额外注入 launch/task 的 RESOURCE 作用域。
    scopes.append(qMakePair(QStringLiteral("launch"), std::optional<QString>(QStringLiteral("resource"))));
    scopes.append(qMakePair(QStringLiteral("task"), std::optional<QString>(QStringLiteral("resource"))));
    return scopes;
}

std::optional<QString> validateProperty(const QString &property, const IRegisteredConfigurationPropertySchema &schema,
                                        const std::optional<QString> &extensionId)
{
    (void)extensionId; // 本仓无 extension unification 白名单（product.defaultChatAgent），客观原因不承载
    (void)schema;      // policy/agentHost 校验依赖本仓无对应子系统，客观原因不承载
    if (property.trimmed().isEmpty())
        return QStringLiteral("Cannot register an empty property");
    static const QRegularExpression overrideRe(OVERRIDE_PROPERTY_PATTERN);
    if (overrideRe.match(property).hasMatch())
        return QStringLiteral("Cannot register '") + property +
               QStringLiteral(
                   "'. This matches property pattern '\\[.*\\]$' for describing language specific editor settings. Use 'configurationDefaults' contribution.");
    if (ConfigurationRegistry::instance().getConfigurationProperties().contains(property))
        return QStringLiteral("Cannot register '") + property +
               QStringLiteral("'. This property is already registered.");
    return std::nullopt;
}

} // namespace nextpilot::plotscope::workbench
