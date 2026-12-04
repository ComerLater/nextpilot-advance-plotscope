# src/minimal 深度审计 + 清零行动计划（基准 661626d0）

> 判据（用户 2026-12-05 铁律）：minimal 必须是可用简化工作台，含 VSCode 通用基础功能；
> 所有模块按 VSCode 基准的**目录结构 + 契约**重建，删自造简化物，重新接上。
> 合法例外**仅**：ads / SARibbon / 语言差异(C++ vs TS) / 代码风格 / 破坏 headless。
> 深度复杂、暂时用不上的不搬。对接 ads/ribbon 只能是门面转发或类继承，不破坏基准。
>
> 方法：4 维度独立取证（platform+base / workbench 核心 / contrib+services / 基础功能完备性），
> 逐项按基准原文复核，**推翻此前"owner 保留 / 声明层结构差异 / 审计误报 / 业务基底"等挡箭牌**。
> 基准 HEAD 已核 `/tmp/vscode-1148` = `661626d0`。

## 一、总览

| 分层                     | 项数 | 处置                                                                                                                                                                                       |
| ------------------------ | ---- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| A 类：真违规、本轮清零   | 6    | 立即按基准重建/归位                                                                                                                                                                        |
| B 类：真违规、深水区分批 | 5    | 列行动计划，逐批重构                                                                                                                                                                       |
| C 类：合法例外/此前误判  | 5    | 明确排除，登记依据（`scoreFuzzy`、`StorageService`、`CommandPalette`/f1 经用户裁定否决豁免已重构；`SyntaxHighlighter`/`ps_native_abi` 搬家 contrib；search/debug 建骨架；以上均移出 C 类） |
| 缺失基础功能             | 3    | 1 项本轮补、2 项"不搬"                                                                                                                                                                     |

---

## 二、A 类：真违规，本轮清零

| #   | 本仓现状                                                                                                                                                                             | 基准原文                                                                                                                                                 | 违规                    | 清零动作                                                                                                                                                                                                                                           |
| --- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | -------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| A1  | `workbench/common/contributions.h` 是 301 行**合并体**：IWorkbenchContribution/Registry(对位) + Contributed*/IExtensionContributions/ParseResult/parseContributes(声明层) 混在一文件 | `contributions.ts` 只有 IWorkbenchContribution/Registry/WorkbenchPhase；`IExtensionContributions` 在 `extensions.ts:251`；`parseContributes` 全库 0 命中 | 合并体 + 基准无同名函数 | 声明层契约从 contributions.h 迁到 `workbench/common/` 基准对位文件（`IExtensionContributions` 已在 extensions.ts 对位物），contributions.h 只留 Registry 骨架；`parseContributes` 更名/归位到其归属模块（见 B1，深水区）——**本轮先做目录归位部分** |
| A2  | `platform/markers/common/markers.h` 只有 MarkerSeverity/severityFromLevel，缺 `IMarkerService`                                                                                       | `platform/markers/common/markerService.ts:161 MarkerService implements IMarkerService`；接口 `IMarkerService` 在 markers.ts:23                           | 缺失基础服务            | 新建 `platform/markers/common/markerService.h`，按基准契约建 `IMarkerService`(getStatistics/changeOne/changeAll/remove/read/onMarkerChanged) + `IMarkerData`/`MarkerStatistics`/`IResourceMarker`，C++ 轻量实现，接 markerService 服务标识         |
| A3  | `markersView.cpp` 订阅 `Workbench::messageAppended`(LogService) 当诊断源，`reloadFromLog()` 遍历 log                                                                                 | 基准 Problems 视图数据源是 `IMarkerService.read()/onMarkerChanged`                                                                                       | 形式空壳、名实不符      | markersView 改订阅 `IMarkerService`，从 marker 数据渲染；保留 log 兜底仅当无 marker 源时（headless 兼容）                                                                                                                                          |
| A4  | `configurationScope` 三值（此前裁定"功能裁剪"）                                                                                                                                      | 基准 `ConfigurationScope` 在 configurationRegistry.ts:193 六值域                                                                                         | 契约裁剪                | 保持三值映射 app/ws/doc 三层持久化（属语言/存储差异，补值会成空壳）——**本轮不补值**，仅在 configurationRegistry.h 注释登记基准六值对照                                                                                                             |
| A5  | `IConfigurationRegistry` 未在 configurationRegistry.h 定义                                                                                                                           | `configurationRegistry.ts:86 IConfigurationRegistry`                                                                                                     | 契约缺                  | 在 configurationRegistry.h 补 `IConfigurationRegistry` 接口（registerConfiguration/registerConfigurations/registerOverrideIdentifiers），对位基准（轻量，headless 可链）                                                                           |
| A6  | `IQuickAccessRegistry`/`QuickAccessRegistry`/`IQuickAccessProviderDescriptor` 未建                                                                                                   | `quickAccess.ts:182/224/242` 三契约                                                                                                                      | 契约缺                  | 在 quickAccess.h 补三契约骨架（对位基准方法名），CommandPalette 保留为 C++ 承载（基准无此类，此前取证确认）                                                                                                                                        |

