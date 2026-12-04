#pragma once

// commands.h —— 对位 VSCode src/vs/platform/commands/common/commands.ts。
// 该文件在基准同时定义 ICommandService(commands.ts:22) / ICommandMetadata / CommandsRegistry(commands.ts:67)。
// 本仓按管理员 52586169 第1步把 CommandsRegistry.h 并入此处，不另立文件。
// 类名/方法签名保持 PascalCase 不变。

// VSCode `ICommandService` 对位：命令的注册、执行与元数据都在 platform/commands，
// 不再由 workbench 的 ICommands 反向定义（platform 不认识 workbench）。
//
// 命令 = handler（`CommandsRegistry`）+ 展示元数据（同 id 空间）；元数据只描述
// 标题/分类/图标/when/shortcut，供菜单、命令面板、快捷键编辑器读取。

#include "base/common/errors.h"
#include "base/common/lifecycle.h"
#include "platform/instantiation/common/instantiation.h"

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantMap>

#include <functional>
#include <memory>
#include <variant>

namespace nextpilot::plotscope::commands {

// 对位基准 `ICommandHandler = (accessor, ...args) => R`：handler 直接返回值，抛异常即失败。
// C++ 同步承载：返回 QVariant（成功值；invalid 对位基准 undefined），失败抛 std::exception。
// 基准无 Result 包装（见 src/vs/platform/commands/common/commands.ts:31）。
using CommandHandler = std::function<QVariant(const QVariantMap &args)>;

// VSCode `ICommandHandlerDescription`：命令的展示元数据（不是菜单项）。
struct ICommandMetadata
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

// 对位基准 `ICommandService.executeCommand<R>(commandId, ...args): Promise<R | undefined>`
// （commands.ts:22-27、workbench/services/commands/common/commandService.ts:52）。
// C++ 无 Promise，同步承载为返回 QVariant：成功是有效值；未注册/异常返回 invalid
// QVariant（对位 reject/undefined），异常经 foundation::onUnexpectedError 上报。
// 注册归 CommandsRegistry（模块级单例，基准同口径），元数据/when 都不在服务接口上。
class ICommandService
{
public:
    virtual ~ICommandService() = default;

    virtual QVariant executeCommand(const QString &id, const QVariantMap &args) = 0;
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
    CommandService{"commandService"};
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
using AccessorCommandHandler = std::function<QVariant(
    const ::nextpilot::plotscope::instantiation::ServicesAccessor &accessor, const QVariantMap &args)>;

// 一次注册 = 一个带 token 的条目（对位 VSCode `LinkedList<ICommand>` 的节点）。
// token 让 dispose 只摘本次注册，不误伤同一 id 的其他注册者——这是"多个扩展注册
// 同一 id"能安全共存的关键（VSCode `removeFn()` 对位）。
struct CommandEntry
{
    quint64 token = 0;
    std::variant<CommandHandler, AccessorCommandHandler> handler;
};

class CommandsRegistry
{
public:
    // VSCode `CommandsRegistry.registerCommand`：返回 IDisposable，后注册插链表头，
    // 执行时取头（后注册优先）。dispose 只摘本次注册的那一条（按 token），链表空
    // 才删 key。与描述表共用同一个 id 空间，不再有第二张执行表。
    //
    // 句柄所有权：返回 std::unique_ptr<IDisposable>。忽略返回值 = 常驻注册
    // （LambdaDisposable 析构不调 dispose，对位 TS 的不 dispose 即一直有效）。
    // 想覆盖/撤销时用返回的句柄：新注册自动生效，dispose 恢复上一注册者。
    std::unique_ptr<::nextpilot::plotscope::base::IDisposable> registerCommand(const QString &id,
                                                                               CommandHandler handler);
    // registerAction2 通道：handler 首参为 ServicesAccessor（对位 VSCode ICommandHandler）。
    std::unique_ptr<::nextpilot::plotscope::base::IDisposable> registerCommand(const QString &id,
                                                                               AccessorCommandHandler handler);

    // 兼容入口：按 id 整批撤销（历史调用点仍用；新代码优先用返回句柄精确撤销）。
    bool unregisterCommand(const QString &id);
    bool hasHandler(const QString &id) const;

    // 组合根注入：执行 accessor handler 时用它构造 ServicesAccessor（对位 VSCode
    // 命令执行时从 InstantiationService 拿 accessor）。旧 CommandHandler 不需要它。
    using AccessorProvider = std::function<::nextpilot::plotscope::instantiation::ServicesAccessor()>;
    void setAccessorProvider(AccessorProvider provider) { m_accessorProvider = std::move(provider); }

    // 只按 handler 执行（VSCode 口径：没注册 handler 的命令不可执行）。
    // 对位基准 `_tryExecuteCommand`（commandService.ts:92-105）：返回链表头的结果；
    // 未注册或抛异常返回 invalid QVariant，并用 QString* 带回诊断消息（C++ 承载）。
    QVariant executeById(const QString &id, const QVariantMap &args, QString *error = nullptr) const;

    // 读面（对位 VSCode getCommand / getCommands）：
    //   getCommand(id)：当前生效的 handler（链表头），无则 nullptr；指针在下次注册/撤销后失效。
    //   getCommands()：所有已注册 handler 的 id，排序后返回。
    const CommandEntry *getCommand(const QString &id) const;
    QStringList getCommands() const;
    QStringList commandIds() const { return getCommands(); }
    bool contains(const QString &id) const { return hasHandler(id); }
    int count() const;

    // 注册事件（对位 VSCode onDidRegisterCommand）：新注册写入链表头时同步触发。
    // 返回订阅句柄；dispose 退订。忽略返回值 = 订阅常驻。
    using RegisterListener = std::function<void(const QString &id)>;
    std::unique_ptr<::nextpilot::plotscope::base::IDisposable> onDidRegisterCommand(RegisterListener listener);

    // 命令展示元数据：与 handler 同 id 空间、同一张命令表的另一半。
    bool addCommandMetadata(const ICommandMetadata &metadata);
    int removeCommandMetadata(const QString &owner);
    // 指针指向内部 QList 元素，增删元数据后失效；仅用于即时读取。
    const ICommandMetadata *getCommandMetadata(const QString &id) const;
    QList<ICommandMetadata> commandMetadata() const { return m_metadata; }

    // 只执行 handler（对位基准：命令表不求值 when、不持有上下文）。
    // 可见性/条件由命令元数据在工作台入口经 contextKeyService() 求值。
    bool execute(const QString &id, QString *error = nullptr);

private:
    // 状态单独放在 shared_ptr：句柄捕获的是 state 而非 this，栈上 CommandsRegistry
    // 析构后句柄仍安全（dispose 只作用于 state）。对位 VSCode 模块级单例的生命周期。
    struct State
    {
        QHash<QString, QList<CommandEntry>> commands; // id → 注册链表，头 = 当前生效
        quint64 nextToken = 1;
        QList<std::pair<quint64, RegisterListener>> registerListeners;
    };
    std::shared_ptr<State> m_state = std::make_shared<State>();

    AccessorProvider m_accessorProvider;
    QList<ICommandMetadata> m_metadata;

    std::unique_ptr<::nextpilot::plotscope::base::IDisposable>
    addEntry(const QString &id, std::variant<CommandHandler, AccessorCommandHandler> handler);
};

// 对位 VSCode `export const CommandsRegistry`：模块级单例，不是服务。
CommandsRegistry &commandsRegistry();

} // namespace nextpilot::plotscope::commands
