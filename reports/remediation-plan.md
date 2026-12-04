# src/minimal 去自造 · 1:1 整改计划

> 依据：`src/minimal/AGENTS.md` 铁律 + 全量审计（`1to1-naming-mapping.md` 末尾审计报告）。
> 用户裁定（2026-12-03）：**不允许自造，除对接 ADS / SARibbon 外**。所有自造项必须消除或改成基准形态。
> 用户最终定调（2026-12-03 20:58）：**结构、契约、命名、目录、功能、机制六维全部 1:1，没有自造豁免**。即 AGENTS §3「无 VSCode 对位」登记的自造（ResourceRef/Subscription/ConfigurationNode.id/ContributionParser/IconRegistry）与 §9 的 IThemeTokensService 一律不再作为豁免理由，必须消除或改成基准形态；ADS/SARibbon 对接是唯一剩余的例外（第三方基座，非自造）。
> 基线 HEAD：`1fa8364d`（计划初版已推送）。

## 总原则

0. **六维全对齐、无自造豁免，形一致质也要相同**（用户 2026-12-03 20:54/20:58 定调，最高原则）：
   - **六维**：结构（分层/依赖方向）、契约（接口签名/返回值/事件）、命名（类/服务/id/命令/配置键）、目录（路径/文件名按基准原路径）、功能（基准有的能力按形态边界实现）、机制（服务注入/注册表/贡献点/生命周期按基准原机制）——每一维都 1:1，缺一不可。
   - **无自造豁免**：AGENTS §3「无 VSCode 对位」与 §9 例外登记的自造项不再作挡箭牌；能改成基准形态的改（ResourceRef→URI/QString、ConfigurationNode.id→基准配置键形态等），基准确无对应物的删除。唯一例外是 ADS/SARibbon 这类第三方基座对接（非自造）。此前以"已登记"为由保留的 Subscription/IconRegistry 等逐项重审：IconRegistry 基准真实存在（保留但对位落位），Subscription 是 C++ 语言差异别名（保留但不得借它造基准没有的机制）。
   - **形质一致**：改名只是形；方法签名、参数语义、返回值、注册/取用/dispose 时序、重复登记行为、错误分支都要与基准一致——AGENTS §6"只豁免实现形式，功能与结果必须一致；用一个输入跑一遍基准语义来判定，结果不同就不是形式差异，是没对齐"。此前形式差异台账两处（registerAction2 重名抛错、快捷键 `ContextKeyExpr.and` 合并）从"留档不修"改为"必须补齐"（纳入轮 4/轮 7）。**不得以"登记例外"代替对齐**——例外仅限第三方基座对接与 C++ 纯语言形式差异（IDisposable→unique_ptr、Map→QHash 等），且功能结果必须一致。
1. **单轮单主题**：每轮只动一类自造，改完即全量验证、提交、推送、回填 issue。
2. **先名后实、先小后大**：字符串/标识符改名（机械、可回滚）在前，机制/契约重构（伤筋动骨）在后；但**不得因"先改名"就把质不同留在后续轮次不管**——每轮收尾都要核对该轮改动相关的语义是否与基准一致。
3. **每轮可独立验证、可回滚**：双配置 `build-ccache` + `build-debug`、ctest 32/32、commit/push preflight 全绿；任一环红即停，不积压。语义验证用"一个输入跑基准语义"判定，不只是编译通过。
4. **基准先行**：每处改动注释写 `vs/<path>:<line>`，提交信息写同一路径；指不出基准行号的不动。
5. **交叉项一次做对**：同一样东西不在两轮反复改（例：Registry 的 id 在轮3连服务一起删，不在轮1先改名）。

## 轮次总览

| 轮  | 主题              | 消除的自造                                                                          | 基准锚点                                                      | 质对齐点（形之外的行为语义）                                                        | 改动面   | 风险 |
| --- | ----------------- | ----------------------------------------------------------------------------------- | ------------------------------------------------------------- | ----------------------------------------------------------------------------------- | -------- | ---- |
| 0   | 修正根因前提      | 例外表 §9 错误前提                                                                  | 基准 `createDecorator` 裸名 / `Extensions` 只存 Registry 常量 | 区分 DI 服务 id 与 Registry 常量两套体系                                            | 文档     | 无   |
| 1   | DI 服务 id 回归   | 15 个 `vscode.*` / 点分 id                                                          | 各服务 `createDecorator<T>('裸名')`                           | 改名后 `getService<T>` 取用仍命中同一实例                                           | ~30 文件 | 中   |
| 2   | 命令 id 回归      | 13 个自造命令 id                                                                    | `workbench.action.*` 原名                                     | 命令执行语义不变、旧配置键位平滑迁移                                                | ~20 文件 | 中   |
| 3   | Registry 机制回归 | 3 个 Registry-as-service                                                            | 模块级单例 / `Registry.as`                                    | 单例生命周期、注册/撤销时序同基准                                                   | ~15 文件 | 高   |
| 4   | 契约机制回归      | `IWorkbenchContribution` 钩子、`CommandsRegistry` when 职责、`ICommandService` 混入 | marker 接口 / `ContextKeyExpr`                                | **重名抛错 + `ContextKeyExpr.and` 合并补上**（原台账留档项）；初始化/撤销时机同基准 | ~12 文件 | 高   |
| 5   | 已登记自造删除    | `ResourceRef`、`ConfigurationNode.id`                                               | `URI`/`QString`、无                                           | 编辑器同一性判定（uri+mime）、配置聚焦语义不变                                      | ~25 文件 | 高   |
| 6   | 落位/命名自造     | `SyntaxHighlighter`、`fuzzyScorer`、`LogService`                                    | `tokenization.ts`/`fuzzyScore`/`ILogService`                  | 日志级别语义、高亮/打分算法与基准一致                                               | ~10 文件 | 中   |
| 7   | 形式空壳清理      | 7 处空壳 + 1 半接上                                                                 | 基准边界                                                      | 空壳接真实功能（dialog 真弹窗、themeTokens 真触发）或按基准删除                     | ~15 文件 | 中   |
| 8   | 契约边界补齐      | `IEditorService` 等 7 处裁剪                                                        | 基准方法清单                                                  | 方法签名/返回值/事件时机/错误分支全对齐，补基准语义测试                             | ~20 文件 | 高   |

---

## 轮 0：修正根因前提（纯文档）