---

## 三、B 类：真违规，深水区分批（列行动计划）

| #   | 本仓现状                                                                                                                | 基准原文                                                                                                                                                                                                       | 违规              | 分批方案                                                                                                                                                                                                                                                                                                                                                                                   |
| --- | ----------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| B1  | `IExtensionContributions`/`Contributed*`/`ParseResult`/`parseContributes` 全在 contributions.h，`parseContributes` 自造 | `IExtensionContributions`=extensions.ts:251；其余声明强类型分散在 views/actions/statusbar/configurationRegistry；无 parseContributes                                                                           | 合并体 + 自造函数 | **批次 B1**：把 contributes 声明层按基准拆到各对位文件，`parseContributes` 改为基准形态（extension 描述解析，归 `extensions` 层），全消费者重接。牵动 9+ contrib 模块，单独一批                                                                                                                                                                                                            |
| B2  | `base/common/event.h` 的 `Subscription` 只是 typedef；`Event<T>`/`Emitter` 契约全缺                                     | `event.ts:46 Event<T>` / `:1170 Emitter<T>`                                                                                                                                                                    | 自造简化物        | **批次 B2**：按基准重建 Event/Emitter/DisposableStore 契约骨架（C++ 用 std::function + QMetaObject::Connection 承载），保留 Subscription 作为 C++ 形式别名但不得造基准没有的机制                                                                                                                                                                                                           |
| B3  | `base/common/errors.h` 自造 `Result`/`Error{code,message}`                                                              | `errors.ts:15 ErrorHandler` / `:226 CancellationError` / `:131 getErrorCode`                                                                                                                                   | 自造简化物        | ✅ 完成：errors.h 纯 ErrorHandler 家族；Result 物理迁出 minimal → `contrib/common/result.h`（只服务 contrib 业务层，后续逐模块重构）。命令契约按基准 1:1：`executeCommand→QVariant`、失败 `onUnexpectedError`+invalid（对位 Promise.reject/undefined），handler 抛异常表达失败。build 292/292 + ctest 32/32 通过                                                                           |
| B4  | `base/browser/ui/actionbar/actionbar.h` 把有状态 ActionBar 改成 static QAction 工厂，create/update/dispose 不对位       | `actionbar.ts:67` ActionBar extends Disposable/IActionRunner：push/pull/clear/hasAction/getAction/getContainer/dispose + onDidRun/onWillRun/onDidBlur/onDidCancel（**基准无 length/isEmpty**，原审计描述有误） | 自造简化物        | ✅ 完成：ActionBar 重建为有状态类（QObject + QPointer 账本），契约 push/pull/clear/hasAction/getAction/getContainer/dispose + willRun/didRun/didBlur/didCancel 信号，1:1 对齐基准真实方法名；三处使用者重接（titlebar 账本成员、viewPane 分栏账本、workbench 快捷键脱离误用直接 new QAction）。QAction parent 归宿主、QPointer 防悬垂（Qt 承载）。build 39/39 + ctest 32/32 通过；**本批** |
| B5  | `notification.h` 自造第二套 `Severity`(丢 Ignore)，`base/common/severity.h` 已有正确版                                  | `notification.ts` `export import Severity = BaseSeverity`                                                                                                                                                      | 自造简化物        | ✅ 完成：`notification.h` 改为 `#include "base/common/severity.h"` + `using foundation::Severity`，第二套定义已删，含 Ignore 完整四值；平台目录无残留。B3/B5 同批提交 `38c9cb27`，B4 提交 `21b361ca`，均已推送                                                                                                                                                                             |

