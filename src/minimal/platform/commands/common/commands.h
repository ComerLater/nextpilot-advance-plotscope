#pragma once

// commands.h —— 对位 VSCode src/vs/platform/commands/common/commands.ts。
// 该文件在基准同时定义 ICommandService(commands.ts:22) / CommandMetadata / CommandsRegistry(commands.ts:67)。
// 本仓按管理员 52586169 第1步把 CommandsRegistry.h 并入此处，不另立文件。
// 类名/方法签名保持 PascalCase 不变。

// VSCode `ICommandService` 对位：命令的注册、执行与元数据都在 platform/commands，
// 不再由 workbench 的 ICommands 反向定义（platform 不认识 workbench）。
//
// 命令 = handler（`CommandsRegistry`）+ 展示元数据（同 id 空间）；元数据只描述
// 标题/分类/图标/when/shortcut，供菜单、命令面板、快捷键编辑器读取。

#include "base/common/errors.h"
#include "platform/instantiation/common/instantiation.h"

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantMap>

#include <functional>

namespace nextpilot::plotscope::commands {

using CommandHandler = std::function<nextpilot::plotscope::foundation::Result<QVariant>(const QVariantMap &args)>;

// VSCode `ICommandHandlerDescription`：命令的展示元数据（不是菜单项）。
struct CommandMetadata
{
    QString id;
    QString title;
    QString category;
    QString icon;
    QString when;
    QString shortcut;
    QString provider;
    bool checkable = false; // 切换态按钮（网格/边框/图例/工具模式）
    bool large = false;     // 显式主入口（Ribbon 大按钮）
    QString galleryGroup;   // 非空则进图库，按组名聚合
    std::function<QString()> disabledReason;
};

class ICommandService
{
public:
    virtual ~ICommandService() = default;

    // 返回 false 表示 id 已被占用（先到者为准），调用方据此决定是否覆盖/报错。
    virtual bool registerCommand(const QString &id, CommandHandler handler) = 0;
    virtual bool unregisterCommand(const QString &id) = 0;
    virtual nextpilot::plotscope::foundation::Result<QVariant> executeCommand(const QString &id,
                                                                              const QVariantMap &args) = 0;

    virtual bool addCommandMetadata(const CommandMetadata &metadata) = 0;
    virtual int removeCommandMetadata(const QString &owner) = 0;
    // 返回值指向注册表内部存储，仅在下次 add/removeCommandMetadata 前有效；勿长期持有。
    virtual const CommandMetadata *getCommandMetadata(const QString &id) const = 0;
    virtual QList<CommandMetadata> commandMetadata() const = 0;
};

} // namespace nextpilot::plotscope::commands

// workbench 侧命令面别名（对位 VSCode commands.ts 的 ICommandService：
// 基准无独立 ICommands 类型，本仓历史保留此别名供工作台部件与模块引用，
// 与 commands::ICommandService 是同一接口，不另立第二张命令表）。
namespace nextpilot::plotscope::workbench {
using ICommands = ::nextpilot::plotscope::commands::ICommandService;

// 服务标识（对位 VSCode commands.ts 内 Extensions 常量；去 k 前缀）。
namespace Extensions {
constexpr ::nextpilot::plotscope::instantiation::ServiceIdentifier<::nextpilot::plotscope::commands::ICommandService>
    CommandService{"vscode.commands"};
} // namespace Extensions
} // namespace nextpilot::plotscope::workbench

// 命令唯一注册表（纯数据 + 求值，无 Widgets）。
//
// 契约（D7 / D8 / D15）：
//   - 命令的权威清单只在这里；Ribbon 组、命令面板、上下文菜单、键位、视图标题栏都只是**挂载点**。
//   - `when` 在装载期编译成不可变表达式树并缓存，运行期只求值、不再解析字符串。
//   - 上下文分 Global / Panel / View 三层作用域（见 ContextKeyService），内层覆盖外层。
//   - 解析失败的 when 折成恒假并留 error，调用方把它送进诊断面板，不静默通过。
//
// 命令＝描述 + handler（VSCode 口径）：`contributes.commands` 给描述，
// `registerCommand(id, handler)` 给可执行面；两者同一个 id 空间，缺 handler 即不可执行。
// command 库保持纯契约：不认识业务意图层、不链 contrib、无 Widgets。

#include "base/common/errors.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantMap>

#include <functional>
#include <utility>

#include "platform/contextkey/browser/contextKeyService.h"
#include "platform/contextkey/common/contextkey.h"