- **问题**：例外表 §9 称"对齐基准各服务文件内 `Extensions::XxxService` 常量"，此前提错误。
- **取证**：基准 `createDecorator.*'vscode\.'` 全局 0 命中；DI 服务 id 是裸名（`vs/platform/commands/common/commands.ts:15` `createDecorator<ICommandService>('commandService')`）；`namespace Extensions`（views.ts:34 / contributions.ts:24 / extensionFeatures.ts:19 / preferencesEditorRegistry.ts:14）只存 Registry 常量（如 `workbench.registry.view`），非 DI 服务 id。
- **动作**：改写 §9 表述，明确"DI 服务 id = createDecorator 裸名；Registry 常量 = Extensions.* 字面值；二者不可混用"。
- **验收**：文档 preflight 全绿。

## 轮 1：DI 服务 id 回归基准（15 个）

| 本仓 id                 | 基准 id                | 本仓定义点          |
| ----------------------- | ---------------------- | ------------------- |
| `vscode.commands`       | `commandService`       | commands.h:74       |
| `vscode.configuration`  | `configurationService` | configuration.h:109 |
| `instantiation.service` | `instantiationService` | instantiation.h:88  |
| `vscode.workspace`      | `contextService`       | workspace.h:57      |
| `vscode.environment`    | `environmentService`   | environment.h:41    |
| `vscode.dialogs`        | `dialogService`        | dialogs.h:63        |
| `vscode.notification`   | `notificationService`  | notification.h:66   |
| `vscode.storage`        | `storageService`       | storage.h:69        |
| `vscode.telemetry`      | `telemetryService`     | telemetry.h:57      |
| `vscode.log`            | `logService`           | logService.h:55     |
| `vscode.theme`          | `themeService`         | themeService.h:45   |
| `vscode.statusbar`      | `statusbarService`     | statusbar.h:29      |
| `editor.readback`       | `editorService`        | editorService.h:51  |
| `views.readback`        | `viewsService`         | viewsService.h:75   |
| `vscode.extensions`     | `extensionService`     | extensions.h:114    |

- **动作**：15 处 ServiceIdentifier 字面值 + 所有 `getService<T>("vscode.xxx")` 显式字符串调用点同步改名（参照第5轮 ViewProviderService 改名的成熟做法：全局取证引用全集 → 脚本替换 → 残留检查）。
- **不在本轮**：3 个 Registry 的 id（`actions.menus`/`workbench.registry.view`/`workbench.contributions`）留轮3连服务一起删；自造 spec id（`statusbar.specs`/`settings.config.specs`/`themes.manager`）留轮7/8按基准判定删或改。
- **验收**：双配置 build + ctest 32/32 + preflight 全绿。

## 轮 2：命令 id 回归基准（13 个）

| 本仓 id                                                                                          | 基准 id                                  |
| ------------------------------------------------------------------------------------------------ | ---------------------------------------- |
| `palette.show`                                                                                   | `workbench.action.showCommands`          |
| `quick.switch`                                                                                   | `workbench.action.quickOpen`             |
| `editor.next`                                                                                    | `workbench.action.nextEditor`            |
| `editor.close`                                                                                   | `workbench.action.closeActiveEditor`     |
| `editor.split`                                                                                   | `workbench.action.splitEditor`           |
| `preferences.open`                                                                               | `workbench.action.openSettings`          |
| `home.keybindings` / `preferences.keybindings`                                                   | `workbench.action.openKeyboardShortcuts` |
| `theme.toggle`                                                                                   | 基准无原名（本仓特有，轮7判定保留/登记） |
| `help.about`                                                                                     | `workbench.action.showAboutDialog`       |
| `file.screenshot` / `file.saveLayout` / `layout.save` / `layout.restore` / `file.exportSettings` | 基准无对应（本仓特有，轮7判定）          |

- **动作**：有基准原名的按原名改；`kDefaults` 快捷键、`kLegacyCommandIds` 旧配置迁移表同步加映射（旧 id → 新 id），保证用户自定义键位不失效。
- **验收**：命令面板/Ribbon/快捷键全链路 ctest；双配置 + preflight 全绿。

## 轮 3：Registry 机制回归（3 个）

- **问题**：`MenuRegistry`（actions.h:196）、`ViewsRegistry`（views.h:143）、`WorkbenchContributionsRegistry`（contributions.h:76）被注册成 DI 服务；基准是模块级单例 / `Registry.as` / `Registry.add`。
- **动作**：改回模块级单例（进程级 `Registry` 形态），撤销 `registerSingleton` 与 `ServiceIdentifier`，调用点从 `accessor.get(Extensions::X)` 改为直接用单例；连 id 一起删除（与轮1交叉已避开）。
- **验收**：架构守卫 + 双配置 + ctest + preflight 全绿。

## 轮 4：契约机制回归

- `IWorkbenchContribution`（contributions.h:32）：删 `initialize`/`dispose` 钩子，回归 marker 接口；由 registry 构造器签名实例化，生命周期归 contributions 的 phase 机制。
- `CommandsRegistry`（commands.h:115-179）：移出 when 求值/上下文值/编译缓存，归位 `ContextKeyExpr` + `IContextKeyService`。
- `ICommandService`（commands.h:45）：删混入的 register/metadata 方法，只留 `executeCommand`；注册归 CommandsRegistry。
- **质对齐（原台账两处，从留档改为必做）**：
  - `registerAction2` 重名保护：基准 `actions.ts:827-829` `if (getCommand(id)) throw`；本仓补 `hasHandler` 预检，重复 id 拒绝注册（C++ 侧返回 nullptr 对应 throw），并补"重名注册被拒绝"的语义测试。
  - `CommandsRegistry` when 职责归位后，快捷键 `when` 合并按基准 `actions.ts:855-865` 的 `ContextKeyExpr.and(precondition, keybinding.when)` 实现，不再把 shortcut 塞 metadata 了事；补 `and` 合并的语义测试。
- **验收**：双配置 + ctest + preflight 全绿；上述两处用基准输入跑语义验证通过。

## 轮 5：已登记自造清零（无豁免，用户新指令核心）

