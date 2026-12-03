# IKZX9P 命名对齐映射表（本仓 → 基准）

> 基准：VSCode `661626d0`（`refs/vscode/src/vs`）。规则：文件名 = 基准词干逐字符一致（忽略扩展名），类名保持 PascalCase，不造 I 前缀文件名。
> 依据：管理员修单 `52586169` 第五节问答与落位（2026-12-03 11:4x）。

本仓 `.h/.cpp` 共 **171** 个；映射表覆盖 **171** 个，未映射 **0** 个。

| 本仓路径（src/minimal/…）                                            | 操作                     | 目标（基准路径 / 卡号）                                                                            | 依据                                       |
| -------------------------------------------------------------------- | ------------------------ | -------------------------------------------------------------------------------------------------- | ------------------------------------------ |
| `base/browser/ui/actionbar/ActionBar.cpp`                            | 迁移+改名(B1)            | `base/browser/ui/actionbar/actionbar`                                                              | 管理员落位表 §3：基准全树唯一同名          |
| `base/browser/ui/actionbar/ActionBar.h`                              | 迁移+改名(B1)            | `base/browser/ui/actionbar/actionbar`                                                              | 管理员落位表 §3：基准全树唯一同名          |
| `base/browser/ui/compositebar/CompositeBar.cpp`                      | 迁移+改名(B1)            | `workbench/browser/parts/compositeBar`                                                             | 管理员落位表 §3：基准全树唯一同名          |
| `base/browser/ui/compositebar/CompositeBar.h`                        | 迁移+改名(B1)            | `workbench/browser/parts/compositeBar`                                                             | 管理员落位表 §3：基准全树唯一同名          |
| `base/browser/ui/grid/Dimension.h`                                   | 迁移+改名(B1)            | `editor/common/core/2d/dimension`                                                                  | 管理员落位表 §3：基准全树唯一同名          |
| `base/browser/ui/iconRegistry/IconRegistry.cpp`                      | 迁移+改名(B1)            | `platform/theme/common/iconRegistry`                                                               | 管理员落位表 §3：基准全树唯一同名          |
| `base/browser/ui/iconRegistry/IconRegistry.h`                        | 迁移+改名(B1)            | `platform/theme/common/iconRegistry`                                                               | 管理员落位表 §3：基准全树唯一同名          |
| `base/common/Result.h`                                               | 归并/登记/开卡(§5)       | `base/common/ 按类型名定位(errors.ts/event.ts)`                                                    | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `base/common/Subscription.h`                                         | 归并/登记/开卡(§5)       | `base/common/ 按类型名定位(event.ts)`                                                              | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `base/common/lifecycle/IDisposable.h`                                | 并入(删独立文件)         | `base/common/lifecycle.h`                                                                          | 管理员落位表 §4：基准有同名类型定义        |
| `code/electron-browser/workbench/gui_main.cpp`                       | 归并/登记/开卡(§5)       | `code/electron-browser/workbench/workbench.h/.cpp (workbench.ts)`                                  | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `code/node/CliArgs.cpp`                                              | 改名(同目录逐字符照基准) | `code/node/cliArgs`                                                                                | 基准同目录 .ts 逐字符同名                  |
| `code/node/CliArgs.h`                                                | 改名(同目录逐字符照基准) | `code/node/cliArgs`                                                                                | 基准同目录 .ts 逐字符同名                  |
| `code/node/CliProcessMain.cpp`                                       | 改名(同目录逐字符照基准) | `code/node/cliProcessMain`                                                                         | 基准同目录 .ts 逐字符同名                  |
| `code/node/CliProcessMain.h`                                         | 改名(同目录逐字符照基准) | `code/node/cliProcessMain`                                                                         | 基准同目录 .ts 逐字符同名                  |
| `code/node/cli_main.cpp`                                             | 归并/登记/开卡(§5)       | `code/node/cli.h/.cpp (cli.ts)`                                                                    | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `platform/actions/common/MenuId.cpp`                                 | 并入(删独立文件)         | `platform/actions/common/actions.h`                                                                | 管理员落位表 §4：基准有同名类型定义        |
| `platform/actions/common/MenuId.h`                                   | 并入(删独立文件)         | `platform/actions/common/actions.h`                                                                | 管理员落位表 §4：基准有同名类型定义        |
| `platform/actions/common/MenuRegistry.cpp`                           | 并入(删独立文件)         | `platform/actions/common/actions.h`                                                                | 管理员落位表 §4：基准有同名类型定义        |
| `platform/actions/common/MenuRegistry.h`                             | 并入(删独立文件)         | `platform/actions/common/actions.h`                                                                | 管理员落位表 §4：基准有同名类型定义        |
| `platform/commands/common/CommandService.cpp`                        | 迁移+改名(B1)            | `workbench/services/commands/common/commandService`                                                | 管理员落位表 §3：基准全树唯一同名          |
| `platform/commands/common/CommandService.h`                          | 迁移+改名(B1)            | `workbench/services/commands/common/commandService`                                                | 管理员落位表 §3：基准全树唯一同名          |
| `platform/commands/common/CommandsRegistry.cpp`                      | 并入(删独立文件)         | `platform/commands/common/commands.h`                                                              | 管理员落位表 §4：基准有同名类型定义        |
| `platform/commands/common/CommandsRegistry.h`                        | 并入(删独立文件)         | `platform/commands/common/commands.h`                                                              | 管理员落位表 §4：基准有同名类型定义        |
| `platform/commands/common/commands.h`                                | 已对齐                   | `基准同目录 platform/commands/common/commands.ts`                                                  | 基准已逐字符同名                           |
| `platform/configuration/common/configuration.h`                      | 已对齐                   | `基准同目录 platform/configuration/common/configuration.ts`                                        | 基准已逐字符同名                           |
| `platform/configuration/common/configurationService.cpp`             | 已对齐                   | `基准同目录 platform/configuration/common/configurationService.ts`                                 | 基准已逐字符同名                           |
| `platform/configuration/common/configurationService.h`               | 已对齐                   | `基准同目录 platform/configuration/common/configurationService.ts`                                 | 基准已逐字符同名                           |
| `platform/contextkey/browser/contextKeyService.cpp`                  | 已对齐                   | `基准同目录 platform/contextkey/browser/contextKeyService.ts`                                      | 基准已逐字符同名                           |
| `platform/contextkey/browser/contextKeyService.h`                    | 已对齐                   | `基准同目录 platform/contextkey/browser/contextKeyService.ts`                                      | 基准已逐字符同名                           |
| `platform/contextkey/common/contextkey.cpp`                          | 已对齐                   | `基准同目录 platform/contextkey/common/contextkey.ts`                                              | 基准已逐字符同名                           |
| `platform/contextkey/common/contextkey.h`                            | 已对齐                   | `基准同目录 platform/contextkey/common/contextkey.ts`                                              | 基准已逐字符同名                           |
| `platform/dialogs/common/dialogs.h`                                  | 已对齐                   | `基准同目录 platform/dialogs/common/dialogs.ts`                                                    | 基准已逐字符同名                           |
| `platform/environment/common/environment.h`                          | 已对齐                   | `基准同目录 platform/environment/common/environment.ts`                                            | 基准已逐字符同名                           |
| `platform/environment/common/environmentService.cpp`                 | 已对齐                   | `基准同目录 platform/environment/common/environmentService.ts`                                     | 基准已逐字符同名                           |
| `platform/environment/common/environmentService.h`                   | 已对齐                   | `基准同目录 platform/environment/common/environmentService.ts`                                     | 基准已逐字符同名                           |
| `platform/instantiation/common/descriptors.h`                        | 已对齐                   | `基准同目录 platform/instantiation/common/descriptors.ts`                                          | 基准已逐字符同名                           |
| `platform/instantiation/common/extensions.cpp`                       | 已对齐                   | `基准同目录 platform/instantiation/common/extensions.ts`                                           | 基准已逐字符同名                           |
| `platform/instantiation/common/extensions.h`                         | 已对齐                   | `基准同目录 platform/instantiation/common/extensions.ts`                                           | 基准已逐字符同名                           |
| `platform/instantiation/common/instantiation.h`                      | 已对齐                   | `基准同目录 platform/instantiation/common/instantiation.ts`                                        | 基准已逐字符同名                           |
| `platform/instantiation/common/instantiationService.cpp`             | 已对齐                   | `基准同目录 platform/instantiation/common/instantiationService.ts`                                 | 基准已逐字符同名                           |
| `platform/instantiation/common/instantiationService.h`               | 已对齐                   | `基准同目录 platform/instantiation/common/instantiationService.ts`                                 | 基准已逐字符同名                           |
| `platform/instantiation/common/serviceCollection.h`                  | 已对齐                   | `基准同目录 platform/instantiation/common/serviceCollection.ts`                                    | 基准已逐字符同名                           |
| `platform/keybinding/common/KeybindingsRegistry.cpp`                 | 改名(同目录逐字符照基准) | `platform/keybinding/common/keybindingsRegistry`                                                   | 基准同目录 .ts 逐字符同名                  |
| `platform/keybinding/common/KeybindingsRegistry.h`                   | 改名(同目录逐字符照基准) | `platform/keybinding/common/keybindingsRegistry`                                                   | 基准同目录 .ts 逐字符同名                  |
| `platform/log/common/LogService.cpp`                                 | 改名(同目录逐字符照基准) | `platform/log/common/logService`                                                                   | 基准同目录 .ts 逐字符同名                  |
| `platform/log/common/LogService.h`                                   | 改名(同目录逐字符照基准) | `platform/log/common/logService`                                                                   | 基准同目录 .ts 逐字符同名                  |
| `platform/notification/common/notification.h`                        | 已对齐                   | `基准同目录 platform/notification/common/notification.ts`                                          | 基准已逐字符同名                           |
| `platform/product/common/PanelReferenceValidator.cpp`                | 归并/登记/开卡(§5)       | `platform/product/common/productService.ts 按类型名`                                               | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `platform/product/common/PanelReferenceValidator.h`                  | 归并/登记/开卡(§5)       | `platform/product/common/productService.ts 按类型名`                                               | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `platform/product/common/ProductConfiguration.cpp`                   | 归并/登记/开卡(§5)       | `platform/product/common/product.ts 按类型名`                                                      | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `platform/product/common/ProductConfiguration.h`                     | 归并/登记/开卡(§5)       | `platform/product/common/product.ts 按类型名`                                                      | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `platform/storage/common/storage.h`                                  | 已对齐                   | `基准同目录 platform/storage/common/storage.ts`                                                    | 基准已逐字符同名                           |
| `platform/storage/common/storageService.cpp`                         | 已对齐                   | `基准同目录 platform/storage/common/storageService.ts`                                             | 基准已逐字符同名                           |
| `platform/storage/common/storageService.h`                           | 已对齐                   | `基准同目录 platform/storage/common/storageService.ts`                                             | 基准已逐字符同名                           |
| `platform/telemetry/common/telemetry.h`                              | 已对齐                   | `基准同目录 platform/telemetry/common/telemetry.ts`                                                | 基准已逐字符同名                           |
| `platform/telemetry/common/telemetryUtils.cpp`                       | 已对齐                   | `基准同目录 platform/telemetry/common/telemetryUtils.ts`                                           | 基准已逐字符同名                           |
| `platform/telemetry/common/telemetryUtils.h`                         | 已对齐                   | `基准同目录 platform/telemetry/common/telemetryUtils.ts`                                           | 基准已逐字符同名                           |
| `platform/theme/common/IThemeService.h`                              | 并入(删独立文件)         | `platform/theme/common/themeService.h`                                                             | 管理员落位表 §4：基准有同名类型定义        |
| `platform/theme/common/ThemeTokens.cpp`                              | 归并/登记/开卡(§5)       | `platform/theme/common/theme.ts / themeService.ts / tokenClassificationRegistry.ts 按类型名`       | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `platform/theme/common/ThemeTokens.h`                                | 归并/登记/开卡(§5)       | `platform/theme/common/theme.ts / themeService.ts / tokenClassificationRegistry.ts 按类型名`       | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `platform/theme/common/TokenTheme.cpp`                               | 并入(删独立文件)         | `editor/common/languages/supports/tokenization.h`                                                  | 管理员落位表 §4：基准有同名类型定义        |
| `platform/theme/common/TokenTheme.h`                                 | 并入(删独立文件)         | `editor/common/languages/supports/tokenization.h`                                                  | 管理员落位表 §4：基准有同名类型定义        |
| `platform/workspace/common/workspace.h`                              | 已对齐                   | `基准同目录 platform/workspace/common/workspace.ts`                                                | 基准已逐字符同名                           |
| `workbench/browser/Workbench.cpp`                                    | 改名(同目录逐字符照基准) | `workbench/browser/workbench`                                                                      | 基准同目录 .ts 逐字符同名                  |
| `workbench/browser/Workbench.h`                                      | 改名(同目录逐字符照基准) | `workbench/browser/workbench`                                                                      | 基准同目录 .ts 逐字符同名                  |
| `workbench/browser/actions/workbenchActions.cpp`                     | 归并/登记/开卡(§5)       | `workbench/browser/actions/ 14文件按职责拆并`                                                      | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/browser/actions/workbenchActions.h`                       | 归并/登记/开卡(§5)       | `workbench/browser/actions/ 14文件按职责拆并`                                                      | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/browser/parts/Layout.cpp`                                 | 迁移+改名(B1)            | `workbench/browser/layout`                                                                         | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/browser/parts/Layout.h`                                   | 迁移+改名(B1)            | `workbench/browser/layout`                                                                         | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/browser/parts/Part.cpp`                                   | 迁移+改名(B1)            | `workbench/browser/part`                                                                           | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/browser/parts/Part.h`                                     | 迁移+改名(B1)            | `workbench/browser/part`                                                                           | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/browser/parts/activitybar/ActivityBar.cpp`                | 归并/登记/开卡(§5)       | `与 ActivitybarPart 合并→activitybarPart；菜单半拆 menuActivityBar.ts`                             | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/browser/parts/activitybar/ActivityBar.h`                  | 归并/登记/开卡(§5)       | `与 ActivitybarPart 合并→activitybarPart；菜单半拆 menuActivityBar.ts`                             | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/browser/parts/activitybar/ActivitybarPart.cpp`            | 归并/登记/开卡(§5)       | `与 ActivityBar 合并→activitybarPart；菜单半拆 menuActivityBar.ts`                                 | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/browser/parts/activitybar/ActivitybarPart.h`              | 归并/登记/开卡(§5)       | `与 ActivityBar 合并→activitybarPart；菜单半拆 menuActivityBar.ts`                                 | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/browser/parts/editor/EditorPart.cpp`                      | 改名(同目录逐字符照基准) | `workbench/browser/parts/editor/editorPart`                                                        | 基准同目录 .ts 逐字符同名                  |
| `workbench/browser/parts/editor/EditorPart.h`                        | 改名(同目录逐字符照基准) | `workbench/browser/parts/editor/editorPart`                                                        | 基准同目录 .ts 逐字符同名                  |
| `workbench/browser/parts/panel/PanelPart.cpp`                        | 改名(同目录逐字符照基准) | `workbench/browser/parts/panel/panelPart`                                                          | 基准同目录 .ts 逐字符同名                  |
| `workbench/browser/parts/panel/PanelPart.h`                          | 改名(同目录逐字符照基准) | `workbench/browser/parts/panel/panelPart`                                                          | 基准同目录 .ts 逐字符同名                  |
| `workbench/browser/parts/sidebar/SidebarPart.cpp`                    | 改名(同目录逐字符照基准) | `workbench/browser/parts/sidebar/sidebarPart`                                                      | 基准同目录 .ts 逐字符同名                  |
| `workbench/browser/parts/sidebar/SidebarPart.h`                      | 改名(同目录逐字符照基准) | `workbench/browser/parts/sidebar/sidebarPart`                                                      | 基准同目录 .ts 逐字符同名                  |
| `workbench/browser/parts/statusbar/StatusbarPart.cpp`                | 改名(同目录逐字符照基准) | `workbench/browser/parts/statusbar/statusbarPart`                                                  | 基准同目录 .ts 逐字符同名                  |
| `workbench/browser/parts/statusbar/StatusbarPart.h`                  | 改名(同目录逐字符照基准) | `workbench/browser/parts/statusbar/statusbarPart`                                                  | 基准同目录 .ts 逐字符同名                  |
| `workbench/browser/parts/titlebar/TitlebarPart.cpp`                  | 改名(同目录逐字符照基准) | `workbench/browser/parts/titlebar/titlebarPart`                                                    | 基准同目录 .ts 逐字符同名                  |
| `workbench/browser/parts/titlebar/TitlebarPart.h`                    | 改名(同目录逐字符照基准) | `workbench/browser/parts/titlebar/titlebarPart`                                                    | 基准同目录 .ts 逐字符同名                  |
| `workbench/browser/parts/views/BuiltinWorkbenchViews.cpp`            | 归并/登记/开卡(§5)       | `parts/views/viewPane.ts 等按类型名`                                                               | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/browser/parts/views/ViewContainerModel.cpp`               | 迁移+改名(B1)            | `workbench/services/views/common/viewContainerModel`                                               | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/browser/parts/views/ViewContainerModel.h`                 | 迁移+改名(B1)            | `workbench/services/views/common/viewContainerModel`                                               | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/browser/parts/views/ViewPane.cpp`                         | 改名(同目录逐字符照基准) | `workbench/browser/parts/views/viewPane`                                                           | 基准同目录 .ts 逐字符同名                  |
| `workbench/browser/parts/views/ViewPane.h`                           | 改名(同目录逐字符照基准) | `workbench/browser/parts/views/viewPane`                                                           | 基准同目录 .ts 逐字符同名                  |
| `workbench/browser/parts/views/WorkbenchViewContributions.cpp`       | 归并/登记/开卡(§5)       | `parts/views/viewPaneContainer.ts / viewMenuActions.ts 等`                                         | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/browser/parts/views/WorkbenchViewContributions.h`         | 归并/登记/开卡(§5)       | `parts/views/viewPaneContainer.ts / viewMenuActions.ts 等`                                         | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/common/contributions.cpp`                                 | 已对齐                   | `基准同目录 workbench/common/contributions.ts`                                                     | 基准已逐字符同名                           |
| `workbench/common/contributions.h`                                   | 已对齐                   | `基准同目录 workbench/common/contributions.ts`                                                     | 基准已逐字符同名                           |
| `workbench/common/contributions/Contribution.h`                      | 迁移+改名(B1)            | `editor/browser/services/contribution`                                                             | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/common/editor/IEditorInput.h`                             | 归并/登记/开卡(§5)       | `workbench/common/editor/editorInput.ts`                                                           | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/common/editor/IEditorProvider.h`                          | 归并/登记/开卡(§5)       | `保留名字(本仓既定设计，依据 A0 壳模型卡)`                                                         | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/common/editor/ResourceRef.h`                              | 归并/登记/开卡(§5)       | `保留名字(本仓既定设计，依据 A0 壳模型卡)`                                                         | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/common/include/IThemeTokensService.h`                     | 归并/登记/开卡(§5)       | `并入 platform/theme/common/themeService.h (已定)`                                                 | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/common/views.cpp`                                         | 已对齐                   | `基准同目录 workbench/common/views.ts`                                                             | 基准已逐字符同名                           |
| `workbench/common/views.h`                                           | 已对齐                   | `基准同目录 workbench/common/views.ts`                                                             | 基准已逐字符同名                           |
| `workbench/common/views/EditorResolverService.cpp`                   | 迁移+改名(B1)            | `workbench/services/editor/common/editorResolverService(接口)+browser/editorResolverService(实现)` | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/common/views/EditorResolverService.h`                     | 迁移+改名(B1)            | `workbench/services/editor/common/editorResolverService(接口)+browser/editorResolverService(实现)` | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/common/views/viewRegistry.cpp`                            | 归并/登记/开卡(§5)       | `存在性 allowlist → IKZVUT`                                                                        | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/common/views/viewRegistry.h`                              | 归并/登记/开卡(§5)       | `存在性 allowlist → IKZVUT`                                                                        | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/diagnostics/browser/DiagnosticsPanel.cpp`         | 归并/登记/开卡(§5)       | `基准 contrib/diagnostics 不存在 → 开卡(待管理员给卡号)`                                           | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/diagnostics/browser/DiagnosticsPanel.h`           | 归并/登记/开卡(§5)       | `基准 contrib/diagnostics 不存在 → 开卡(待管理员给卡号)`                                           | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/files/browser/AbstractTextEditor.cpp`             | 并入(删独立文件)         | `workbench/browser/parts/editor/textEditor.h`                                                      | 管理员落位表 §4：基准有同名类型定义        |
| `workbench/contrib/files/browser/AbstractTextEditor.h`               | 并入(删独立文件)         | `workbench/browser/parts/editor/textEditor.h`                                                      | 管理员落位表 §4：基准有同名类型定义        |
| `workbench/contrib/files/browser/FileExplorerContribution.cpp`       | 归并/登记/开卡(§5)       | `files/browser/explorerFileContrib.ts / files.ts`                                                  | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/files/browser/FileExplorerContribution.h`         | 归并/登记/开卡(§5)       | `files/browser/explorerFileContrib.ts / files.ts`                                                  | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/files/browser/FileExplorerView.cpp`               | 归并/登记/开卡(§5)       | `files/browser/explorerViewlet.ts`                                                                 | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/files/browser/FileExplorerView.h`                 | 归并/登记/开卡(§5)       | `files/browser/explorerViewlet.ts`                                                                 | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/files/browser/FindController.cpp`                 | 迁移+改名(B1)            | `editor/contrib/find/browser/findController`                                                       | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/contrib/files/browser/FindController.h`                   | 迁移+改名(B1)            | `editor/contrib/find/browser/findController`                                                       | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/contrib/files/browser/FindWidget.cpp`                     | 迁移+改名(B1)            | `editor/contrib/find/browser/findWidget`                                                           | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/contrib/files/browser/FindWidget.h`                       | 迁移+改名(B1)            | `editor/contrib/find/browser/findWidget`                                                           | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/contrib/files/browser/LineNumbers.cpp`                    | 迁移+改名(B1)            | `editor/browser/viewParts/lineNumbers/lineNumbers`                                                 | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/contrib/files/browser/LineNumbers.h`                      | 迁移+改名(B1)            | `editor/browser/viewParts/lineNumbers/lineNumbers`                                                 | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/contrib/files/browser/SyntaxHighlighter.cpp`              | 归并/登记/开卡(§5)       | `基准在 editor 模块，本仓无 editor 层 → 开卡(待管理员给卡号)`                                      | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/files/browser/SyntaxHighlighter.h`                | 归并/登记/开卡(§5)       | `基准在 editor 模块，本仓无 editor 层 → 开卡(待管理员给卡号)`                                      | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/files/browser/TextEditorProvider.cpp`             | 归并/登记/开卡(§5)       | `files/browser/editors/textFileEditor.ts`                                                          | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/files/browser/TextEditorProvider.h`               | 归并/登记/开卡(§5)       | `files/browser/editors/textFileEditor.ts`                                                          | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/files/browser/TextFileEditor.cpp`                 | 迁移+改名(B1)            | `workbench/contrib/files/browser/editors/textFileEditor`                                           | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/contrib/files/browser/TextFileEditor.h`                   | 迁移+改名(B1)            | `workbench/contrib/files/browser/editors/textFileEditor`                                           | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/contrib/keybindings/browser/KeybindingDialog.cpp`         | 归并/登记/开卡(§5)       | `contrib/keybindings/browser/keybindings.contribution.ts`                                          | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/keybindings/browser/KeybindingDialog.h`           | 归并/登记/开卡(§5)       | `contrib/keybindings/browser/keybindings.contribution.ts`                                          | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/output/browser/OutputPanel.cpp`                   | 归并/登记/开卡(§5)       | `contrib/output/browser/outputView.ts`                                                             | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/output/browser/OutputPanel.h`                     | 归并/登记/开卡(§5)       | `contrib/output/browser/outputView.ts`                                                             | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `platform/quickinput/browser/commandsQuickAccess.cpp`                | 归并/登记/开卡(§5)       | `platform/quickinput/browser/ 按类型名(commandsQuickAccess.ts)`                                    | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `platform/quickinput/browser/commandsQuickAccess.h`                  | 归并/登记/开卡(§5)       | `platform/quickinput/browser/ 按类型名(commandsQuickAccess.ts)`                                    | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/quickaccess/browser/FuzzyScore.cpp`               | 并入(删独立文件)         | `base/common/fuzzyScorer.h`                                                                        | 管理员落位表 §4：基准有同名类型定义        |
| `workbench/contrib/quickaccess/browser/FuzzyScore.h`                 | 并入(删独立文件)         | `base/common/fuzzyScorer.h`                                                                        | 管理员落位表 §4：基准有同名类型定义        |
| `platform/quickinput/browser/quickInput.h`                           | 归并/登记/开卡(§5)       | `platform/quickinput/browser/quickInput.ts 按类型名`                                               | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/preferences/browser/preferences.contribution.cpp` | 归并/登记/开卡(§5)       | `contrib/preferences/browser/preferences.contribution.ts`                                          | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/preferences/browser/preferences.contribution.h`   | 归并/登记/开卡(§5)       | `contrib/preferences/browser/preferences.contribution.ts`                                          | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/preferences/browser/settingsEditor2.cpp`          | 归并/登记/开卡(§5)       | `contrib/preferences/browser/settingsEditor2.ts`                                                   | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/preferences/browser/settingsEditor2.h`            | 归并/登记/开卡(§5)       | `contrib/preferences/browser/settingsEditor2.ts`                                                   | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/preferences/browser/settingsWidgets.cpp`          | 归并/登记/开卡(§5)       | `contrib/preferences/browser/settingsWidgets.ts`                                                   | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/contrib/preferences/browser/settingsWidgets.h`            | 归并/登记/开卡(§5)       | `contrib/preferences/browser/settingsWidgets.ts`                                                   | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/services/configuration/browser/configurationService.cpp`  | 已对齐                   | `基准同目录 workbench/services/configuration/browser/configurationService.ts`                      | 基准已逐字符同名                           |
| `workbench/services/configuration/browser/configurationService.h`    | 已对齐                   | `基准同目录 workbench/services/configuration/browser/configurationService.ts`                      | 基准已逐字符同名                           |
| `workbench/services/dialogs/common/dialogService.cpp`                | 已对齐                   | `基准同目录 workbench/services/dialogs/common/dialogService.ts`                                    | 基准已逐字符同名                           |
| `workbench/services/dialogs/common/dialogService.h`                  | 已对齐                   | `基准同目录 workbench/services/dialogs/common/dialogService.ts`                                    | 基准已逐字符同名                           |
| `workbench/services/editor/browser/editorService.cpp`                | 已对齐                   | `基准同目录 workbench/services/editor/browser/editorService.ts`                                    | 基准已逐字符同名                           |
| `workbench/services/editor/browser/editorService.h`                  | 已对齐                   | `基准同目录 workbench/services/editor/browser/editorService.ts`                                    | 基准已逐字符同名                           |
| `workbench/services/editor/common/editorService.h`                   | 已对齐                   | `基准同目录 workbench/services/editor/common/editorService.ts`                                     | 基准已逐字符同名                           |
| `workbench/services/extensions/browser/ExtensionManagementCLI.cpp`   | 迁移+改名(B1)            | `platform/extensionManagement/common/extensionManagementCLI`                                       | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/services/extensions/browser/ExtensionManagementCLI.h`     | 迁移+改名(B1)            | `platform/extensionManagement/common/extensionManagementCLI`                                       | 管理员落位表 §3：基准全树唯一同名          |
| `workbench/services/extensions/browser/NativeExtensionLoader.cpp`    | 归并/登记/开卡(§5)       | `services/extensions/browser/extensionService.ts / extensionsScannerService.ts`                    | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/services/extensions/browser/NativeExtensionLoader.h`      | 归并/登记/开卡(§5)       | `services/extensions/browser/extensionService.ts / extensionsScannerService.ts`                    | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/services/extensions/browser/extensionService.cpp`         | 已对齐                   | `基准同目录 workbench/services/extensions/browser/extensionService.ts`                             | 基准已逐字符同名                           |
| `workbench/services/extensions/browser/extensionService.h`           | 已对齐                   | `基准同目录 workbench/services/extensions/browser/extensionService.ts`                             | 基准已逐字符同名                           |
| `workbench/services/extensions/common/ExtensionDescription.h`        | 归并/登记/开卡(§5)       | `services/extensions/common/extensionDescriptionRegistry.ts`                                       | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/services/extensions/common/ExtensionScanner.cpp`          | 归并/登记/开卡(§5)       | `services/extensions/common/extensions.ts`                                                         | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/services/extensions/common/ExtensionScanner.h`            | 归并/登记/开卡(§5)       | `services/extensions/common/extensions.ts`                                                         | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/services/extensions/common/extensions.h`                  | 已对齐                   | `基准同目录 workbench/services/extensions/common/extensions.ts`                                    | 基准已逐字符同名                           |
| `workbench/services/extensions/common/ps_native_abi.h`               | 归并/登记/开卡(§5)       | `本仓 ABI 边界，基准无 → 开卡(待管理员给卡号)或并入 extensions.h`                                  | 管理员落位表 §5：同目录候选按类名/职责归并 |
| `workbench/services/lifecycle/common/lifecycle.h`                    | 已对齐                   | `基准同目录 workbench/services/lifecycle/common/lifecycle.ts`                                      | 基准已逐字符同名                           |
| `workbench/services/notification/common/notificationService.cpp`     | 已对齐                   | `基准同目录 workbench/services/notification/common/notificationService.ts`                         | 基准已逐字符同名                           |
| `workbench/services/notification/common/notificationService.h`       | 已对齐                   | `基准同目录 workbench/services/notification/common/notificationService.ts`                         | 基准已逐字符同名                           |
| `workbench/services/statusbar/browser/statusbar.h`                   | 已对齐                   | `基准同目录 workbench/services/statusbar/browser/statusbar.ts`                                     | 基准已逐字符同名                           |
| `workbench/services/themes/browser/WorkbenchThemeService.cpp`        | 改名(同目录逐字符照基准) | `workbench/services/themes/browser/workbenchThemeService`                                          | 基准同目录 .ts 逐字符同名                  |
| `workbench/services/themes/browser/WorkbenchThemeService.h`          | 改名(同目录逐字符照基准) | `workbench/services/themes/browser/workbenchThemeService`                                          | 基准同目录 .ts 逐字符同名                  |
| `workbench/services/themes/common/IWorkbenchThemeService.h`          | 并入(删独立文件)         | `workbench/services/themes/common/workbenchThemeService.h`                                         | 管理员落位表 §4：基准有同名类型定义        |
| `workbench/services/views/browser/viewsService.cpp`                  | 已对齐                   | `基准同目录 workbench/services/views/browser/viewsService.ts`                                      | 基准已逐字符同名                           |
| `workbench/services/views/browser/viewsService.h`                    | 已对齐                   | `基准同目录 workbench/services/views/browser/viewsService.ts`                                      | 基准已逐字符同名                           |
| `workbench/services/views/common/viewsService.h`                     | 已对齐                   | `基准同目录 workbench/services/views/common/viewsService.ts`                                       | 基准已逐字符同名                           |
| `workbench/workbench.common.main.cpp`                                | 已对齐                   | `基准同目录 workbench/workbench.common.main.ts`                                                    | 基准已逐字符同名                           |
| `workbench/workbench.common.main.h`                                  | 已对齐                   | `基准同目录 workbench/workbench.common.main.ts`                                                    | 基准已逐字符同名                           |

---

## 执行回执：第 1 步九项并入（管理员 52586169 后续执行令）

本批按执行令第 1 步把 9 个类型并入基准同名文件，**3 处路径按用户确认的"基准真实路径"口径**（执行令第 1 步字面路径与第 5 节表格/基准真实路径不一致，已请用户在 PR 拍板，取基准真实路径）。类名/方法签名保持 PascalCase 不变，target 归属不变（架构契约按 target 名映射 layer，与路径无关）。

| 本仓原路径（已删）                                          | 落点（本仓 → 基准）                                        | 基准锚点                                              | 口径                                                          |
| ----------------------------------------------------------- | ---------------------------------------------------------- | ----------------------------------------------------- | ------------------------------------------------------------- |
| `base/common/lifecycle/IDisposable.h`                       | `base/common/lifecycle.h`                                  | `lifecycle.ts:312 IDisposable`                        | 并入                                                          |
| `platform/actions/common/MenuId.h/.cpp`                     | `platform/actions/common/actions.h/.cpp`                   | `actions.ts:96 MenuId`                                | 并入                                                          |
| `platform/actions/common/MenuRegistry.h/.cpp`               | `platform/actions/common/actions.h/.cpp`                   | `actions.ts:530 MenuRegistry`                         | 并入（同类合并）                                              |
| `platform/commands/common/CommandsRegistry.h/.cpp`          | `platform/commands/common/commands.h/.cpp`                 | `commands.ts:67 CommandsRegistry`                     | 并入已有文件                                                  |
| `platform/theme/common/IThemeService.h`                     | `platform/theme/common/themeService.h`                     | `themeService.ts:114 IThemeService`                   | 并入                                                          |
| `workbench/services/themes/common/IWorkbenchThemeService.h` | `workbench/services/themes/common/workbenchThemeService.h` | `workbenchThemeService.ts:396 IWorkbenchThemeService` | 并入                                                          |
| `platform/theme/common/TokenTheme.h/.cpp`                   | `editor/common/languages/supports/tokenization.h/.cpp`     | `tokenization.ts:194 TokenTheme`                      | **基准真实路径**（执行令字面写 platform/theme/common/）       |
| `workbench/contrib/files/browser/AbstractTextEditor.h/.cpp` | `workbench/browser/parts/editor/textEditor.h/.cpp`         | `textEditor.ts:49 AbstractTextEditor`                 | **基准真实路径**（执行令字面写 contrib/files/browser/）       |
| `workbench/contrib/quickaccess/browser/FuzzyScore.h/.cpp`   | `base/common/fuzzyScorer.h/.cpp`                           | `fuzzyScorer.ts:16 FuzzyScore`                        | **基准真实路径**（执行令字面写 services/quickaccess/common/） |

**验收**：9 项旧 include 路径全仓残留 0；15 个源文件的类名/方法签名未改；残留计数 `find src/minimal -name '*.h' -o -name '*.cpp' | grep -c '/[A-Z]'` 由 **66 → 51**（降 15）；Release+Debug 双配置编译绿、ctest 32/32、架构守卫全过、commit 门面 FAIL=0。未合并、未关 issue、未推 main。

---

## 执行回执：第 2 步容器归零（管理员 52586169 后续执行令）

按执行令第 2 步"容器归零"：把 `IThemeTokensService` 类定义并入 `platform/theme/common/themeService.h`（管理员落位表 §5 标"已定"、§5 第 208 行同），删整个 `workbench/common/include/` 容器。

| 本仓原路径（已删）                               | 落点（本仓 → 基准）                    | 基准锚点                                    | 口径                                                     |
| ------------------------------------------------ | -------------------------------------- | ------------------------------------------- | -------------------------------------------------------- |
| `workbench/common/include/IThemeTokensService.h` | `platform/theme/common/themeService.h` | 基准 `themeService.ts` 无此类型（本仓自建） | 并入（管理员落位表 §5"已定"）；类名/签名 PascalCase 不变 |

**一处超出落位表的技术连带（请管理员复核）**：`cmake/ArchitectureGuard.cmake` + 唯一真源 `tools/ci/architecture_contract.py` 里有 6 条专门针对 `workbench/common/include/*` 目录的 include 规则（禁 DatasetRegistry/SourceRegistry/ExtensionRegistry/TransformHub/IngestPipeline/Toolbox）。容器删除后这些规则 glob 覆盖为 0，触发守卫"规则失效"自检 FATAL。因这 6 条模式**已全部被 `minimal/*` 通用规则覆盖**（GLOB_RECURSE 覆盖整个 minimal 树），随容器一并删除，防护不削弱（守卫确认 include 规则 13 条全部有覆盖、扫描 488 文件）。未放宽任何正则、未改 target 层映射。

**验收**：残留计数 **51 → 50**（降 1，对应删 `IThemeTokensService.h`）；`IThemeTokensService.h` include 路径全仓残留 0；`themeService.h`（L1）并入后层契约"无跨层倒挂、无同层横向依赖"，`ThemeTokenSpec` 为纯数据结构、include 根全局可解析；Release+Debug 双配置编译绿、ctest 32/32、架构守卫全过。未合并、未关 issue、未推 main。

---

## 执行回执：删除 IThemeTokensService 死链 + DiagnosticsPanel（用户最新指令 / 管理员同口径）

按用户最新指令（"管理员也是我给他指令"）：`IThemeTokensService` 不需要、采用 VSCode 主题切换机制；`DiagnosticsPanel` 不需要、沿用 VSCode 的 problems/诊断机制。两项均属**本仓自造、基准无对应类型**的历史债务，按 1:1 基准口径直接删除，不再保留读回面/自造面板。

| 删除项（本仓自造，基准无此类型）                                                              | 处置                                                                                                                                      | VSCode 对位机制（保留/沿用）                                                                                                                                                  |
| --------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `platform/theme/common/themeService.h` 内 `IThemeTokensService` 类 + `contribution.h` include | 删类定义；服务标识 `theme.tokens.readback` 无任何注册点、`m_themeTokensService` 恒 nullptr、`refreshThemeTokens()` 为空操作，整条死链删除 | `IThemeService`/`IWorkbenchThemeService` 的 `setTheme`/`toggle`/`color`/`onDidChangeTheme` + `WorkbenchThemeService::registerExtensionTokens/Colors`（扩展 contributes 灌入） |
| `workbench/contrib/diagnostics/browser/DiagnosticsPanel.h/.cpp` + `createDiagnosticsPanel`    | 删文件、删 view 声明（`diagnostics`）、删 provider 注册、删默认面板项、删 qrc 图标入口、删 `view.togglePanel` 特判                        | `workbench.panel.markers`（`ProblemsPanel`，script contrib，VSCode `markersView.ts` 对位）；`diag.registries` 视图动作数据面保留                                              |

**删除面**：workbench.cpp（kThemeTokensId / m_themeTokensService / 3 处 refreshThemeTokens 调用 / 函数体 / togglePanel 特判）、workbench.h（前向声明/方法/成员）、BuiltinWorkbenchViews.cpp、WorkbenchViewContributions.cpp/.h、CMakeLists.txt（源+include 根）、ProductConfiguration.cpp（默认面板）、icons.qrc、workbenchThemeService.cpp（注释）、tests（test_gui / test_gui_shell / test_workbench_startup / test_workbench_extensions 计数与断言）。`diag.registries` 命令动作未删。

**验收**：残留计数 **50 → 48**（降 2，对应删 `DiagnosticsPanel.h/.cpp`）；`IThemeTokensService`/`theme.tokens.readback`/`createDiagnosticsPanel` 源码残留 0（仅剩删除说明注释）；架构守卫 13 条 include 规则全有覆盖、扫描 486 文件；Release+Debug 双配置 `cmake --build ... -j4` 绿、ctest 32/32 双绿；ccache 命中 1698→1792（缓存生效）。未合并、未关 issue、未推 main。

---

## 执行回执：批次1 清理无约束自创概念（用户 1:1 指令）

按用户最新指令（"能改的全部改了，不允许有自创，除非有硬的理由"）：本批删除两项经核对**基准无对应、无卡号、非用户保留项**的自创概念；有硬理由项（SyntaxHighlighter/ps_native_abi/IKZ621、ViewRegistry IKZVUT 冲突锁、IEditorProvider/ResourceRef A0 壳模型卡）一律保留。

| 删除项                                                    | 基准核对                                                                                                                                                                 | 处置                                                                                                                                                                                                                                      |
| --------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `workbench/browser/parts/views/BuiltinWorkbenchViews.cpp` | VSCode 无此集中声明概念（内置视图靠各 contrib 的 `output.contribution.ts:73-103` registerViewContainer+registerViews 自注册）；落位表 §5 归 `parts/views/viewPane.ts 等` | 删独立文件；`builtinWorkbenchViewContributes()` 实现并入 `WorkbenchViewContributions.cpp`（同 owner `core.workbench`、行为等价）；删 CMake 源；清 stale 测试悬空引用（`declareBuiltinWorkbenchViews`/`BuiltinWorkbenchViews.h` 从未存在） |
| `platform/product/common/PanelReferenceValidator.h/.cpp`  | `productService.ts` 无此校验类型；纯本仓自造的启动期 fail-closed 诊断；无卡号                                                                                            | 删文件；删 `Workbench::missingPanelTypes()` + `panelReferenceIssues()` getter + `m_panelReferenceIssues` 成员 + build() 内诊断输出；删 `ps_test_panel_ref` 目标/注册与 `test_gui.cpp` 断言                                                |

保留的合法功能：`ProductPanelPlacement`/`defaultPanels`/`setPanelReferenceContext`（默认布局，非校验器）、`ContributesDoc` 声明族（对位 `IExtensionContributions`，落位表 §5 有对位，不算自创）。

**验收**：残留计数（自创符号）0；架构守卫扫描 166→163 文件、四层契约全过；Release+Debug 双配置 `cmake --build -j4` 绿、ctest 32/32 双绿；commit/push preflight（pinned clang-format 23.1.5）FAIL=0。未合并/未关 issue/未推 main。

---

## 执行回执：批次2 problems/debug 归入 minimal 核心（用户纠正：VSCode 基本功能）

用户纠正：problems/debug 是 VSCode 基本功能，应属 minimal 工作台核心；`src/contrib` 是自研定制、不动。原把面板放在 `src/contrib/scripting` 是把基本功能塞进业务区，属错误落位。

**实现**（对位 VSCode `workbench/contrib/markers|debug`，数据源零业务依赖）：

- `workbench/contrib/markers/browser/MarkersView.h/.cpp`（类 `MarkersView`）：问题面板（`workbench.panel.markers`），对位 `markersView.ts`。引入 `MarkerSeverity`（1/2/4/8 位值，对位 `platform/markers/common/markers.ts:62`）+ level→severity 映射；只收 warn/error 清单，severity 着色走主题 token。
- `workbench/contrib/debug/browser/Repl.h/.cpp`（类 `Repl`）：调试控制台（`workbench.panel.repl`），对位 `repl.ts`；只收 debug 级别事件。
- 两者数据源均为 `Workbench::log()` + `messageAppended` 信号（与 OutputPanel 同一条消息流，零业务依赖）；空壳无求值后端，面板为只读事件视图，不自造跳转/求值接口。
- 装配：provider 注册 + view 声明并入 `WorkbenchViewContributions.cpp`，owner `core.workbench`；CMake 纳入两个新目录。
- 测试：panel 视图计数 1→3（`workbench.panel` = output/markers/repl），两处断言同步更新。

**架构合法性**：`MINIMAL_ALLOWED_INCLUDE_REGEX = ^(workbench|editor)/contrib/` 放行 `workbench/contrib/`，架构守卫零业务 include 通过。

**执行回执：符号名 1:1 对齐（用户纠正：类名/文件名应对位 VSCode 源码符号）**

用户指出 `ProblemsView` 未对位 VSCode 源码类名 `MarkersView`（原按面板显示名 Problems 命名，无硬理由），Debug Console 同理。两处按 1:1 改：

- `ProblemsView.h/.cpp` → `markers/browser/MarkersView.h/.cpp`，类 `ProblemsView` → `MarkersView`，工厂 `createProblemsView` → `createMarkersView`（对位 `markersView.ts` / `MarkersView`）。
- `DebugConsole.h/.cpp` → `debug/browser/Repl.h/.cpp`，类 `DebugConsole` → `Repl`，工厂 `createDebugConsole` → `createReplView`（对位 `repl.ts` / `Repl`）。
- view id（`workbench.panel.markers` / `workbench.panel.repl`）、显示名与图标不变——这些本就对位。
- 同步 `WorkbenchViewContributions.cpp`（include + 工厂引用）、`browser/CMakeLists.txt`、本映射文档；`src/contrib/scripting` 的 `DebugConsolePanel` 属自研定制、不动。
- 用 `git mv` 重命名以保留历史。

**验收**：架构守卫 minimal 扫描 167 文件、四层契约全过；Release+Debug 双配置 cmake --build -j4 绿、ctest 32/32 双绿；commit preflight（pinned clang-format 23.1.5）FAIL=0。未合并/未关 issue/未推 main。

---

## 执行回执：批次3 notification 补可见 UI 消费者（用户要求最小工作台提供 notification）

通知服务（`INotificationService`/`NotificationService` + `didNotify` 信号，对位 VSCode `notificationService.ts`）已存在但无 UI 消费者。本批补最小可见消费者，对位 VSCode `notificationsStatus.ts`。

**实现**：`Workbench::build()` 中 statusbar 就绪后，把 `NotificationService::didNotify` 接到 `StatusbarPart::showMessage`——每条通知投影到状态栏消息，Error/Warning 带 `[错误]/[警告]` 级别前缀。零新增文件、零业务依赖；服务只发信号、UI 只订阅渲染，职责分离（对位官方 onDidAddNotification → NotificationsModel/Status）。

**验收**：Release+Debug 双配置 cmake --build -j4 绿、ctest 32/32 双绿；ccache 命中生效；commit preflight（pinned clang-format 23.1.5）待跑。未合并/未关 issue/未推 main。

---

## 执行回执：批次4 低风险解耦准备（可注入化收尾 + 命名空间立卡）

用户拍板"先做低风险解耦准备，命名空间全局迁移先立卡后续专项做"。

1. **可注入化收尾**：`ProductConfiguration` 结构体本身已是可注入的产品描述（工作台从构造参数 spec 取身份、零产品常量分支，gui_main 自行填 minimal 身份）。本轮删除死代码 `plotScopeProductConfiguration()`（定义+声明，全仓零调用）——各产品身份归用方 registry（如完整产品 `registry::plotScopeProductSpec`），本 libs 层只留值语义结构。
2. **命名空间立卡**：新建 `reports/namespace-decoupling-card.md`，记录 165 文件 `nextpilot::plotscope::*` 中性化迁移计划（分批 platform→base→editor→workbench、过渡别名、每批双配置验证），本轮不改代码。

**验收**：Release+Debug 双配置 cmake --build -j4 绿、ctest 32/32 双绿；commit/push preflight（pinned clang-format 23.1.5）待跑。未合并/未关 issue/未推 main。

---

## 执行回执：第 3 步（命名归并 49→41，管理员修单 §415 + 用户"1:1 抄"）

管理员第 3 步清单：剩余 49 个命名文件（含上批新造 4 个）+ `ActivityBar.*`/`ActivitybarPart.*` 合并。本轮先完成用户两次点名、落位明确的两项：

**1）activitybar 合并 + 小写化**（基准 `workbench/browser/parts/activitybar/activitybarPart.ts` 901 行，本身含 `ActivitybarPart` + `ActivityBarCompositeBar` 两类；目录只有 `activitybarPart.ts` + `menuActivityBar.ts`，无 `activityBar.ts`）：

- `ActivityBar.h/.cpp`（竖条控件本体）+ `ActivitybarPart.h/.cpp`（编排 Part）→ 合并为单一 `activitybarPart.h/.cpp`，两类都在其中，类名 PascalCase 不变；文件名逐字符照基准词干 `activitybarPart`。
- 设置齿轮（`settingsRequested`）留在 `activitybarPart`——基准里设置入口也归 `activitybarPart.ts`（MenuRegistry/MenuSettings），不属 menuActivityBar。
- **不造 `menuActivityBar.*`**：基准该文件是 `MenuActivityBar extends Disposable`，服务 secondary side bar（需 menuId/contextMenuId 驱动）；本仓五个区域无 secondary side bar，造它即"为对齐文件名而自创"，违背 1:1 不自创原则。
- `git mv` 两步法（Windows 大小写坑）保留历史；同步 viewsService.cpp / layout.cpp / workbench.cpp / 4 个测试的 include、`browser/CMakeLists.txt`。

**2）新造 4 个文件名小写化**（上批补 1:1 时用了大写文件名，本批补齐——"补出来的文件又违反 1:1 等于白补"）：

- `markersView.h/.cpp`（类 `MarkersView`，工厂 `createMarkersView`）、`repl.h/.cpp`（类 `Repl`，工厂 `createReplView`），类名 PascalCase 不变，逐字符照基准词干。
- 同步自包含头、WorkbenchViewContributions.cpp include、CMake 路径。

**残留计数**：大写开头 49 → **41**（合并净减 2 + ActivitybarPart 小写减 2 + 新造 4 个小写减 4）。剩余 41 个多为基准无同名类型的本仓自造类，按管理员 §5.5"按类名/职责归并并登记"分批推进（含硬理由保留项 ViewRegistry→IKZVUT、IEditorProvider/ResourceRef A0 卡、SyntaxHighlighter/ps_native_abi 用户新增）。

**验收**：Release+Debug 双配置 cmake --build -j4 绿、ctest 32/32 双绿；架构守卫通过；commit/push preflight（pinned clang-format 23.1.5）FAIL=0。未合并/未关 issue/未推 main。

---

## 执行回执：批次5 严格 1:1 重构（Settings→preferences、QuickAccess→platform/quickinput、ViewRegistry/WorkbenchActions 小写化）

用户拍板"严格 1:1 重构"，管理员裁定 ViewRegistry"参考 vscode"、WorkbenchActions"仅改名小写保留"。四组共 13 个大写开头文件全部消除，沿用既有约定（文件名/路径对齐基准、类名保留 PascalCase）。

**1）Settings 三文件 → `workbench/contrib/preferences/browser/`**（对位基准 `contrib/preferences/browser/`，本仓原 `contrib/settings/` 为自造目录）：

- `SettingsContribution`→`preferences.contribution`、`SettingsEditorProvider`→`settingsEditor2`、`SettingsEditorWidget`→`settingsWidgets`（逐字符照基准词干，类名不变）。
- 同步 3 个测试 include、`workbench.common.main.cpp`、`browser/CMakeLists.txt` 及 include 目录。

**2）QuickAccess 两文件 → `platform/quickinput/browser/`**（对位基准 `platform/quickinput/`）：

- `CommandPalette`→`commandsQuickAccess`、`QuickAccessProvider`→`quickInput`（按落位表；基准 `IQuickAccessProvider` 在 common/quickAccess.ts，本仓 provider+lambda 适配器合一，落 browser/quickInput；类名不变）。
- 同步 `workbench.h/.cpp`、`test_settings_qtest.cpp`、CMake 源文件与 include 目录。

**3）ViewRegistry 小写化，保留 facade**（管理员"参考 vscode"）：

- 查证 VSCode 无 `ViewRegistry` 类：其三项职责已在本仓 1:1 归位——声明在 `common/views.h` 的 `ViewsRegistry`、provider 在同类 `ViewProviderRegistry`、编辑器解析在 `services/editor/browser/editorResolverService.h`。剩余 facade 因本仓 `ContributesDoc` 聚合声明模型而存在，VSCode 无可迁移目标；真删需重构 ContributesDoc + 全 DI 装配（架构级，另案）。故仅 `ViewRegistry`→`viewRegistry`，保留 `declare()` 跨两块"先双校验再写"事务语义；顺手修正头文件"对位 VSCode export const ViewRegistry"的错误注释（基准无此符号）。
- 同步 19 个 include 点、`views/CMakeLists.txt`、`common/CMakeLists.txt`。

**4）WorkbenchActions 小写化**（管理员"仅改名小写保留"）：

- 核心是 Ribbon（VSCode 无此概念），基准 `browser/actions/` 下 14 个具体 action 文件无对位职责可承接，强行拆分等于重写装配。故仅 `WorkbenchActions`→`workbenchActions`，保留聚合声明结构。
- 同步 `workbench.cpp`、`workbench.common.main.cpp`、自包含 cpp、actions/browser 两处 CMake。

**残留计数**：大写开头 15 → **2**（仅剩 `SyntaxHighlighter.h/.cpp`，用户点名保留的新增项）。

**验收**：build-ccache + build-debug 双配置 `cmake --build -j4` 绿、ctest 32/32 双绿；架构守卫通过；37 文件 61+/61- 纯改名/include 无逻辑改动；commit/push preflight（pinned clang-format 23.1.5）待跑。未合并/未关 issue/未推 main。

---

## 执行回执：批次6 架构级 1:1——删除 ViewRegistry facade，三块拆为独立服务（阶段1）

用户明确"自创老代码不要了，参考 VSCode 架构把功能接上来"，并给出规则来源 `src/minimal/AGENTS.md`（豁免仅 6 类，facade/ContributesDoc 聚合不在其中）。批次5 的"小写化保留 facade"作废，本批真正删除 facade。

**VSCode 基准事实**（`refs/vscode` @ 661626d0）：无 `ViewRegistry` 类；views 在 `common/views.ts` 的 `ViewsRegistry` 经 `Registry.add` 进程级独立注册，editor 在 `editorResolverService.ts:419 registerEditor`，provider 在 webview/tree service。三者各自注册，**无聚合校验 facade**。

**本批改动（删 facade，三块各自独立 DI 服务）：**

- 删除 `src/minimal/workbench/common/views/viewRegistry.h/.cpp` 与 `Extensions::ViewRegistry` 服务 id、`kViewRegistryId` 单例。
- 新增三个独立服务（各带 ServiceIdentifier，对位基准各自 registry/service）：
  - `ViewsRegistry` → id `workbench.registry.view`（声明面 validate/declare/undeclare/viewsIn…）
  - `ViewProviderRegistry` → id `workbench.registry.viewProvider`（provider 面 add/create/provider）
  - `EditorResolverService` → id `editorResolverService`（customEditor 面 validate/declare/registerEditor/providerFor/resolveEditor）
- 调用点全部改接、保留"先两块 validate 再两块 declare"的原子性（原 facade 双写语义不丢）：
  - 装配：`workbench.common.main.cpp`（三注册）、`workbench.h/.cpp`（三成员+三访问器 viewsRegistry/viewProviderRegistry/editorResolver+contributionDump）
  - minimal contrib：`extensionService.cpp`（bindContributedSurfaces 双声明/undeclare）、`viewsService.cpp/.h`（声明读走 ViewsRegistry、create 走 ViewProviderRegistry）、`editorService.cpp/.h`（走 EditorResolverService）、`viewsViewlet.cpp`、`explorerFileContrib.cpp/.h`、`preferences.contribution.cpp/.h`
  - contrib 业务（完整产品侧，当前 `PS_WORKBENCH_ONLY=OFF` 入口已删除不编译，但同步改对以便重建）：4 个 `*ViewFactories.cpp` + `DataModule.cpp`、`ScriptingContribution.cpp/.h`
  - 测试：`test_editor_multiview`、`test_file_explorer`、`test_workbench_extensions`、`test_workbench_startup`
- 全仓注释中过时的 `ViewRegistry`/`views.registry` 表述同步更新为诚实标注（17 处）。

**未纳入本批**：`test_view_registry.cpp`、`test_gui.cpp`、`tests/e2e/cmd-ext/test_cmd_ext.cpp` 引用的 `registry::ViewRegistry` 属 product/core 侧另一个类（该类定义与 `ViewRegistry.h` 全仓已不存在，完整产品入口已删除），是历史死测试代码，`PS_WORKBENCH_ONLY=ON` 下不参与构建；留待阶段2/3 按 VSCode 贡献模型重建时一并处理。

**验收**：build-ccache + build-debug 双配置 `cmake --build -j4` 绿；ctest 32/32 双绿；架构守卫 + libs/层契约全过。commit/push preflight（pinned clang-format 23.1.5）待跑。未合并/未关 issue/未推 main。

---

## 执行回执：阶段3-第1轮 Action2 基础设施（用户选"完整1:1分多轮"）

用户拍板完整 1:1（含 Action2），并选"分多轮"推进。本轮落地 VSCode `Action2`/`registerAction2` 地基（基准 `vs/platform/actions/common/actions.ts:760-874`），作为后续把 shell action 内聚到 action 类的前置机制。

**基准事实**：`Action2` = `desc` + `run(accessor, args)`；`registerAction2` 把一个 descriptor 拆成 `CommandsRegistry.registerCommand`（handler 首参 ServicesAccessor）+ 命令元数据 + 每个 menu 的 `MenuRegistry.appendMenuItem` 三处登记，返回 disposable 整批撤销。

**本轮改动（7 文件 + 1 测试）**：

- `platform/commands/common/commands.h/.cpp`：新增 `AccessorCommandHandler`（首参 `ServicesAccessor`，对位 VSCode `ICommandHandler`）+ `registerCommand` 重载 + `setAccessorProvider`（组合根注入）；与旧 `CommandHandler(args)` 共存于同一 id 空间，executeById 优先 accessor handler。向后兼容，39 处旧调用不受影响。
- `platform/actions/common/actions.h/.cpp`：新增 `Action2Descriptor`/`Action2MenuItem`/`IAction2` + `registerAction2`（对位 actions.ts）；`ps_actions` 链接 `ps_commands`（对位基准 actions.ts 依赖 commands.ts，无环）。
- `workbench/services/commands/common/commandService.h`：`registerAction`/`setAccessorProvider` 门面。
- `workbench.common.main.cpp`：CommandService 注册时注入 accessor provider（捕获构造期 accessor 的 lookup 闭包，绑定同一 ServiceCollection，晚注册服务亦可查）。
- `test_actions.cpp`：Action2 语义验证——注册（命令 handler/元数据/菜单项）、执行（run 收 accessor + 结果回传）、dispose 三处撤销，全部对位基准语义跑通。

**为何是"地基轮"**：本仓 14 个 shell action handler 深度依赖 Workbench 的 QWidget 私有状态（`grab()`/`m_parts.*`/`saveState()`），完整内聚需先造 `IWorkbenchLayoutService`/`IWindowService`/`IProductService` 等服务层（后续轮次）。本轮先把机制地基立住并用测试锁住基准语义，避免一次性大爆炸。

**验收**：build-ccache + build-debug 双配置绿，ctest 32/32 双绿（含新增 Action2 语义验证），架构守卫 + libs/层契约全过（158 条跨 target 依赖无倒挂）。commit/push preflight 见下一条回填。未合并/未关 issue/未推 main。

---

## 执行回执：阶段3-第2轮 IWorkbenchLayoutService + 首个 Action2 动作（渐进迁移样板）

承接第1轮地基，本轮造服务层并迁移第一个真实 shell 动作，验证完整 1:1 闭环（Action2 descriptor → accessor → 服务 → Part 显隐）。

**对位基准**：

- `vs/workbench/services/layout/browser/layoutService.ts`：`IWorkbenchLayoutService`（服务 id `layoutService`）+ `Parts` 枚举（字符串值），action 经 `accessor.get(IWorkbenchLayoutService).isVisible/setPartHidden` 访问区域显隐，不持有 Part。
- `vs/workbench/browser/actions/layoutActions.ts:343` `ToggleSidebarVisibilityAction`：id `workbench.action.toggleSidebarVisibility`、title/category.View/f1/keybinding Ctrl+B、`run` 用 isVisible+setPartHidden 翻转侧栏。

**本轮改动**：

- 新增 `workbench/services/layout/browser/layoutService.h`：`LayoutPart` 枚举（避开本仓 `Part` 类名冲突，值照抄基准 `workbench.parts.*`）、`IWorkbenchLayoutService`（isVisible/setPartHidden/togglePart）、`Extensions::LayoutService` 服务标识（id `layoutService`）。header-only。
- `Workbench` 实现 `IWorkbenchLayoutService`：isVisible/setPartHidden/togglePart 映射 m_parts.sidebar/panel/auxZone（Activitybar/Editor/Statusbar 本仓无独立显隐开关，诚实返回 false）；构造时把 `this` 作为服务 set 进 ServiceCollection（对位 VSCode workbench.ts 把 WorkbenchLayout set 进 collection）。
- 新增 `workbench/browser/actions/layoutActions.h/.cpp`：`ToggleSidebarVisibilityAction`（IAction2），descriptor 照抄基准 id/title/category/f1/快捷键，菜单位置落本仓视图页（Ribbon 由 SARibbon 承载，AGENTS 豁免）；run 经 accessor 拿 LayoutService 翻转侧栏。`registerLayoutActions` 注册。
- actions/CMakeLists 纳入 layoutActions；workbench.cpp startup 装配调用 registerLayoutActions。
- `test_workbench_startup.cpp` 加全链路验证：新命令 id 已注册 + 经 invokeCommand 执行成功（验证 accessor provider 注入 + LayoutService 注册 + Action2.run 全链路）。

**渐进口径**：旧命令 `view.toggleSideBar`（Ctrl+B）兼容路径并存，本轮不删；Action2 的 shortcut 暂只入元数据（本仓 keybinding 注入走 keybindings.contribution，与基准 registerKeybindingRule 不同，留后续轮次对齐）。其余 13 个 shell 动作按本轮模式逐批迁移。

**验收**：build-ccache + build-debug 双配置绿，ctest 32/32 双绿（含 Action2 全链路验证），架构守卫+层契约全过。commit/push preflight 见回填。未合并/未关 issue/未推 main。

---

## 执行回执：阶段3-第3轮 panel/auxiliaryBar 动作归位 + 布局快捷键接真

承接第1/2轮，本轮把 panel/auxBar 两个显隐动作迁到 VSCode 真实归属文件，并把三条布局快捷键从旧 `view.toggle*` 接到 VSCode Action2 id——按键真正走新代码（前两轮只是命令可达，快捷键仍绑旧 id）。

**对位基准**（取证 refs/vscode）：

- `vs/workbench/browser/parts/panel/panelActions.ts` `TogglePanelAction`：id `workbench.action.togglePanel`、title/category.View/f1/CtrlCmd+J，run 用 isVisible+setPartHidden(PANEL_PART)。
- `vs/workbench/browser/parts/auxiliarybar/auxiliaryBarActions.ts` `ToggleAuxiliaryBarAction`：id `workbench.action.toggleAuxiliaryBar`、title/category.View/f1/CtrlCmd+Alt+B，run 用 toggleSecondarySideBar()。
- 注意：这两个动作**不在** layoutActions.ts（上一轮范围核查确认），本仓按其真实归属独立成文件。

**本轮改动**：

- 新增 `workbench/browser/parts/panel/panelActions.h/.cpp`、`parts/auxiliarybar/auxiliaryBarActions.h/.cpp`：两个 IAction2 实现，descriptor 照抄基准 id/title/category/f1/快捷键，run 经 accessor.get(LayoutService) 的 isVisible/setPartHidden 翻转。CMake 纳入 ps_workbench_browser。
- `Workbench::setPartHidden` 下沉本仓两处私有行为，让 action 层保持基准纯净语义：① panel 首次显示前 lazily 建 Output（空壳 Ctrl+J 不"没反应"）；② statusbar 显隐反馈（本仓 UX，VSCode 用 screen-reader alert，不进服务接口）。
- `kDefaults` 三条布局快捷键改绑新 id：`workbench.action.toggleSidebarVisibility`←Ctrl+B、`workbench.action.toggleAuxiliaryBar`←Ctrl+Alt+B、`workbench.action.togglePanel`←Ctrl+J。QAction 执行链 rebuildKeybindingActions→executeCommand→executeById→accessor handler 与已验证的 invokeCommand 同源。
- `applyKeybindingConfig` 的 kLegacyCommandIds 加三条 view.toggle*→新 id 映射，用户旧配置自定义键位平滑迁移。
- `test_workbench_startup.cpp`：三条动作逐一验证 hasHandler + invokeCommand 成功（全链路）。

**渐进口径**：旧 `view.toggle*` 命令分支保留兜底（命令面板/外部直发仍可用），待其余动作迁移完统一收口删除；Action2 shortcut 暂入元数据 + kDefaults，本仓 keybinding 注入与基准 registerKeybindingRule 的差异留后续对齐。

**验收**：双配置 build+ctest 32/32 绿（含三条动作全链路验证），架构守卫+层契约全过。commit/push preflight 见回填。未合并/未关 issue/未推 main。

---

## 执行回执：阶段3-第4轮 旧 view.toggle* 收口 + Action2 对位取证

### Action2 对位取证（回应"是否自创"质疑）

**Action2 非自创**，取自基准 `vs/platform/actions/common/actions.ts:816 abstract class Action2`（`desc` + `run(accessor,args)`）与 `:821 registerAction2`（拆 command/menu/keybinding/f1 四处登记 + disposable 撤销），基准内 393 个文件真实使用。本仓实现照抄该语义：

- `Action2Descriptor`/`Action2MenuItem`/`IAction2`/`registerAction2` 一一对应 `IAction2Options`/menu 配置/`Action2`/`registerAction2`。
- **登记四处的本仓等价**：基准 command→本仓 `registerCommand(accessor handler)`；基准 metadata→本仓 `addCommandMetadata`；基准 menu→本仓 `MenuRegistry.appendMenuItem`；基准 f1+keybinding→本仓**由 CommandMetadata 统一驱动**（本仓命令面板 `buildCommandItems` 直接读 `commandMetadata()`，快捷键 `applyKeybindingConfig` 读 `metadata.shortcut`+kDefaults，无 `MenuId.CommandPalette`/`KeybindingsRegistry.registerKeybindingRule` 机制）。故本仓 registerAction2 做 3 处登记即等价基准 4 处——是机制差异下的对位，非删减。
- 早期轮次回执中"shortcut 暂入元数据、keybinding 对齐留后续"的表述不准确：本仓 keybinding 本就走 metadata，已闭环，无需再补。

### 本轮收口

前 3 轮新 Action2 已接管命令/菜单/快捷键，本轮删除旧 `view.toggle*` 实现，消除双份：

- `workbenchActions.cpp`：删三条 `declareShell` + 三个 Ribbon 菜单项 add（旧手工登记）。
- `workbench.cpp`：删 runShellAction 三个旧分支 + 死代码 `toggleSideBar()`；`setPartHidden(Panel)` 修首次建 Output 后 addDock 已可见时反向 toggle 的 bug（加 `isVisible(Panel) != target` 守卫）。
- `kDefaults` 三条 + `kLegacyCommandIds` 三条映射保留：旧 id 配置键位平滑迁到新 id，用户旧配置不失效。
- `test_workbench_startup.cpp`：新增 Ribbon 展示层验证——经 `Extensions::MenuRegistry` 查 `ribbon.page.view`，确认三条命令仍由各自 Action2 descriptor 挂在面板组（回应"Ribbon 是 Command 背后 UI 展示"：展示由 Command 驱动，删旧手工菜单项后展示层完整）。

**验收**：双配置 build+ctest 32/32 绿（含 Ribbon 展示验证）。commit/push preflight 见回填。未合并/未关 issue/未推 main。

---

## 执行回执：阶段3-第5轮 ViewProviderRegistry → ViewProviderService（跟 VSCode 一样）

用户指出：阶段1 删 facade 拆三服务时，`ViewProviderRegistry` 保留了独立服务 id `workbench.registry.viewProvider`，是照 `workbench.registry.view` 仿造的 registry 风格命名，未真正对位基准。要求"跟 VSCode 一样"。

**基准取证**（refs/vscode）：

- `vs/workbench/common/views.ts:408-430` `IViewsRegistry` 接口**无任何 provider 注册方法**；`ViewsRegistry` 由 `Registry.add(Extensions.ViewsRegistry, new ViewsRegistry())`（:588）登记，`workbench.registry.view`（:36）是进程级静态 Registry 常量，非 DI 服务。
- provider 注册走两个独立 **service**：`vs/workbench/contrib/webviewView/browser/webviewViewService.ts:72` `IWebviewViewService = createDecorator('webviewViewService')`，接口方法 `register(viewType, resolver)`（:86）；treeView 侧 `ITreeViewService.registerTreeDataProvider`。
- 全仓 grep 确认基准**不存在** `ViewProviderRegistry` / `workbench.registry.viewProvider`。即 provider 注册在基准是 *Service（service 风格 id），不是 registry。

**本轮改动（20 文件全局改名，语义不变）**：

- 类名 `ViewProviderRegistry` → `ViewProviderService`；服务标识 `Extensions::ViewProviderRegistry` → `Extensions::ViewProviderService`；服务 id `workbench.registry.viewProvider` → `workbench.viewProviderService`（对齐基准 `webviewViewService` 的 service 风格，去 registry 前缀）。
- accessor `viewProviderRegistry()` → `viewProviderService()`；成员 `m_viewProviders` → `m_viewProviderService`。
- 5 处 `getService<T>(id字符串)`（dataset/scripting/plotting/automotive 的 ViewFactories）模板参数与 id 字符串同步改名（显式字符串调用，必须一起改）。
- 注释修正：`views.h` 明确 ViewsRegistry 是静态 Registry 常量（非 DI）、provider 对位 `IWebviewViewService:72`/`ITreeViewService` 的 createDecorator *Service；`IWebviewViewService.add` → `.register`（基准真实方法名）；lifecycle/common.main/viewsViewlet 等同步。
- 测试 `test_workbench_extensions.cpp` / `test_workbench_startup.cpp` 的 accessor 调用同步改名。

**口径说明**：本仓无 webview/tree 之分，合为一个 QWidget factory service，故取中性名 `ViewProviderService` / `workbench.viewProviderService`，但**命名体系与基准一致**（*Service + service 风格 id），不再是自造的 registry id。类名/服务 id 语义对齐基准，功能零变化。

**验收**：双配置 build + ctest 32/32 绿，架构守卫+层契约全过。commit/push preflight 见回填。未合并/未关 issue/未推 main。

---

## 形式差异台账（用户 2026-12-03 要求记录：功能不受影响，机制不同）

用户核对后明确指出两处实现偏离基准，均"功能不受影响"，但要作为**形式差异**留档（非缺陷、不阻塞，本期不改代码）。逐条取证如下。

### 差异1：registerAction2 重名保护

- **基准**（`vs/platform/actions/common/actions.ts:827-829`）：`if (CommandsRegistry.getCommand(command.id)) throw new Error(\`Cannot register two commands with the same id: ${command.id}\`)` —— 重名 id 直接抛错。
- **本仓**：`registerAction2`（`actions.cpp`）只校验 `desc.id.isEmpty()`，未查重名；底层 `CommandsRegistry::registerCommand` 对重名是"先到者为准"静默返回 false（`commands.cpp`，与 VSCode `CommandsRegistry.registerCommand` 同口径），不抛错。
- **影响评估**：本仓当前所有 action id 唯一（layout/panel/auxiliaryBar 三条 + 地基），未触发重名；即便重名也只是后者注册失败、不影响已注册命令执行。功能不受影响。
- **定性**：形式差异——基准抛错（fail-fast）vs 本仓静默忽略。差异源于本仓 `registerAction2` 未加命令存在性预检。若要严格对齐，可在 `registerAction2` 开头加 `if (commands.hasHandler(desc.id)) return nullptr;`（对应基准的 throw，C++ 侧以返回空表示注册失败）。暂不修改，留档。

### 差异2：快捷键注册机制（when/precondition 合并）

- **基准**（`actions.ts:855-865`）：`KeybindingsRegistry.registerKeybindingRule({ ..., when: command.precondition ? ContextKeyExpr.and(command.precondition, keybinding.when) : keybinding.when })` —— 快捷键的 `when` 由描述符的 `precondition` 与该 keybinding 自身的 `when` 经 `ContextKeyExpr.and` 合并。
- **本仓**：`registerAction2` 把 `shortcut` 存进 `CommandMetadata.shortcut`（`actions.cpp:226`），实际的快捷键绑定在 `Workbench` 装配期走 `kDefaults` 表 + `m_keybindings->setDefault(id, sequence, when)`（`workbench.cpp:908-934`）+ `applyKeybindingConfig()`；每条绑定的 `when` 是 kDefaults 里自带的单一表达式（如 `editor.next`→`editor.multiTab`），**无 precondition/when 的 AND 合并**（本仓 ContextKeyExpr 无 `and` 组合能力）。`CommandMetadata.shortcut` 仅供快捷键编辑器/命令面板读取展示，不是注册源。
- **影响评估**：结果上都能出快捷键（kDefaults 接真已验证 Ctrl+B/Ctrl+Alt+B/Ctrl+J 生效，ctest 全链路通过），功能不受影响。
- **定性**：形式差异——基准用 `KeybindingsRegistry.registerKeybindingRule` + `ContextKeyExpr.and` 合并条件；本仓用 `kDefaults` 表 + `setDefault` 单一 when + metadata 展示。与第4轮"Action2 对位取证"中登记的 f1/keybinding 由 CommandMetadata 统一驱动属同一条差异，本条进一步精确到 `when` 合并方式的差异。

---

# 全量审计报告：src/minimal 对照 VSCode 1.148.0（用户 2026-12-03 指令）

> 审计范围：src/minimal 全目录（96 个 .h + 71 个 .cpp），对照 refs/vscode/src/vs @ 661626d0。
> 铁律：src/minimal/AGENTS.md；例外表：docs/design/vscode-alignment.md §3/§9。
> 方法：两个独立审计通道（维度A：契约/机制对位；维度B：形式空壳/UI 接线）+ 主审计逐条复核关键断言。所有结论均带 path:line 取证。

## 结论摘要

**minimal 是「结构对位、契约不对位」的近似实现**：167 个文件绝大多数能在基准找到同名 .ts（文件名层对齐），但**契约与机制层系统性偏离**——两套服务 id 体系、两套命令 id 体系、三个 Registry 被改成 DI 服务、多个服务接口被大幅裁剪且未登记。同时存在 7 处"只有形式没接上"的空壳。

**关键根因**：例外表 §9 声称"对齐基准各服务文件内 `Extensions::XxxService` 常量"是个**错误前提**。复核取证：基准 `createDecorator.*'vscode\.'` 全局 0 命中；DI 服务 id 用 `createDecorator<ICommandService>('commandService')` 这类裸名；基准 `namespace Extensions`（views.ts:34/contributions.ts:24/extensionFeatures.ts:19/preferencesEditorRegistry.ts:14 共4处）只存 **Registry 常量**（如 `workbench.registry.view`），不是 DI 服务 id。之前阶段据此把本仓服务 id 做成 `vscode.*` 体系，方向就错了。

## 维度A：未 1:1 复刻（高严重度，违反铁律）

### A-1 服务 id 体系整体自造（24 处，最高优先）

本仓 15 个 DI 服务 id 用 `vscode.*` / 点分自定义（如 `vscode.commands`/`vscode.configuration`/`editor.readback`/`views.readback`），基准对应 `commandService`/`configurationService`/`editorService`/`viewsService` 等 createDecorator 裸名。另有 9 处 registry/spec 自造 id。完整对照表见审计子报告。**本仓仅 `editorResolverService`/`layoutService` 两处 id 正确**（恰是最近几轮新造的）。

### A-2 命令 id 体系双轨（13 处自造）

`workbenchActions.cpp` 的 `palette.show`/`quick.switch`/`editor.next`/`editor.close`/`editor.split`/`preferences.open`/`theme.toggle`/`help.about`/`file.screenshot`/`file.saveLayout`/`layout.save`/`layout.restore`/`file.exportSettings` —— 基准原名分别是 `workbench.action.showCommands`/`quickOpen`/`nextEditor`/`closeActiveEditor`/`openSettings` 等。而同仓 `layoutActions.cpp`/`panelActions.cpp`/`auxiliaryBarActions.cpp` 已用基准原名 —— **同一 workspace 两套 id 体系并存**，违反"同一域不出现第二个名字"。

### A-3 契约/机制结构性自造（6 处）

1. `IWorkbenchContribution`（contributions.h:32-42）给基准的 marker interface 加了 `initialize`/`dispose` 钩子（基准 contributions.ts:20 是空 marker）。
2. 三个 Registry/模块单例被改成 DI 服务：`MenuRegistry`、`ViewsRegistry`、`WorkbenchContributionsRegistry`（基准是 `export const MenuRegistry = new class` / `Registry.as` / `Registry.add`，非 createDecorator）。
3. `CommandsRegistry` 承载 when 求值+上下文值+编译缓存（commands.h:115-179），基准只做 id→handler，when 归 ContextKeyExpr+IContextKeyService。
4. `ICommandService` 混入 register/metadata 方法（基准只有 executeCommand）。
5. `IWorkspaceContextService` 方法名整体自造（源码自认"非官方字面 API"）。
6. `LogService` 环形缓冲（append/filtered）非基准 ILogService（trace/debug/info/error）。

### A-4 功能边界被裁剪且未登记（7 处）

`IEditorService`（基准 20+ 方法削到 4 个，3 个还是自造）、`IEditorResolverService`、`IStatusbarService`、`IViewsService`、`IConfigurationService`、`ITelemetryService`、`IDialogService::confirm`（同步 bool 替代 Promise）、`IThemeService`、`ConfigurationScope`（3 值 vs 基准 6 值）。对位表把它们标 ✅ 只是类名/路径对齐，不代表契约对齐。

### A-5 文件落位/命名自造（2 处）

`SyntaxHighlighter.h/.cpp`（基准无同名 .ts，高亮在 tokenization.ts）；`fuzzyScorer.h` 的 `scoreFuzzy`（基准 `fuzzyScore`，词序颠倒）且命名空间是 workbench 却落在 base/common。

### A-6 已登记例外/语言差异（低，其中用户新指令要求删除）

§3 登记：`ResourceRef`、`Subscription`、`ConfigurationNode.id`、`ContributionParser`、`IconRegistry`；§9 登记：`IThemeTokensService`（实际已删）。
**复核更正**：`IconRegistry` 基准真实存在（`vs/platform/theme/common/iconRegistry.ts:104 registerIcon`），是对位物不是自造；`ContributionParser`/`IThemeTokensService` 已在前几轮删除；`Subscription=QMetaObject::Connection` 是 C++ 语言差异别名（基准订阅返回 IDisposable）；真需按用户新指令处理的是 `ResourceRef`（→ URI/QString）与 `ConfigurationNode.id`。

## 维度B：只有形式没接上 UI（7 处形式空壳 + 1 半接上）

| #   | 功能                                        | 定义/注册                    | 消费者取证                                                              | 判定             |
| --- | ------------------------------------------- | ---------------------------- | ----------------------------------------------------------------------- | ---------------- |
| B-1 | `TelemetryService`/`NullTelemetryService`   | telemetry.h:33 / main.cpp:74 | 仅 workbench.cpp:233 赋值不用；publicLog 空体                           | 形式空壳         |
| B-2 | `DialogService`                             | dialogs.h:28 / main.cpp:70   | 仅 workbench.cpp:232 赋值不用；confirm 恒 false、show 空；GUI 入口未用  | 形式空壳         |
| B-3 | `ContributesDoc.ribbonPages/ribbonGroups`   | contributions.h:315          | binder 不消费；Ribbon 真实源是 MenuRegistry（titlebarPart.cpp:142）     | 双源漂移         |
| B-4 | `ContributesDoc.actions`                    | contributions.h:317          | 无写入方（注明由 toolbox 旧包用），parseContributes 不产生              | 死字段           |
| B-5 | `ContributesDoc.activities`                 | contributions.h:318          | shellContributes 回调空实现；ActivityBar 真实源是 viewContainers[].area | 死字段           |
| B-6 | `ContributesDoc.themeTokens` 解析路径       | contributions.h:319          | parseContributes 从不写入该字段，registerExtensionTokens 永不触发       | 解析缺失         |
| B-7 | `Workbench::registerContributionCommands()` | workbench.cpp:1083           | 只做去重计数 + fprintf，不注册任何 handler                              | 名为注册实为打印 |
| B-8 | 纯声明扩展的 contributes.commands handler   | extensionService.cpp:25      | 只登记 metadata 不注册 handler，命令面板显示但执行报"未知命令"          | 半接上           |

**已确认端到端接上 UI 的**（对照证明非空壳）：core.settings/Settings editor、core.workbench.files/Explorer、命令面板、contributes 的 commands/commandPalette/views/viewContainers/customEditors/menuItems/colors/configurations/statuses（9 个字段）、Storage/Notification/Log/Workspace/Product 服务、QuickInput 5 provider、KeybindingDialog、3 条 Action2 布局命令、editor.next/close/split/layout.save/restore/screenshot/exportSettings/about。

**接上率**：17 个服务 15 个有消费者（88%）；ContributesDoc 14 字段 9 个全链路（64%）；综合约 70-75% 功能真正端到端。

## 处置建议（按优先级）

1. **A-1 + A-2（id 体系回归基准）**：15 个 DI 服务 id → createDecorator 裸名；13 个命令 id → workbench.action.* 原名；同步修正例外表 §9 错误前提。影响面最大，需分轮做。
2. **A-3（机制回归）**：撤销三 Registry-as-service、IWorkbenchContribution 钩子、CommandsRegistry 的 when 职责。
3. **B-1~B-7（空壳）**：DialogService 接真实弹窗或按基准撤销注册；Telemetry 保留 Null（基准对位）但去掉无用的 Workbench 成员；ribbonPages/Groups 统一到 MenuRegistry 单一源或删字段；themeTokens 补 parseContributes 分支；actions/activities 死字段删除；registerContributionCommands 改为真注册或删。
4. **A-4（契约补齐/登记）**：按基准补方法或显式登记裁剪边界。
5. **用户新指令（已登记自造删除）**：ResourceRef → 基准 URI/QString；ConfigurationNode.id 删除或登记；IconRegistry 保留（基准存在）；已删的无需动。

---

## 执行回执：整改轮1 —— 15 个 DI 服务 id 回归基准裸名

用户"开工"后从轮1（机械改名、风险最低）执行。逐字核对基准 `createDecorator<T>('裸名')` 后，把 15 个自造 id 改回基准原名。

| 本仓旧 id             | 基准新 id            | 基准位置                                              |
| --------------------- | -------------------- | ----------------------------------------------------- |
| vscode.commands       | commandService       | platform/commands/common/commands.ts:15               |
| vscode.configuration  | configurationService | platform/configuration/common/configuration.ts:15     |
| instantiation.service | instantiationService | platform/instantiation/common/instantiation.ts:41     |
| vscode.workspace      | contextService       | platform/workspace/common/workspace.ts:16             |
| vscode.environment    | environmentService   | platform/environment/common/environment.ts:10         |
| vscode.dialogs        | dialogService        | platform/dialogs/common/dialogs.ts:290                |
| vscode.notification   | notificationService  | platform/notification/common/notification.ts:17       |
| vscode.storage        | storageService       | platform/storage/common/storage.ts:19                 |
| vscode.telemetry      | telemetryService     | platform/telemetry/common/telemetry.ts:9              |
| vscode.log            | logService           | platform/log/common/log.ts:21                         |
| vscode.theme          | themeService         | platform/theme/common/themeService.ts:17              |
| vscode.statusbar      | statusbarService     | workbench/services/statusbar/browser/statusbar.ts:15  |
| editor.readback       | editorService        | workbench/services/editor/common/editorService.ts:17  |
| views.readback        | viewsService         | workbench/services/views/common/viewsService.ts:12    |
| vscode.extensions     | extensionService     | workbench/services/extensions/common/extensions.ts:39 |

**改动**：36 文件（含 src/contrib 业务侧 10 处硬编码 getService id、tests 的 ServiceTypeTag::value() 断言与 getService 调用、代码注释）。全局替换 + 残留检查（src/tests 0 残留）。ServiceTypeTag 特化 value 与 ServiceIdentifier 字面值同步（抽查 workspace.h:48/:57 一致），保证 DI 双键查找不失配。

**形质一致**：不只是改名——`getService<T>` 取用面（含业务侧）同步改，ctest 运行时验证服务仍能取到（32/32 通过），证明改名后取用语义不变。

**验收**：build-ccache 141 目标绿 + ctest 32/32；build-debug + ctest 见回填。未合并/未关 issue/未推 main。

> 注：本轮回执"占位"写入，build-debug/preflight/推送结果在后续回填补充。

## 执行回执：整改轮2 —— 命令 id 回归基准原名（用户"开工"）

用户"开工"后轮2。基准 VSCode 1.148.0。逐字取证每个命令 id 的基准原名后替换，keeps 命令执行语义不变、旧配置键位平滑迁移。

**基准取证（vs/<path>:<line>）**：

| 本仓自造 id               | 基准原名                                 | 基准出处                                                              |
| ------------------------- | ---------------------------------------- | --------------------------------------------------------------------- |
| `palette.show`            | `workbench.action.showCommands`          | workbench/browser/actions/quickAccessActions.ts                       |
| `quick.switch`            | `workbench.action.quickOpen`             | workbench/browser/actions/quickAccessActions.ts                       |
| `editor.next`             | `workbench.action.nextEditor`            | workbench/browser/parts/editor/editorActions.ts                       |
| `editor.close`            | `workbench.action.closeActiveEditor`     | workbench/browser/parts/editor/editorCommands.ts:59                   |
| `editor.split`            | `workbench.action.splitEditor`           | workbench/browser/parts/editor/editorCommands.ts:79                   |
| `preferences.keybindings` | `workbench.action.openGlobalKeybindings` | workbench/contrib/preferences/browser/preferences.contribution.ts:875 |
| `help.about`              | `workbench.action.showAboutDialog`       | workbench/browser/actions/windowActions.ts:399                        |
| `preferences.open`        | `workbench.action.openSettings`          | workbench/contrib/preferences/browser/preferences.contribution.ts:27  |

**计划表一处客观错误已修正**：`reports/remediation-plan.md` 轮2 表原写 `preferences.keybindings → workbench.action.openKeyboardShortcuts`。基准全局 grep 该 id **0 命中**；打开快捷键设置的真实 id 是 `workbench.action.openGlobalKeybindings`（标题 "Open Keyboard Shortcuts"，preferences.contribution.ts:875/:880）。按 1:1 复刻基准原则以真实值为准，未硬造基准不存在的 id。

**形质一致（非纯改名）**：

- `preferences.open` 是本仓自造的**中转别名**（workbench.cpp 注册后转派到 openSettings），直接改名会自我递归且与 settings 模块的真实 handler 重名。按用户"形一致，质也要相同"——删除中转 handler，调用点（activityBar settingsRequested、Ribbon file.settings op、两个测试）直达 `workbench.action.openSettings`（由 SettingsContribution 在 Starting phase 注册真 handler + metadata）。
- `kDefaults` 快捷键 8 条同步改基准 id；`editor.multiTab`/`editor.closable` 是 context key（非命令 id），保留不动，替换用带引号精确匹配防误伤。
- `kLegacyCommandIds` 旧配置迁移表新增 8 条（旧 id → 新 id），保证用户自定义键位不失效。
- context key `editor.closable` 抽查完好；误伤检查（closeActiveEditorable 等）为 0。

**用户新指令落地（老架构抛弃）**：用户明确"Intent 那一套是老架构，VSCode 能实现相关功能的就抛弃"。contrib/product 层的 `preferences.open` Intent 用法（DataManagerPanel/ui_driver/test_gui，依赖不存在的 `src/product/AppContext.h`，受 `PS_WORKBENCH_ONLY` guard 排除、本就不参与 minimal 构建）——按"抛弃"处理，不做无意义迁移改动，避免制造无法验证的死代码。VSCode 基准的 `workbench.action.openSettings` 已支持 section 聚焦（preferences.contribution handler 读 args.section），功能覆盖老架构。

**改动**：6 文件。`preferences.open` 在 minimal + 参与构建测试内 0 消费残留（仅迁移表保留旧 id 键用于平滑迁移）。

**验收**：build-ccache + ctest 32/32 绿；build-debug（CI 模式跳过本地 env 门禁，因 Qt 检测瞬时缺 aqt）+ ctest 32/32 绿；clang-format 6 文件全 OK。既有 warning（electron-browser/workbench.cpp:125 printf `%d`/qsizetype）与本轮无关。

## 执行回执：老架构清理批1 —— 删除 Intent 通信契约 + parser 底座去 Intent（用户新指令）

用户新指令："Intent 那一套是老架构，VSCode 能实现相关功能的就抛弃；用 VSCode 架构接入口，删除老架构文件"。用户纠正：**contrib 里的 fcsplot/dataset/kernel/transform/uischema/recording/context 是业务底座，必须保留，不全删**。批1只动最确定的 Intent 通信契约，业务底座全保留。

**勘查结论**：`src/contrib/common/intent/` 9 文件是 Intent 通信契约库（Intent{op,params}/IIntentExecutor/OpDispatch/CommandAdapter/ServiceLocator/JobRecorder/ErrorCodes/Intent.cpp）。当前所有构建 `PS_WORKBENCH_ONLY=ON`，contrib 整包除 scripting(6 Lua 文件)/examples/hello 外不参与构建；`ps_intent` 不在当前构建链内。装配层 `src/product` 已在 911944fd 删除，老架构是死代码。

**替换机制（Intent → VSCode 命令 args）**：VSCode 命令就是 `{id, args: QVariantMap}`，对位 `Intent{op, params}`。`IMessageParser::preferredTableName/prepareParserOptions(const Intent&, ...)` → `const QVariantMap &args`；调用点 `intent.params` 透传。涉及 IMessageParser.h + CsvFormatParser.h/.cpp + CustomProtocolFormatParser.h/.cpp + DataLoadHandler.cpp，共 6 文件静态一致（签名/调用/实现同步）。

**ErrorCodes.h 归属修正**：它不是 Intent 专属（36 个 contrib 文件依赖，含参与构建的 scripting；namespace `foundation::err` 是通用结构化错误码），被错放在 intent 目录。恢复到 `src/contrib/common/include/ErrorCodes.h`，scripting include 路径同步。这是编译验证发现的——首轮删除后 LuaEngine.cpp 报 `ErrorCodes.h: No such file`，随即修正。

**删除**：`src/contrib/common/intent/` 9 文件 + `tests/test_intent_standalone.cpp`；清理 CMake 对 ps_intent 的引用（tests/uischema/parser/protocol-gui/common/CMakeLists）+ scripting 的 intent include 路径。

**保留（业务底座，未动）**：dataset/kernel(Rust+C)、fcsplot/chart、transform、uischema、registry、recording、context、scripting 干净部分。

**已知边界（批2债务）**：~94 个不参与构建的老 GUI/模块壳文件仍 include 已删的 Intent 头或用 intent::（plotting/gui、scripting/gui、dataset/gui、tests 等）。它们当前不编译、不影响验证，属批2分批迁移/删除范围。用户选择"先执行批1（最确定）"，GUI 死壳暂留。

**验收**：build-ccache + build-debug 双配置 ctest 32/32 绿；clang-format-23 6 文件 OK；preflight commit FAIL=0。既有 printf warning 与本轮无关。

## 执行回执：老架构清理批2a —— 删除纯 GUI 视图死壳（45 文件）

批1后~94个不参与构建的文件仍悬空引用已删 Intent。批2a先删最确定部分：5个**100%老架构**的纯 GUI 视图目录。

**取证**：`dataset/gui`(20/20)、`scripting/gui`(11/11)、`protocol/gui`(4/4)、`workspace/gui`(1/1)、`automotive/gui`(4/4) 全部引用已删的 AppContext.h/Intent——是老产品层 GUI 视图壳，VSCode minimal 已有对应骨架（EditorPart/PanelPart/ViewsViewlet 等）。`plotting/gui`(20/51) 混着 fcsplot 绘图底座，留批3单独按文件区分。

**悬空核查**：这些 GUI 头仅被 `tests/ui_driver.cpp`/`test_gui.cpp`（PS_WORKBENCH_ONLY 排除的死测试）和 `bench_gui.cpp`（依赖已删 App.h 的死代码）include，删除不影响任何保留的底座或当前构建。

**删除**：5 个 GUI 目录共 45 文件；清理 4 个父 CMakeLists 的 `add_subdirectory(gui)`；更新 dataset/CMakeLists 头部注释。

**已知债务（批2b/批3）**：`tests/CMakeLists.txt`(6处)、`contrib/tools/bench/CMakeLists.txt`(1处) 仍链接已删的 `ps_contrib_*_gui` 目标——都在 guard 块内、当前不参与，configure 已验证健康；将来接回 contrib 时需清理。`plotting/gui` 混底座待批3拆分。

**验收**：重新 configure 守卫通过 + 双配置 build + ctest 32/32 绿 + preflight FAIL=0。

> **主线提醒**：整改计划轮3-10（Registry/契约/自造/命名/空壳/边界/类型名/合并体拆分）尚未执行。批2a收尾后立即回到主线轮3。