namespace nextpilot::plotscope::commands {

// VSCode `CommandsRegistry.registerCommand` 的 handler 形态：入参即 args，返回结果。
using CommandHandler = ::nextpilot::plotscope::commands::CommandHandler;

// VSCode `ICommandHandler`（commands.ts）的 handler 形态：首参是 ServicesAccessor，
// 供 registerAction2 注册的 action.run(accessor, args) 取服务。
using AccessorCommandHandler = std::function<nextpilot::plotscope::foundation::Result<QVariant>(
    const ::nextpilot::plotscope::instantiation::ServicesAccessor &accessor, const QVariantMap &args)>;

class CommandsRegistry
{
public:
    // VSCode `CommandsRegistry.registerCommand`：id → handler，先到者为准；
    // 与描述表共用同一个 id 空间，不再有第二张执行表。
    bool registerCommand(const QString &id, CommandHandler handler);
    // registerAction2 通道：handler 首参为 ServicesAccessor（对位 VSCode ICommandHandler）。
    bool registerCommand(const QString &id, AccessorCommandHandler handler);
    bool unregisterCommand(const QString &id);
    bool hasHandler(const QString &id) const;

    // 组合根注入：执行 accessor handler 时用它构造 ServicesAccessor（对位 VSCode
    // 命令执行时从 InstantiationService 拿 accessor）。旧 CommandHandler 不需要它。
    using AccessorProvider = std::function<::nextpilot::plotscope::instantiation::ServicesAccessor()>;
    void setAccessorProvider(AccessorProvider provider) { m_accessorProvider = std::move(provider); }

    // 只按 handler 执行（VSCode 口径：没注册 handler 的命令不可执行）。
    bool executeById(const QString &id, const QVariantMap &args,
                     nextpilot::plotscope::foundation::Result<QVariant> *out, QString *error) const;

    // 已登记 handler 的 id，排序后返回。
    QStringList commandIds() const;
    bool contains(const QString &id) const { return hasHandler(id); }
    int count() const { return m_handlers.size() + m_accessorHandlers.size(); }

    // 命令展示元数据：与 handler 同 id 空间、同一张命令表的另一半。
    bool addCommandMetadata(const CommandMetadata &metadata);
    int removeCommandMetadata(const QString &owner);
    // 指针指向内部 QList 元素，增删元数据后失效；仅用于即时读取。
    const CommandMetadata *getCommandMetadata(const QString &id) const;
    QList<CommandMetadata> commandMetadata() const { return m_metadata; }

    // 上下文：默认写 Global 层；需要分层时显式给 scope。
    void setContextValue(const QString &key, const QVariant &value);
    void setContextValue(ContextKeyScope scope, const QString &key, const QVariant &value);
    QVariant contextValue(const QString &key) const;
    QHash<QString, QVariant> contextValues() const { return m_context.merged(); }
    // VSCode 对位：命令表不拥有上下文键服务，这里只读回工作台共享的那一份；
    // RawContextKey 的 set/reset 需要可写引用，故另给非常量入口。
    const ContextKeyService &contextKeyService() const { return m_context; }
    ContextKeyService &contextKeyService() { return m_context; }
    void clearContext();

    // 只执行 handler；可见性/条件由 MenuRegistry 的命令元数据在工作台入口求值。
    bool execute(const QString &id, QString *error = nullptr);

    // 缓存证据：累计解析次数 / 缓存条目数。相同 when 串只解析一次。
    quint64 whenParseCount() const { return m_parseCount; }
    int whenCacheSize() const { return m_whenCache.size(); }

    // 菜单/视图的 when 仍是字符串（MenuRegistry 存数据），工作台侧按串取同一份编译结果；
    // 求值一律走 `ContextKeyExpr::evaluate`，局部键用 `ContextKeyService::createOverlay`
    // 叠加——VSCode 没有"表达式 + 键值表"的静态求值入口。
    ContextKeyExpr whenExpr(const QString &source, QString *error = nullptr);

private:
    QHash<QString, CommandHandler> m_handlers;
    QHash<QString, AccessorCommandHandler> m_accessorHandlers;
    AccessorProvider m_accessorProvider;
    QList<CommandMetadata> m_metadata;
    ContextKeyService m_context;
    ContextKeyExpr compileCached(const QString &source, QString *error);
    QHash<QString, ContextKeyExpr> m_whenCache;
    quint64 m_parseCount = 0;
};

// 对位 VSCode `export const CommandsRegistry`：模块级单例，不是服务。
CommandsRegistry &commandsRegistry();

} // namespace nextpilot::plotscope::commands