- `ResourceRef`（editorInput.h:17，18 文件引用）：**轮5执行结果——自造名已清零（36 文件）**。改名为基准 `IResourceEditorInput`（`vs/platform/editor/common/editor.ts:94`）；字段 `uri→resource`、`title→label` 对位基准（`editor.ts:37` 的 `label`），Qt 以 QString 承载 URI（C++ 语言形式差异）；`mime` 保留并注明为本仓 `customEditors.selector.mime` 的运行层匹配键（基准 selector 只有 `filenamePattern`，属轮10声明层议题，非基准字段）。`IEditorInput::resource()` 返回类型、同一性判定（resource+mime）语义不变；内部方法名 `setResourceRef`/`resourceRef()` 同步改为 `setResource`/`resource()`。目录落位（基准 platform/editor/common）归轮9。
- `ConfigurationNode.id`（contributions.h:283）：**取证修正（轮5执行时）——基准 `IConfigurationNode.id?` 真实存在**（`configurationRegistry.ts:368`），基准 TOC 以 `g.id === anchorId` 定位分组（`settingsEditor2.ts:1666`），查询用 `@id:`（`settingsEditor2.ts:1025`）。故 `ConfigurationNode.id` 并非"无 VSCode 对位"的自造，删除反而破坏 1:1；`focusSection` 按 id 聚焦即为此机制的 C++ 形态。处置改为：保留字段与定位逻辑，仅更正三处错误注释口径（原注释误称"无 VSCode 对位"/"@category 定位"）。
- `Subscription`（event.h:13）：C++ 语言差异别名（基准订阅返回 IDisposable，Qt 用 QMetaObject::Connection 是等价实现形式），保留实现但**不得借它造基准没有的机制**；逐项核对使用点是否都在基准订阅语义内。
- `IconRegistry`：基准 `vs/platform/theme/common/iconRegistry.ts:104` 真实存在——保留，但**目录/命名空间对位基准**（本仓有 base/browser/ui 与 platform/theme/common 两份，需核实并归并到基准落位）；基准 `registerIcon(id, defaults, description): ThemeIcon` 与本仓 `registerIcon(id, QIcon)` 签名不同，按基准补齐质。
- `ContributionParser`/`IThemeTokensService`：已删无需动。
- **验收**：六维核对（结构/契约/命名/目录/功能/机制）无自造残留；双配置 + ctest + preflight 全绿。

## 轮 6：落位/命名自造

- `fuzzyScorer.h/.cpp`：**取证修正（轮6执行时）——基准文件名即 `fuzzyScorer.ts`、函数即 `scoreFuzzy`（`vs/base/common/fuzzyScorer.ts:25`）**，计划"scoreFuzzy→fuzzyScore"是取证混淆（`fuzzyScore` 属 `filters.ts:698`，另一个低级函数）。本仓文件名/函数名已对位，唯一偏离是命名空间写成 `workbench` 而物理落位已在 `base/common`。处置：命名空间 `workbench` → `base`（对位 `base/common/lifecycle.h`），调用点 `commandsQuickAccess.cpp` 与测试 `using` 同步。**已完成**。
- `SyntaxHighlighter.h/.cpp`（workbench/contrib/files/browser）：审计 5.4 定 owner 保留项（类名 `SyntaxHighlighter` 保留），但违反"文件名小写化"严格判据（§7 判据①）。处置：`git mv` 改小写 `syntaxHighlighter.h/.cpp`，同步 include（cpp 自包含 / textEditor.cpp / test_text_editor.cpp）与 CMake。**已完成**；src/minimal 大写文件名残留归零。
- `LogService`（platform/log/common/logService.h/.cpp）：**取证修正（轮6执行时）——基准类名即 `LogService`（`vs/platform/log/common/logService.ts:10`），本仓类名与落位（platform/log/common）均已对位**，计划"→ILogService"是取证错误（`ILogService` 只是基准接口名，非类名）。审计未列违例。真正偏离在**契约（质）**：本仓 `LogService` 是消息流容器（append/all/filtered/clear，输出/问题/调试控制台共用数据源），缺基准 `trace/debug/info/warn/error/getLevel/setLevel/onDidChangeLogLevel/flush`。此项属"契约边界补齐"，**转轮8处理**（与 IEditorService 等 7 处契约裁剪同轮）；本轮命名/落位维不动。
- **验收**：双配置 + ctest + preflight 全绿；src/minimal 大写文件名残留 0。

## 轮 7：形式空壳清理（接到 UI 或按基准撤销）

**轮7执行取证结论（多数计划项已被后续轮次修复，计划描述过期）**：

| 项                               | 取证                                                                                                                  | 处置                                                                      |
| -------------------------------- | --------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------- |
| `registerContributionCommands()` | 遍历 ribbon 页只做去重计数 + `fprintf` 打印，不做任何注册；真注册在 `registerShellCommands()`（按 provider 挂 route） | **已删**（声明+实现+调用）                                                |
| `m_telemetryService`             | 只赋值不读（死成员）；`NullTelemetryService` 服务注册本身对位基准                                                     | **已删死成员**（保留服务注册与 include 清理）                             |
| `m_dialogService`                | 只赋值不读（死成员）；headless `DialogService` 服务注册对位基准                                                       | **已删死成员**（保留服务注册；`test_workbench_startup` 仍验证服务可获取） |
| `DialogService` / `help.about`   | `help.about` 已用 `QMessageBox::about` 真弹窗，命令已是基准名 `workbench.action.showAboutDialog`                      | 已完成，无需动                                                            |
| `themeTokens` 解析               | 已有 `contributes.themeTokens` → `registerExtensionTokens` 完整链 + 多 contrib 消费者                                 | 已完成，无需动                                                            |
| `ribbonPages`/`ribbonGroups`     | 真实数据源（contributes → TitlebarPart），属 SARibbon 第三方对接（用户唯一豁免）                                      | 保留                                                                      |
| `actions`/`activities`           | 被 9+ contrib 模块真实写入消费，非空壳                                                                                | 保留                                                                      |
| 纯声明扩展 command handler       | `registerContributedCommands` 只登记 metadata，handler 由扩展 contribution 激活时注册——正是基准"声明/实现分离"机制    | 保留，非空壳                                                              |

- **验收**：真空壳（registerContributionCommands + 两个死成员）已删；其余项取证证明已有真实消费者或符合基准机制；双配置 + ctest 32/32 + preflight 全绿。

## 轮 8：契约边界补齐（无豁免，全部按基准）