---

## 四、C 类：合法例外 / 此前误判（明确排除）

| 项                                                  | 判定      | 依据                                                                                                                                                                                                                                                                                                                   |
| --------------------------------------------------- | --------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| ~~`scoreFuzzy` 两参~~ → 已否决豁免                  | 已重构    | 用户裁定否决豁免。基准 `fuzzyScorer.ts:25` 实为四参 `scoreFuzzy(target,query,queryLower,allowNonContiguousMatches)`；本仓原两参且顺序颠倒，已按基准对齐签名/顺序/参数语义（`queryLower` 预小写缓存、`allowNonContiguousMatches` 连续约束），调用点+测试全改，ctest 32/32。详见 `minimal-c-class-exemptions.md` 第 1 项 |
| `StatusBarItem`                                     | 排除      | 基准扩展 API 层 `window.createStatusBarItem` 返回类型就叫 StatusBarItem，本仓对位 API 层                                                                                                                                                                                                                               |
| `IconRegistry`                                      | 排除      | 基准 `iconRegistry.ts:104` 真实存在，非自造                                                                                                                                                                                                                                                                            |
| ~~`StorageService` 实现类~~ → 已否决豁免            | 已重构    | 用户裁定否决：按基准建 `AbstractStorageService` 抽象基类 + `IStorage` 后端 + `FileStorage`，`StorageService` 改为子类只实现 5 个 abstract 钩子；通用逻辑下沉，无消费者机制建骨架+注释标明范围。build+ctest 32/32。详见 `minimal-c-class-exemptions.md` 第 4 项                                                         |
| `IDescriptor`/`SingletonServiceDescriptor`          | 排除      | C++ 类型擦除必需（headless 实例化容器），基准用 any+结构化类型，纯语言差异                                                                                                                                                                                                                                             |
| `SettingsEditorWidget`                              | 排除      | Qt QWidget 承载（基准 SettingsEditor2 自管 DOM），语言差异                                                                                                                                                                                                                                                             |
| ~~`CommandPalette`~~ → 已否决豁免                   | 已重构    | 用户裁定否决"聚成单类"。命令面板改为 `MenuId.CommandPalette` 贡献点收集（对位 getGlobalCommandPicks），所有命令来源补齐贡献，新增命令不改面板文件。build+ctest 32/32。详见 `minimal-c-class-exemptions.md` 第 7 项                                                                                                     |
| ~~f1 分支 MenuId.CommandPalette~~ → 已否决豁免      | 已落地    | 用户裁定否决。`registerAction2` 消费 f1，`appendMenuItem(MenuId.CommandPalette, {command, when})`；MenuId 新增 commandPalette()。命令面板从该菜单收集→贡献有消费者。详见第 8 项                                                                                                                                        |
| `SyntaxHighlighter`/`ps_native_abi`                 | 排除+搬家 | 用户同意豁免但要求搬家。已移到 `src/contrib/common`，消费者改裸名 include + include root，架构守卫通过                                                                                                                                                                                                                 |
| Search / debug 契约骨架；scm/terminal/notebook/chat | 部分落地  | 用户"部分留下"（lua 需求）：`ISearchService`/`IDebugService` 骨架 1:1 契约名 + 注释标明范围，search.fileSearch 接命令面板 % 为真实消费者；DAP 全套/引擎不建空实现。scm/terminal/notebook/chat 仍不搬                                                                                                                   |

