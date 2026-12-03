# src/minimal 去自造 · 1:1 整改计划

> 依据：`src/minimal/AGENTS.md` 铁律 + 全量审计（`1to1-naming-mapping.md` 末尾审计报告）。
> 用户裁定（2026-12-03）：**不允许自造，除对接 ADS / SARibbon 外**。所有自造项必须消除或改成基准形态。
> 基线 HEAD：`1594c97f`（审计报告已推送）。

## 总原则

1. **单轮单主题**：每轮只动一类自造，改完即全量验证、提交、推送、回填 issue。
2. **先名后实、先小后大**：字符串/标识符改名（机械、可回滚）在前，机制/契约重构（伤筋动骨）在后。
3. **每轮可独立验证、可回滚**：双配置 `build-ccache` + `build-debug`、ctest 32/32、commit/push preflight 全绿；任一环红即停，不积压。
4. **基准先行**：每处改动注释写 `vs/<path>:<line>`，提交信息写同一路径；指不出基准行号的不动。
5. **交叉项一次做对**：同一样东西不在两轮反复改（例：Registry 的 id 在轮3连服务一起删，不在轮1先改名）。

## 轮次总览

| 轮  | 主题              | 消除的自造                                                                          | 基准锚点                                                      | 改动面   | 风险 |
| --- | ----------------- | ----------------------------------------------------------------------------------- | ------------------------------------------------------------- | -------- | ---- |
| 0   | 修正根因前提      | 例外表 §9 错误前提                                                                  | 基准 `createDecorator` 裸名 / `Extensions` 只存 Registry 常量 | 文档     | 无   |
| 1   | DI 服务 id 回归   | 15 个 `vscode.*` / 点分 id                                                          | 各服务 `createDecorator<T>('裸名')`                           | ~30 文件 | 中   |
| 2   | 命令 id 回归      | 13 个自造命令 id                                                                    | `workbench.action.*` 原名                                     | ~20 文件 | 中   |
| 3   | Registry 机制回归 | 3 个 Registry-as-service                                                            | 模块级单例 / `Registry.as`                                    | ~15 文件 | 高   |
| 4   | 契约机制回归      | `IWorkbenchContribution` 钩子、`CommandsRegistry` when 职责、`ICommandService` 混入 | marker 接口 / `ContextKeyExpr`                                | ~12 文件 | 高   |
| 5   | 已登记自造删除    | `ResourceRef`、`ConfigurationNode.id`                                               | `URI`/`QString`、无                                           | ~25 文件 | 高   |
| 6   | 落位/命名自造     | `SyntaxHighlighter`、`fuzzyScorer`、`LogService`                                    | `tokenization.ts`/`fuzzyScore`/`ILogService`                  | ~10 文件 | 中   |
| 7   | 形式空壳清理      | 7 处空壳 + 1 半接上                                                                 | 基准边界                                                      | ~15 文件 | 中   |
| 8   | 契约边界补齐/登记 | `IEditorService` 等 7 处裁剪                                                        | 基准方法清单                                                  | ~20 文件 | 高   |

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
- **验收**：双配置 + ctest + preflight 全绿。

## 轮 5：已登记自造删除（用户新指令核心）

- `ResourceRef`（editorInput.h:17，18 文件引用）：改用基准 `URI`/`QString` 形态——需设计 C++ 等价（Qt 用 `QUrl`/`QString` 承载 uri，豁免6语言差异），逐点替换，保持 `IEditorInput::resource()` 语义。
- `ConfigurationNode.id`（contributions.h:283）：删除或按基准 `contributes.configuration` 只有 title 的形态改写；`settingsWidgets.cpp:161` 的 focusSection 定位方式需同步调整。
- **保留**：`IconRegistry`（基准 `vs/platform/theme/common/iconRegistry.ts:104` 真实存在）；`Subscription`（C++ 语言差异别名）；`ContributionParser`/`IThemeTokensService` 已删无需动。
- **验收**：双配置 + ctest + preflight 全绿。

## 轮 6：落位/命名自造

- `SyntaxHighlighter.h/.cpp`（workbench/contrib/files/browser）：基准无同名，高亮归 `vs/editor/common/languages/supports/tokenization.ts`；按 Qt `QSyntaxHighlighter` 豁免登记或迁移落位。
- `fuzzyScorer.h`：`scoreFuzzy` → 基准 `fuzzyScore`，命名空间从 workbench 归 base。
- `LogService` → `ILogService`（基准 `trace/debug/info/warn/error/getLevel/onDidChangeLogLevel`）；环形缓冲语义归 `IOutputService` 或对位实现。
- **验收**：双配置 + ctest + preflight 全绿。

## 轮 7：形式空壳清理（接到 UI 或按基准撤销）

| 项                               | 处置                                                                                           |
| -------------------------------- | ---------------------------------------------------------------------------------------------- |
| `DialogService`                  | 接真实弹窗（GUI 实现）或按基准边界撤销注册；`help.about` 走 `workbench.action.showAboutDialog` |
| `TelemetryService`               | 保留 `NullTelemetryService`（基准对位），删 Workbench 中无用的 `m_telemetryService` 成员       |
| `ribbonPages/ribbonGroups`       | 统一到 MenuRegistry 单一源，或删字段（二选一，消除双源漂移）                                   |
| `actions`/`activities` 死字段    | 无写入无读取，删除                                                                             |
| `themeTokens` 解析缺失           | 补 `parseContributes` 分支，让 `registerExtensionTokens` 真正触发                              |
| `registerContributionCommands()` | 改为真注册或删（当前只打印计数）                                                               |
| 纯声明扩展 command handler       | 补 handler 注册或明确"声明型不提供执行"的边界                                                  |

- **验收**：每个空壳要么有真实消费者 + UI 入口，要么按基准删除；ctest 加对应断言；双配置 + preflight 全绿。

## 轮 8：契约边界补齐/登记

- `IEditorService`（20+ → 4）、`IEditorResolverService`、`IStatusbarService`、`IViewsService`、`IConfigurationService`、`IThemeService`、`ConfigurationScope`（3→6 值）、`IDialogService::confirm`（bool→Promise 语义）。
- 按基准补方法/签名，或对确属本仓简化的能力**显式登记例外**（写明基准为何有、本仓为何裁剪、被否方案）。
- **验收**：双配置 + ctest + preflight 全绿；例外表同步更新。

---

## 全局验收标准（每轮）

- `CI=1 cmake --build build-ccache -j4` + `build-debug` 全绿。
- `ctest -j4` 32/32 全绿（新增改动补对应断言）。
- `--stage commit` + `--stage push` preflight FAIL=0（带 `PS_CLANG_FORMAT=/tmp/cf23/x/...` 环境变量，否则 hook 误判历史格式）。
- 提交信息写基准 `vs/<path>:<line>`；推送 Gitee 分支 `refactor/1to1-layout-include-ikzx9p`；issue IKZX9P 回填。

## 风险与回滚

- 轮 1/2 是机械改名，风险最低、收益最大（消掉 28 处 id 自造），先行建立信心。
- 轮 3/4/5 是架构级改动，单轮内如出现连锁失败，立即回退到该轮起点，回读基准整体机制后再动手（AGENTS §施工纪律"同一类改多次仍红，停手回读基准整体机制"）。
- 每轮提交后 HEAD 即该轮回滚点；不跨轮积压未验证改动。