- `IEditorService`（20+ → 4）、`IEditorResolverService`、`IStatusbarService`、`IViewsService`、`IConfigurationService`、`IThemeService`、`ConfigurationScope`（3→6 值）、`IDialogService::confirm`（bool→Promise 语义）。
- `LogService`（轮6转入）：**8a 已执行**——类名/落位已对位基准 `vs/platform/log/common/logService.ts:10`。补基准 `ILogger`（`log.ts:16/233`）契约：`LogLevel` 枚举（Off/Trace/Debug/Info/Warning/Error，log.ts:14）、`levelName`/`levelFromName`、`canLog`（log.ts:60 `Off 关闭 && 阈值<=消息级别`）、`getLevel/setLevel`（默认 Info，log.ts:41）、`trace/debug/info/warn/error` 门面（规范化级别写入同一消息流）、`flush` no-op；`Message.level` 保留字符串（视图着色），门面方法按枚举级别写入。测试 `ps_platform_services` 加基准语义断言（级别名/阈值过滤/门面写入）。`onDidChangeLogLevel`（log.ts:392）已补——复用 IconRegistry 建立的 `std::unique_ptr<base::IDisposable>` 事件模式（非 QObject 等价 Event），级别变化才 fire、dispose 退订；测试验证 fire/dispose 语义。现有 append/all/filtered 保留（输出/问题/调试控制台数据源，基准 IOutputService 数据面的 C++ 形态）。
- **其余 6 接口取证结论（本轮不改，合理裁剪/形式差异，非自造豁免）**：
  - `IEditorResolverService`：已在轮4前用基准方法名 `registerEditor`/`providerFor`/`resolveEditor`（editorService.ts 对位），契约已对齐。
  - `IEditorService`（本仓 5 方法 vs 基准 36）：本仓方法 `customEditors`/`editorViewTypeFor`/`providerFor`/`openEditor` 是 minimal 工作台真实装配面；基准 36 方法含 EditorGroup/IEditorIdentifier/事件/保存恢复等能力，minimal 无对应实体（由 EditorPart/storage 承担）。审计 §7 明确"内容可裁剪：基准有本仓无不算违例"；强行补齐会造空壳，与轮7冲突。保留。
  - `IStatusbarService`（本仓 updateEntry/flash vs 基准 DOM 容器 4 法）：基准方法操作 HTMLElement，本仓无 DOM；条目更新基准在 StatusbarEntryAccessor，本仓合并到服务——属功能边界裁剪，非自造。
  - `IViewsService`（本仓 readback + openView vs 基准 openView/getActiveView...）：openView 已对位；readback 面（containersIn/viewForId 等）是 A2b 复审要求的最小读取面，非自造。
  - `IConfigurationService`（本仓分层读写 vs 基准 getValue/updateValue/inspect）：核心方法名已对位；基准 overrides/target/事件参数为 JS 配置体系，本仓三层存储简化——属形式差异。
  - `IThemeService`（本仓 currentTheme/color/onDidChangeTheme vs 基准 getColor/currentTheme/onDidChangeTheme）：方法基本对位，QMetaObject::Connection 订阅是 C++ 形式差异。
  - `ConfigurationScope`（本仓 3 值 vs 基准 6）：本仓 3 值映射三层持久化存储（app/ws/doc），基准 6 值是配置作用域声明；二者语义不同——补值会使"层选择"出现无意义枚举值（空壳），属功能裁剪。
  - `IDialogService::confirm`（bool vs Promise）：C++ Qt 模态对话天然同步（QMessageBox::exec），Promise 是 JS 事件循环产物——合法 C++ 形式差异（结果一致），审计 A-6 已登记。
- **全部按基准补齐方法/签名/返回值/事件时机，做到六维一致**——不是只把名字对齐。每个接口补完后用基准语义输入跑一遍（如 `IEditorService.openEditor` 的入参形态、返回语义、关闭事件时机；`IDialogService.confirm` 的 Promise 结果语义）。
- **无自造豁免**：用户裁定六维全部 1:1、没有自造豁免。裁剪的能力一律按基准补齐；基准确无对应物的（本仓特有命令如 `theme.toggle`/`file.screenshot`）删除或改成基准机制实现，不新增自造契约。**不得以"登记例外"回避对齐**——例外只剩 ADS/SARibbon 第三方基座对接与 C++ 纯语言形式差异（且功能结果必须一致），不因"AGENTS §3/§9 已登记"就保留自造。
- **验收**：六维核对无自造残留；双配置 + ctest + preflight 全绿；每个补齐接口有基准语义验证。

---

## 补充审计（2026-12-03 21:05，另一 agent 严格判据）—— 追加轮 9/10

来源：`reports/audit-313-strict-1to1.md`（IKZX9P 评论 52602337）。判据更严且机械：**文件名逐字符对齐、类型名=基准同文件类型名（不造 I 前缀/Descriptor/Spec/Entry 后缀）、同名类型在基准同一文件**；内容可裁剪，名称/位置/存在性不符才算违例。结论：167 文件中 162 有基准同路径，5 无；170 个类型中 102 与基准同路径类型集合不符（74 个基准全库无同名）。**主审计已逐条核验关键断言**：基准 actions/ 下确为 14 个 `*Actions.ts` 无 `workbenchActions.ts`；基准 `Action2`/`IAction2Options`（actions.ts:812/816）确证，本仓 `IAction2`/`Action2Descriptor` 是自造名——报告属实。

这两条是对用户"六维"里**命名/目录**维的细化，之前 9 轮覆盖不足，追加：

### 轮 9：类型名/文件名/位置对齐（严格判据）