---

## 五、缺失基础功能判定

| 项                                                                       | 判定                | 说明                                                                                                            |
| ------------------------------------------------------------------------ | ------------------- | --------------------------------------------------------------------------------------------------------------- |
| `IMarkerService` / MarkerService                                         | **必须补（A2/A3）** | 基准 `workbench.common.main.ts` registerSingleton，Problems 视图基础数据源，轻量可链                            |
| Search 视图                                                              | 不搬                | 活动栏第四视图，但完整搜索需 TextSearch 引擎+ripgrep SDK，属深度复杂；命令面板已覆盖"快速打开文件/命令"基础诉求 |
| undoRedo/progress/decorations/label/contextView/list/quickInput 服务家族 | 不搬（逐个评估）    | quickInput 已由 CommandPalette 承载；其余为编辑器/列表深度机制，minimal 无对应实体，补则空壳                    |

---

## 六、行动计划（分批，每批双配置 build + ctest 32/32 + preflight 双scope）

| 批    | 内容                                                                                     | 风险 | 状态                           |
| ----- | ---------------------------------------------------------------------------------------- | ---- | ------------------------------ |
| A-1   | A2/A3：新建 markerService.h + IMarkerService 契约 + 注册；markersView 接真实 marker 源   | 中   | ✅ 完成（b829bd85）            |
| A-2   | A5/A6：configurationRegistry.h 补 IConfigurationRegistry；quickAccess.h 补三契约骨架     | 低   | ✅ 完成（b829bd85）            |
| A-3   | A1 目录部分：contributions.h 声明层归位（Registry 骨架独立，声明契约移 extensions 对位） | 高   | ✅ 完成（与 B1 合并）          |
| B1    | 声明层按基准拆分 + parseContributes 归位                                                 | 高   | ✅ 完成                        |
| B2    | lifecycle.h 按基准重建 Disposable/toDisposable/DisposableStore 家族                      | 高   | ✅ 完成（b829bd85）            |
| B3-B5 | base 层自造简化物按基准重建（ErrorHandler、ActionBar、Severity 去重）                    | 高   | ✅ 完成（B3/B5 前批，B4 本批） |
| 验    | 全量验证 + 提交推送 Gitee 分支（不合并）                                                 | —    | 进行中                         |

### A1/B1 归位实况（2026-12-05）

- 声明层从 `workbench/common/contributions.h`（301 行合并体）拆出到
  `workbench/services/extensions/common/extensionContributions.h/.cpp`；
  `contributions.h/.cpp` 只留 IWorkbenchContribution/Registry 骨架（111/147 行）。
- 归位目标未用 `platform/extensions`（基准位置）的原因：声明层耦合 Ribbon 承载类型
  （`UiAction`/`ActivityItem`/`ThemeTokenSpec`/`IStatusbarEntry` 在 editor/workbench 层），
  搬到 platform 会跨层倒挂——属 C++ 承载语言差异，保留 workbench 层。
- 契约名对齐基准 `extensions.ts`：ContributedCommand→`ICommand`、ContributedMenuItem→`IMenu`、
  ContributedViewContainer→`IViewContainer`、ContributedView→`IView`、ContributedColor→`IColor`、
  ContributedCustomEditor→`IWebviewEditor`；Ribbon 描述符/ContributedStatus/EditorSelector 属豁免保留。
- 自造函数 `parseContributes` → `parseManifestContributes`（基准 manifest.contributes 解析对位，
  C++ 承载语言差异）；`ParseResult`/`ParseIssue` 为解析实现返回类型，基准无公开对位，属语言差异保留。

原则：每批可独立验证、可回滚；基准先行的注释写 `vs/<path>:<line>`；不拿登记例外回避 A/B 类对齐。