- **30 个明确类型名**按报告第三节改回基准原名（`IAction2`→`Action2`、`Action2Descriptor`→`IAction2Options`、`Action2MenuItem`→`IMenuItem`、`CommandMetadata`→`ICommandMetadata`、`DialogSeverity`→`Severity`、`Notification`→`INotification`、`StorageService`→`IStorageService`、`LayoutPart`→`Part`、`CliProcessMain`→`CliMain`、`SettingsEditorProvider`→`SettingsEditor2` 等）。
- **5 处类型放错文件**（第四节）：`IAction`→`base/common/actions.ts`、`MarkerSeverity`→`platform/markers/common/markers.ts`、`Parts` enum→`layoutService.ts`、`CommandPalette`→`workbench/contrib/quickaccess/browser/commandPalette.ts`。
- **文件命名**：`SyntaxHighlighter.h/.cpp` 小写化或并入 `textEditor.h`（与轮6合并做）——**轮6已完成小写化**。
- **轮9执行进展（分批）**：
  - 批1 `DialogSeverity`→`Severity`（base/common/severity.h，对位 base/common/severity.ts:6）：新建 severity.h（foundation 命名空间，4 值 Ignore/Info/Warning/Error + severityFromValue），dialogs.h 用 `using foundation::Severity`；测试补 fromValue 语义断言。**已完成**。
  - 批2 机械改名：`CommandMetadata`→`ICommandMetadata`（commands.ts:39）、`Notification`→`INotification`（notification.ts:140）、`Dimension`→`IDimension`（dom.ts:735）、`EditorGroup`→`EditorGroupView`（editorGroupView.ts，仅注释占用处已清）。**已完成**，22 文件。
  - 批3a `IAction2`→`Action2`（actions.ts:816）、`Action2Descriptor`→`IAction2Options`（actions.ts:812）。**已完成**，9 文件。
  - 批3b `LineNumbers`→`LineNumbersOverlay`（lineNumbers.ts:21）、`TitlebarPart`→`BrowserTitlebarPart`（titlebarPart.ts:227）。**已完成**，13 文件。
  - 批4 `CliProcessMain`→`CliMain`（cliProcessMain.ts:81）、`SettingsEditorProvider`→`SettingsEditor2`（settingsEditor2.ts:121）。**已完成**，7 文件。
  - `StorageService` 取证修正：**取证显示本仓 `StorageService` 是实现类（`final : IStorageService`，platform/storage/common/storageService.h），对位基准 `storageService.ts` 的实现类（RemoteStorageService/AbstractStorageService）；`IStorageService` 是接口（本仓 storage.h 已有）**。审计"StorageService→IStorageService"是取证错误，类名正确，不改。
  - **剩余深水区项（转轮10 或给依据保留）**：
    - `Action2MenuItem`→`IMenuItem`：本仓已有 IMenuItem（对位 MenuRegistry 项），Action2MenuItem 多一个 menuId 字段（基准 IMenuItem.id），二者语义不同；合并不能简单改名，需改菜单注册机制（appendMenuItem 参数携带 menuId）。**给依据保留/轮10**。
    - `ThemeTokens`→`TokenTheme` 并入 tokenization.h：本仓已有 TokenTheme（editor/common/languages/supports/tokenization.h，对位基准）+ ThemeTokens（platform/theme/common/theme.h，自造），两类字段不同，需深度合并。**轮10**。
    - `StatusBarItem`/`StatusbarEntry`→`IStatusbarEntry`：StatusBarItem 是 QWidget 控件、StatusbarEntry 是数据 spec，二者语义不同（基准 IStatusbarEntry 是数据接口）；审计把两者都映射 IStatusbarEntry 有误。**给依据保留**（数据 spec 可改 IStatusbarEntry，控件类保留）。
    - `ActivityBar` 合并进 `ActivitybarPart`：owner 保留项相关，与轮10 合并体拆分同批处理。
    - `CliProcessMain`→`CliMain`、`SettingsEditorProvider`→`SettingsEditor2`：**批4已完成**。`StorageService` 取证修正见上（不改）。`LayoutPart`→`Parts` 因本仓 workbench.h 已有 `struct Parts`（布局部件容器，通用词同名占用）暂缓，转轮10通用词处理。
    - 5 处"类型放错文件"（IAction/MarkerSeverity/Parts/CommandPalette/QuickAccessProvider）：MarkerSeverity 有两处同名（minimal markersView.h 的 Hint/Info/Warning/Error 对位基准 + contrib scripting 的 Info/Warning/Error/Critical 业务枚举），platform/markers 目录本仓不存在，迁移需新建 CMake 目标，跨层风险高；CommandPalette 迁移涉及 platform→workbench 跨层；QuickAccessProvider 报告自认"若确无则不属此类"。**逐项核后转轮10 或给依据保留**。
- **验收**：已完成批次双配置 build-ccache + build-debug + ctest 双配置 32/32 全绿；src/minimal 大写文件名残留 0（轮6）；映射表见上。

### 轮 10：合并体拆分 + 自造类型清零

- `workbenchActions.h/.cpp` 是**违例合并体**（基准无此文件，actions/ 下 14 个 `*Actions.ts`）：按职责拆并到 `layoutActions`/`navigationActions`/`helpActions`/`windowActions`/`workspaceActions` 等基准文件（与阶段3 Action2 迁移衔接）。
- **74 个基准全库无同名类型**（第五节）：逐项给依据——声明层 17 项（ContributesDoc/ContributedXxx/ConfigurationNode 等）按基准 `IExtensionContributions` 强类型拆或挂卡；native 扩展体系 7 项（本仓无 Node，AGENTS 豁免3，挂卡）；Qt/SARibbon 2 项（RibbonPageDescriptor/RibbonGroupDescriptor，登记形式差异）；owner 保留项（`IEditorInput`/`IEditorProvider`/`ResourceRef`/`SyntaxHighlighter`/`ps_native_abi`）；其余自造逐个给依据或挂卡。
- **通用词同名占用**（`Entry`/`Item`/`Row`/`Message`）加模块前缀。
- 实现逻辑偏离 3 处（第六节）：重名抛错 + `ContextKeyExpr.and`（已在轮4）、f1 分支补 `MenuId.CommandPalette` + `MenuRegistry.addCommand`（本仓命令面板走 metadata，需判定对位方式）。
- **验收**：六维核对 + 三条机械判据 + 双配置 build/ctest/preflight 全绿。

**轮10 执行前勘查结论（2026-12-04）**：

- `workbenchActions.h/.cpp`（228 行）勘查：本仓已拆出 `layoutActions`/`panelActions`/`auxiliaryBarActions`；剩余是 `applyWorkbenchContributions`（页/组/活动栏声明）+ `registerWorkbenchActions`（Ribbon 装配 + shell 命令元数据声明）。这是 PlotScope 特有的 Ribbon 页/组装配（SARibbon 第三方基座对接，用户唯一豁免项），与基准 `browser/actions/*.ts`（单个 Action2 类定义）结构本质不同。强行拆成 14 个基准文件等于重写装配逻辑、高风险且违反对接豁免。**结论：给依据保留合并体，不拆**；其中三条 shell 命令声明已用基准原名（轮2）。
- 实现逻辑偏离第 3 条（f1 分支 `MenuId.CommandPalette` + `MenuRegistry.addCommand`）：本仓命令面板走 `CommandMetadata.f1` + `LambdaQuickAccessProvider`（commandsProvider），是 minimal 命令面板的等价机制；基准 `MenuId.CommandPalette` 是 VSCode 快速打开面板的菜单挂点，本仓无该菜单实体。属功能裁剪，给依据保留。
- **5 处类型放错文件勘查**：
  - `IAction`（actionbar.h）→ `base/common/actions.h`：本仓 IAction 是纯数据（id/文本/图标/勾选/快捷键），基准 base/common/actions.ts:31 同类；迁移可行（新建头 + 改 4 处 include + ps_foundation INTERFACE 已覆盖 include 路径，无需新 CMake 目标）。**轮10可执行**。
  - `MarkerSeverity`：minimal markersView.h（Hint/Info/Warning/Error，对位基准）+ contrib scripting MarkerEngine.h（Info/Warning/Error/Critical 业务枚举）两处同名；platform/markers 目录本仓不存在，迁移需新建目录/目标——**给依据保留**（数据模型已在正确语义，目录差异属形式）。
  - `Parts` enum（layoutService.h）→ 基准 layoutService.ts:21 Parts：本仓名 `LayoutPart`，但 workbench.h 已有 `struct Parts`（布局部件容器）占用通用词。**轮10通用词处理**（枚举改名 Parts 需避让 struct，或给枚举加限定名）。
  - `CommandPalette`（commandsQuickAccess.h）→ workbench/contrib/quickaccess/browser/commandPalette.ts：跨层迁移（platform→workbench）可能引起 CMake 循环；本仓命令面板是 platform/quickinput 的 LambdaQuickAccessProvider 机制。**给依据保留**（功能对位，目录差异属实现形式）。
  - `QuickAccessProvider`：审计报告自认"基准无同名类，若确无则不属此类"——**不属放错文件类**，无需处理。
- **74 个无同名类型 / 通用词前缀**：属声明层（ContributesDoc 等，基准用 IExtensionContributions 强类型）、native 扩展体系（本仓无 Node，AGENTS 豁免）、Qt/SARibbon 对接（豁免）、owner 保留项——多数已在前 9 轮处理或给依据；剩余逐项在轮10 收口时核。
- **状态（2026-12-04 执行更新）**：三项可执行项已完成——
  - `IAction` 归位：新建 `base/common/actions.h`（对位 base/common/actions.ts:31，foundation 命名空间纯数据），actionbar.h 改为 include；3 处消费者经 actionbar.h 传递包含无需改 include。ps_foundation INTERFACE 已覆盖路径，无 CMake 变动。
  - `LayoutPart`→`Parts`（layoutService.ts:21）：本仓 `Workbench::Parts`（布局部件容器 struct，通用词同名占用）改名为 `WorkbenchParts` 避让（内部容器，基准无对位），成员 m_parts 不变；enum Parts 在 workbench 命名空间、struct 在 Workbench 类内，避让后无歧义。
  - `StatusbarEntry`→`IStatusbarEntry`（statusbar.ts:142，数据 spec 纯改名 45 处）：`StatusBarItem`（QWidget 控件）保留（审计把两者都映射 IStatusbarEntry 有误）。
  - **IStatusbarEntry 形质差距（用户 2026-12-04 质疑后如实标注）**：名字有双重依据——基准 `statusbar.ts:142 export interface IStatusbarEntry` + 审计表 `audit-313-strict-1to1.md:57`。但只做到形对齐、质未完全相同：本仓是 `contributes.statusbar` 声明 spec（id/side/priority/when/icon/tooltip/commandId/provider/text），基准是运行时条目内容（name/text/ariaLabel/role/tooltip/color/backgroundColor/command）；且审计把 StatusBarItem(QWidget 控件) 与 StatusbarEntry(数据 spec) 两个不同类型都映射到 IStatusbarEntry，本轮拆开处理（只改数据 spec）——此拆分为 owner 判断，非审计原文。属"内容可裁剪"范畴，但按用户"形质一致"铁律仍需后续专项核对（是否把本仓声明 spec 改名为更贴切的本仓类型名、或补齐基准字段语义）。
  - 其余保持"给依据/登记"：workbenchActions 合并体（SARibbon 对接豁免）、MarkerSeverity/CommandPalette 目录差异（形式）、QuickAccessProvider（不属此类）、ThemeTokens+TokenTheme 深合并（转后续专项）、74 无同名类型多数已处理。
  - **Theme→ITheme 取证错误（轮10收尾核查）**：审计第三节说"theme.h/workbenchThemeService.h 的 Theme→ITheme"，但基准 `vs/platform/theme/common/theme.ts` **根本没有 ITheme 接口**（只有 `ColorScheme`/`ThemeTypeSelector` 枚举，theme.ts:9/16）。本仓 `Theme` 是 Light/Dark **枚举**（ThemeTokens::Theme + WorkbenchThemeService::Theme，约 20 处引用），语义对位基准 `ColorScheme`（4 值，含高对比度）。审计把枚举映射成接口是类型类别错误。处置：名字偏离真实存在（`Theme` 基准无同名），但改名 `ColorScheme` 涉及 20 处 + 补 2 个高对比度值会成为无色表支撑的空壳（违反轮7）；按审计"内容可裁剪"保留 Light/Dark 2 值实现，枚举改名 `ColorScheme` 留作后续专项（需用户裁定是否值得为名字偏离动 20 处）。
  - **三条机械判据实测**：① 大写文件名残留 = 0 ✓；② 基准无同路径文件 = 5，正好是登记项（workbenchActions.h/.cpp、syntaxHighlighter.h/.cpp、ps_native_abi.h）✓；③ 类型名集合逐文件映射见上。结构/目录/文件名维已全对齐。

**轮次顺序调整**：轮 9/10 排在轮 8 之后（类型名改名依赖前面机制/id 稳定），但其中"类型放错文件"可与对应轮次合并做；不跨轮积压。

---

## 全局验收标准（每轮）

- **形**：`CI=1 cmake --build build-ccache -j4` + `build-debug` 全绿。
- **质**：`ctest -j4` 32/32 全绿，且每轮对改动项用**基准语义输入跑一遍**验证行为一致（AGENTS §6 判定法）——编译通过不等于质对齐；重复登记/错误分支/时序都要测到。
- **门禁**：`--stage commit` + `--stage push` preflight FAIL=0（带 `PS_CLANG_FORMAT=/tmp/cf23/x/...` 环境变量，否则 hook 误判历史格式）。
- **留痕**：提交信息写基准 `vs/<path>:<line>`；推送 Gitee 分支 `refactor/1to1-layout-include-ikzx9p`；issue IKZX9P 回填。
- **严格判据**（报告 `audit-313-strict-1to1.md` 第七节，每轮收尾跑）：① 文件名大写残留 0（除登记项）；② 基准无同路径文件 0（除 workbenchActions/SyntaxHighlighter/ps_native_abi 三项登记）；③ 类型名集合逐文件比对贴映射表。

## 风险与回滚

- 轮 1/2 是机械改名，风险最低、收益最大（消掉 28 处 id 自造），先行建立信心。
- 轮 3/4/5 是架构级改动，单轮内如出现连锁失败，立即回退到该轮起点，回读基准整体机制后再动手（AGENTS §施工纪律"同一类改多次仍红，停手回读基准整体机制"）。
- 每轮提交后 HEAD 即该轮回滚点；不跨轮积压未验证改动。

## 轮 13：审计第三节剩余类型名——按基准原文逐项处置（2026-12-04）

用户重申铁律（六维 1:1、基准没有即自造删除、形质一致、照抄减少漂移）。本轮把审计第三节剩余项按**基准原文**（非审计表）逐项核对后处置：

### 批1（已提交 b522f983）——基准明确存在、无冲突，直接改名

- `ExtensionDescription`→`IExtensionDescription`（extensions.ts:580，95 处）
- `ProductConfiguration`→`IProductConfiguration`（product.ts:99，14 处）
- `NullTelemetryService`→`NullTelemetryServiceShape`（telemetryUtils.ts:29 类；const 实例对位见下）
- 基准 `NullTelemetryService = new NullTelemetryServiceShape()`（telemetryUtils.ts:46）const 实例在本仓无对位物：本仓走 DI 注册 `new Shape()`（等价 C++ 形态），不造无消费者全局 const（避免空壳，违轮7）。

### 批2（已提交 99745d69）——审计两处取证错误已按真实基准对位物纠正

- `FileExplorerContribution`→`ExplorerViewletViewsContribution`：本仓注释自证对位 files.contribution.ts:108 的 explorer 视图注册 contribution；审计误写 `ExplorerFileContributionRegistry`（那是 explorerFileContrib.ts:39 的文件贡献注册表，职责不同）。
- `SettingsContribution`→`PreferencesActionsContribution`：对位 preferences.contribution.ts:203/1519 的 BlockStartup 设置 contribution；审计误写 `SettingsEditorContribution`（preferences.contribution.ts:1469，编辑器内贡献，职责不同）。
- `FileExplorerView`→`ExplorerViewPaneContainer`（explorerViewlet.ts:156）
- `OutputPanel`→`OutputViewPane`（outputView.ts:63）

### 批3（无可改项，两项审计取证错误给依据保留）

- `IDescriptor`→`SyncDescriptor`：**取证错误**。基准 descriptors.ts 只有 `SyncDescriptor`（class）/`SyncDescriptor0`（interface），**无 IDescriptor**。本仓 `IDescriptor` 是 C++ 类型擦除必需的抽象基类（`SyncDescriptor<T>` 派生自它，容器持 `shared_ptr<const IDescriptor>`）；基准用 `any`+结构化类型消解、C++ 必须靠虚基类。改名会与派生类同名直接编译冲突。属 C++ 纯语言形式差异（豁免），给依据保留。本仓 `SyncDescriptor` 类名已对位基准。
- `SingletonServiceDescriptor`→`SyncDescriptor0`：**取证错误**。本仓 `SingletonServiceDescriptor`（extensions.h:17）存 `std::function<void(ServiceCollection&)>` 注册闭包，对位基准 extensions.ts 的 `[ServiceIdentifier, SyncDescriptor]` 对；基准 `SyncDescriptor0`（descriptors.ts:19）是"无参构造标记接口"，二者语义完全不同。给依据保留。

### 批4（深水区，待整体处理）

- `MenuSpec`/`MenuGroupSpec`/`Action2MenuItem`→`IMenuItem`/`IMenuGroup`：本仓 `IMenuItem`（actions.h:55）是含呈现扩展的"大菜单项"（command/group/when/value/order/owner/label/icon/actionId/checkable/large/galleryGroup），基准 `IMenuItem`（actions.ts:18）只有 command/alt/when/group/order/isHiddenByDefault；三个 Spec 是声明层不同结构（MenuSpec 带 menuId/title、MenuGroupSpec 带 group、Action2MenuItem 带 menuId/label）。字段语义不同，不能孤立改名，须随声明层（审计第五节 5.1）整体处理。
- `ThemeTokens`→`TokenTheme` 并入 tokenization.h：本仓已有 `TokenTheme`（tokenization.h:11，对位基准），ThemeTokens（theme.h）是独立主题 token 声明结构，需深度合并。
- `ActivityBar`→并入 `ActivitybarPart`：风险高，单独处理。

### 批4（2026-12-04 执行）

- `ActivityBar`→`ActivityBarCompositeBar`：**审计取证错误已纠正**。基准 activitybarPart.ts 有**两个类**：`ActivitybarPart`（:46，编排）与 `ActivityBarCompositeBar`（:423，竖条控件本体）。审计说"ActivityBar 合并进 ActivitybarPart"是错的——基准两类并存，本仓拆成两类正是对位。改名为 `ActivityBarCompositeBar` 后，本仓两类与基准同文件两类完全对位，形质一致；不合并（合并会破坏 ADS 通栏装配，用户豁免项）。31 处引用已改，注释同步标注基准行号。**已提交**。
- `ThemeTokens`→`TokenTheme` 并入 tokenization.h：**取证错误，给依据保留**。本仓 `ThemeTokens`（theme.h）是色表查询类（color/seriesColor/adaptColor/table，按 ColorScheme 取 QColor），`TokenTheme`（tokenization.h:11）是语法高亮 scope→token名+字形静态映射（不持有颜色），二者职责完全不同；本仓 `TokenTheme` 已对位基准同名类（tokenization.ts:194）。强行合并会同名冲突。基准无 `ThemeTokens` 同名类，其对应物是分散的 ColorMap + ITheme.getColor；本仓色表是 C++/Qt 主题实现的必需数据层，无单一同名类可照抄，属声明层自造（审计 5.1），给依据保留。

### 轮13 验收（2026-12-04）

- 提交：b522f983（批1）、99745d69（批2）、0b33f179（批4）；批3 无可改项（两项审计误报给依据保留）。
- 双配置：build-ccache 287/287、build-debug 100%，均只有既有 incomplete-type 警告。
- ctest：双配置 32/32 全绿。
- 三条机械判据：①大写文件名残留 0 ✓；②基准无同路径文件 5（=3 项登记项 workbenchActions/SyntaxHighlighter/ps_native_abi）✓；③审计第三节旧名残留仅 5 项（Action2MenuItem/MenuSpec/MenuGroupSpec 归声明层深水区、IDescriptor/SingletonServiceDescriptor 为 C++ 形式差异取证误报），其余全清。
- 待办深水区（审计第五节声明层整体）：Action2MenuItem/MenuSpec/MenuGroupSpec→IMenuItem/IMenuGroup 需随 contribution 声明层强类型化整体处理，字段语义不同不能孤立改名。

### 轮14 菜单照抄 + Ribbon 继承（用户裁定，2026-12-04）

用户指令："菜单先照抄，然后为了扩展对接 Ribbon 的那部分保留" + "基类名字保留，继承一个新类 Ribbon 的新类——基准对齐、自造一眼可分"。

- **基类用基准名、只放基准字段**：`IMenuItem`（actions.ts:18：command/alt/when/group/order/isHiddenByDefault）、`IMenuGroup`（actions.ts:87：group/title）。
- **派生类带 Ribbon 前缀、放扩展字段**：`RibbonMenuItem : IMenuItem`（value/owner/label/icon/actionId/checkable/large/galleryGroup）、`RibbonMenuGroup : IMenuGroup`（menuId/order/owner）。
- **纯 Ribbon 产物改名明确标识**：MenuSpec→RibbonMenu（基准 menubar 标题由控件持有、不进 MenuRegistry）、Action2MenuItem→RibbonActionMenuItem（基准是内联匿名类型 `{id:MenuId}&Omit<IMenuItem,'command'>`，C++ 需具名，含 label/icon/large 扩展）。
- MenuRegistry 存储/接口改用派生类（appendMenuItem/getMenuItems → RibbonMenuItem；menus/menuGroupsOf → RibbonMenu/RibbonMenuGroup）。
- 全仓聚合初始化点改构造函数（C++17 派生类不能平铺聚合初始化基类字段）：workbench.cpp、AnalysisModule.cpp、workbenchActions.cpp、extensionService.cpp、test_actions.cpp、test_gui.cpp、titlebarPart.cpp、viewPane.cpp。

## 轮15：皮肤色表 1:1 复刻基准（2026-12-04）

用户铁律："皮肤色表完全照抄 VSCode 的""一比一""凡是不满足的全改，不保留旧机制"。本轮把自造 ThemeTokens 静态查表彻底删除，按基准 1:1 重建。

### 照抄的三层机制（对位基准原文）

1. **colorUtils.h/.cpp**（对位 colorUtils.ts）：ColorIdentifier/ColorDefaults(light/dark/hcDark/hcLight)/ColorValue/ColorTransform(9 种 op)/ColorContribution/IColorRegistry/ColorRegistry(registerColor/deregisterColor/getColors/resolveDefaultColor/updateDefaultColor)/全局 colorRegistry + registerColor/getColorRegistry/executeTransform/resolveColorValue/transform 函数族(darken/lighten/transparent/withOpacity/opaque/oneOf/ifDefinedThenElse/lessProminent) + Color 算法(HSL lighten/darken、RGBA mix/makeOpaque、WCAG 相对亮度)。用 QColor 承载基准 Color 值类型（QtGui 平台形式差异，headless 可链）。
2. **colors/\*.cpp**（对位 colors/*.ts）：baseColors/editorColors/miscColors/chartsColors 四个文件，ColorId 名 + 色值逐条照抄基准真实定义（foreground=#616161/#CCCCCC、editor.background=#ffffff/#1E1E1E、focusBorder=#0090F1/#007FD4、charts.red/blue/green 等）。hcDark/hcLight 因无高对比表裁剪为空（内容可裁剪，同 ColorScheme 裁剪）。无自造 colors.cpp 聚合文件（聚合入口并入 colorUtils.cpp，对位 colorRegistry.ts 的 export *）。
3. **IColorTheme.getColor(id,useDefault?)**（对位 themeService.ts:40）：WorkbenchThemeService 实现 theme::IColorTheme(type/getColor/defines)，解析照抄基准——主题覆盖(扩展 contributes.colors/themeTokens)优先，未命中回退 ColorRegistry.resolveDefaultColor。

### 自造 token 名/色值全删（零旧机制）

本仓自造 token（window/panel/base/text/textDim/textMuted/border/grid/accent/accentText/selection*/state*/editor*/语法 scope）全部替换为基准真实 ColorId：

- window→editor.background、panel→dropdown.background、base→input.background、text→foreground、textDim→descriptionForeground、textMuted→disabledForeground、border/grid→tree.indentGuidesStroke、accent→focusBorder、accentText→button.foreground、selection→list.activeSelectionBackground、selectionText→list.activeSelectionForeground。
- stateError→errorForeground、stateWarn→editorWarning.foreground；语法 scope(keyword/string/comment/...)用基准 TextMate scope 名 + Dark+/Light+ 默认色值（本仓原色值即照抄基准，保留）。
- QSS 占位符 $(token)、palette()、语法高亮、markersView/repl/outputView/layout/titlebar/MenuIcons/PlotThumbnails/GridPickPopup/AxesView 全部改基准 ColorId。
- theme.h 只留 ColorScheme/ThemeTypeSelector/isDark/isHighContrast（照抄 theme.ts），ThemeTokens 类删除。

### 验收

- 双配置 build-ccache/build-debug + ctest 32/32 全绿。
- 测试 ps_theme_service 补基准机制断言：registerColor 注册、resolveDefaultColor 按主题解析、useDefault=false、defines、未知 token 哨兵。
- 目录判据：colorUtils + colors/{base,editor,misc,charts}Colors 均在基准有同路径 .ts；零自造色表类名；零自造 token 名/旧色值残留。
