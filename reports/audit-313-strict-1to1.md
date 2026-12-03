# !313 完整 1:1 审计（2026-12-03，head `7c0a1ab0`）

判据只有三条，不带任何主观裁量：

1. **文件名**：与基准 `src/vs/<同路径>.ts` 的词干逐字符一致（`actionbar` 不是 `actionBar`）。
2. **类型名**：类/接口/枚举/结构体名必须等于基准同文件里的类型名；不造 `I` 前缀，不造 `Descriptor` / `Spec` / `Entry` 这类后缀。
3. **位置**：同名类型必须位于基准同一个文件里。

内容可以裁剪：基准有、本仓没有的成员不算违例。名称、位置、存在性不一致才算。

## 结论总览

| 项                                          | 数量                  |
| ------------------------------------------- | --------------------- |
| 本仓 `src/minimal` 源文件                   | 167                   |
| 基准同路径存在                              | 162                   |
| 基准无同路径                                | 5                     |
| 定义的类型（剔除 Qt / SARibbon / 前置声明） | 170                   |
| 与本仓同路径基准文件类型集合不符            | 102（分布 54 个文件） |
| 其中基准全库无同名类型                      | 74                    |
| 文件命名残留 PascalCase                     | 1                     |

---

## 一、文件命名（1 项）

| 本仓                                                       | 基准         | 处置                                                                     |
| ---------------------------------------------------------- | ------------ | ------------------------------------------------------------------------ |
| `workbench/contrib/files/browser/SyntaxHighlighter.h/.cpp` | 基准无此文件 | owner 已定保留；但文件名仍按规则应小写化，或并入 `textEditor.h` 后删文件 |

## 二、文件存在性（5 项，基准无同路径）

| 本仓                                                       | 基准                                                                            | 判定                                                                                                                                     |
| ---------------------------------------------------------- | ------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------- |
| `workbench/browser/actions/workbenchActions.h/.cpp`        | `workbench/browser/actions/` 下有 14 个 `*Actions.ts`，无 `workbenchActions.ts` | **违例**：合并体。应按职责拆并到 `layoutActions` / `navigationActions` / `helpActions` / `windowActions` / `workspaceActions` 等基准文件 |
| `workbench/contrib/files/browser/SyntaxHighlighter.h/.cpp` | 无                                                                              | owner 保留项，但需登记卡号或并入 `textEditor.h`                                                                                          |
| `workbench/services/extensions/common/ps_native_abi.h`     | 无                                                                              | owner 保留项，需登记卡号                                                                                                                 |

## 三、类型名必须改（已核基准，给原名与位置）

| 本仓现名                           | 基准原名                                                                  | 基准位置                                                                        | 所在本仓文件                                                                |
| ---------------------------------- | ------------------------------------------------------------------------- | ------------------------------------------------------------------------------- | --------------------------------------------------------------------------- |
| `IAction2`                         | `Action2`（`abstract class`）                                             | `platform/actions/common/actions.ts:816`                                        | `platform/actions/common/actions.h`                                         |
| `Action2Descriptor`                | `IAction2Options`                                                         | `actions.ts:812`                                                                | 同上                                                                        |
| `Action2MenuItem`                  | `IMenuItem`                                                               | `actions.ts`                                                                    | 同上                                                                        |
| `MenuSpec` / `MenuGroupSpec`       | `IMenuItem` / `IMenuGroup`                                                | `actions.ts`                                                                    | 同上                                                                        |
| `CommandMetadata`                  | `ICommandMetadata`                                                        | `platform/commands/common/commands.ts`                                          | `platform/commands/common/commands.h`                                       |
| `DialogSeverity`                   | `Severity`                                                                | `base/common/severity.ts`                                                       | `platform/dialogs/common/dialogs.h`                                         |
| `Notification`                     | `INotification`                                                           | `platform/notification/common/notification.ts`                                  | `platform/notification/common/notification.h`                               |
| `LineNumbers`                      | `LineNumbersOverlay`                                                      | `editor/browser/viewParts/lineNumbers/lineNumbers.ts`                           | 同名文件                                                                    |
| `Dimension`                        | `IDimension`                                                              | `editor/common/core/2d/dimension.ts` 对应 `base/browser/dom.ts` 的 `IDimension` | `editor/common/core/2d/dimension.h`                                         |
| `Theme`（theme.h）                 | `ITheme`                                                                  | `platform/theme/common/theme.ts`                                                | `platform/theme/common/theme.h`                                             |
| `ThemeTokens`                      | `TokenTheme`                                                              | `editor/common/languages/supports/tokenization.ts:194`                          | `platform/theme/common/theme.h` → 应并入 `tokenization.h`                   |
| `Theme`（workbenchThemeService.h） | `ITheme`                                                                  | 同上                                                                            | `workbench/services/themes/browser/workbenchThemeService.h`                 |
| `EditorGroup`                      | `EditorGroupView`                                                         | `workbench/browser/parts/editor/editorGroupView.ts`                             | `parts/editor/editorPart.h`                                                 |
| `ActivityBar`                      | 基准无此类，只有 `ActivitybarPart`                                        | `parts/activitybar/activitybarPart.ts`                                          | `parts/activitybar/activitybarPart.h` → 合并进 `ActivitybarPart`            |
| `StatusBarItem` / `StatusbarEntry` | `IStatusbarEntry`                                                         | `workbench/services/statusbar/browser/statusbar.ts`                             | `parts/statusbar/statusbarPart.h`、`editor/browser/services/contribution.h` |
| `TitlebarPart`                     | `BrowserTitlebarPart` / `MainBrowserTitlebarPart`                         | `parts/titlebar/titlebarPart.ts`                                                | `parts/titlebar/titlebarPart.h`                                             |
| `ExtensionDescription`             | `IExtensionDescription`                                                   | `platform/extensions/common/extensions.ts`                                      | `services/extensions/common/extensionDescriptionRegistry.h`                 |
| `ProductConfiguration`             | `IProductConfiguration`                                                   | `base/common/product.ts`                                                        | `platform/product/common/product.h`                                         |
| `NullTelemetryService`（类）       | `NullTelemetryServiceShape`（类）；`NullTelemetryService` 是 `const` 实例 | `platform/telemetry/common/telemetryUtils.ts:29/46`                             | `platform/telemetry/common/telemetryUtils.h`                                |
| `StorageService`                   | `IStorageService`                                                         | `platform/storage/common/storage.ts`                                            | `platform/storage/common/storageService.h`                                  |
| `LayoutPart`                       | `Part`                                                                    | `workbench/browser/part.ts`                                                     | `services/layout/browser/layoutService.h`                                   |
| `IDescriptor`                      | `SyncDescriptor`                                                          | `platform/instantiation/common/descriptors.ts`                                  | `platform/instantiation/common/descriptors.h`                               |
| `SingletonServiceDescriptor`       | `SyncDescriptor0`                                                         | 同上                                                                            | `platform/instantiation/common/extensions.h`                                |
| `CliProcessMain`                   | `CliMain`                                                                 | `code/node/cliProcessMain.ts`                                                   | `code/node/cliProcessMain.h`                                                |
| `FileExplorerContribution`         | `ExplorerFileContributionRegistry`                                        | `contrib/files/browser/explorerFileContrib.ts`                                  | `explorerFileContrib.h`                                                     |
| `FileExplorerView`                 | `ExplorerViewPaneContainer`                                               | `contrib/files/browser/explorerViewlet.ts`                                      | `explorerViewlet.h`                                                         |
| `OutputPanel`                      | `OutputViewPane`                                                          | `contrib/output/browser/outputView.ts`                                          | `outputView.h`                                                              |
| `SettingsContribution`             | `SettingsEditorContribution`                                              | `contrib/preferences/browser/preferences.contribution.ts`                       | `preferences.contribution.h`                                                |
| `SettingsEditorProvider`           | `SettingsEditor2`                                                         | `contrib/preferences/browser/settingsEditor2.ts`                                | `settingsEditor2.h`                                                         |
| `SettingsEditorWidget`             | `SettingListWidget` / `ObjectSettingDropdownWidget` 家族                  | `contrib/preferences/browser/settingsWidgets.ts`                                | `settingsWidgets.h`                                                         |

## 四、类型放错文件（名字对、位置错）

| 类型                  | 现所在                                              | 基准所在                                                                                   |
| --------------------- | --------------------------------------------------- | ------------------------------------------------------------------------------------------ |
| `IAction`             | `base/browser/ui/actionbar/actionbar.h`             | `base/common/actions.ts`                                                                   |
| `MarkerSeverity`      | `workbench/contrib/markers/browser/markersView.h`   | `platform/markers/common/markers.ts`                                                       |
| `Parts`（enum）       | `workbench/browser/workbench.h`                     | `workbench/services/layout/browser/layoutService.ts`                                       |
| `CommandPalette`      | `platform/quickinput/browser/commandsQuickAccess.h` | `workbench/contrib/quickaccess/browser/commandPalette.ts`                                  |
| `QuickAccessProvider` | `platform/quickinput/browser/quickInput.h`          | 基准 `platform/quickinput/browser/quickAccess.ts` 无同名类，需按基准再核，若确无则不属此类 |

## 五、基准确无同名，需登记或挂卡（74 项，按族）

### 5.1 低代码声明层（最大一块，17 项）

`ContributesDoc`、`ContributedView`、`ContributedViewContainer`、`ContributedCommand`、`ContributedMenuItem`、`ContributedColor`、`ContributedStatus`、`ContributedCustomEditor`、`ContributedEditorSelector`、`CommandPaletteMenuItem`、`ConfigurationNode`、`ConfigurationPropertySchema`、`ParseIssue`、`ParseResult`，以及 `editor/browser/services/contribution.h` 的 `UiAction`、`ViewTitleActionSpec`、`ItemContextSpec`、`ThemeTokenSpec`、`StatusSide`、`ActivityItem`。

基准对应的是 `IExtensionContributions` 及其子接口（`platform/extensions/common/extensions.ts`、`workbench/common/views.ts`、`platform/configuration/common/configurationRegistry.ts` 等分散强类型）。本仓把所有 contribution 收进一个 JSON 文档再解析成上述结构，**这是自建的声明层，不是 1:1**。要么按基准拆成强类型，要么挂一张卡并写清对位关系。

### 5.2 native 扩展体系（7 项）

`NativeCapability`、`NativeExtensionCandidate`、`NativeProviderDecl`、`NativeScanReport`、`NativeProvider`、`NativeProviderContribution`、`NativeLoadResult`。

基准只有 web extension host（`extensionHostKind`），无 native provider 概念。属本仓自建能力，需挂卡。

### 5.3 Qt / SARibbon 适配（2 项）

`RibbonPageDescriptor`、`RibbonGroupDescriptor`。SARibbon 是 Qt 第三方，基准无，属实现形式差异，可登记为形式差异（不挂卡）。

### 5.4 owner 保留项（3 项）

`IEditorInput`、`IEditorProvider`、`ResourceRef`（A0 壳模型卡点名）；`SyntaxHighlighter`、`ps_native_abi`（owner 已确认保留）。

### 5.5 其余自造（需逐个给依据或挂卡）

`ActivityBar` 之外的 `KeybindingConflict`（冲突检测）、`ProductPanelPlacement`（默认布局）、`ContextKeyScope`、`ContributionDump`、`PendingExtension`、`IntentDispatch`、`LambdaQuickAccessProvider`、`KeybindingDialog`、`TextEditorProvider`、`TextFileInput`、`ConfigurationLayer`、`ConfigurationInspect`、`ConfigurationScope`、`Diagnostic`、`ViewProviderService`（基准是 `IWebviewViewService`，本仓合并 provider 表，已在卡面形式差异第 4 条登记）。

容器型私有结构 `Entry`（3 处）、`ProviderEntry`（2 处）、`Row`、`Item`、`Message`、`Options`、`Language`、`Scope`：属于局部结构，不与基准类型对齐；但**同名占用通用词**（`Entry` / `Item` / `Row` / `Message`）建议加所在模块前缀，避免与基准同名类型冲突。

## 六、实现逻辑偏离（不影响命名，但属机制不一致）

1. `registerAction2` 缺重名保护：基准 `if (CommandsRegistry.getCommand(command.id)) throw`，本仓只判 `desc.id.isEmpty()`。
2. 快捷键登记：基准走 `KeybindingsRegistry.registerKeybindingRule` 且 `when` 与 `precondition` 用 `ContextKeyExpr.and` 合并；本仓把 `shortcut` 塞进 `CommandMetadata`。
3. 菜单的 `f1` 分支：基准 `f1` 为真时额外登记 `MenuId.CommandPalette` 与 `MenuRegistry.addCommand`；本仓未见对应。

## 七、验收判据（做完怎么核）

```sh
# 1. 文件命名：应为 0（除已登记保留项）
find src/minimal -name '*.h' -o -name '*.cpp' | grep -c '/[A-Z]'

# 2. 存在性：应为 0（除 workbenchActions / SyntaxHighlighter / ps_native_abi 三项已登记）
git ls-files src/minimal | grep -E '\.(h|cpp)$' | while read -r f; do
  stem="${f#src/minimal/}"; stem="${stem%.*}"
  [ -f "refs/vscode/src/vs/$stem.ts" ] || echo "MISS $f"
done

# 3. 类型名：逐文件与基准同路径文件的类型集合比对
#    基准文件里有的类型名，本仓同名文件必须用同一个名字（可少不可多、不可改名）
```

映射表要求：本仓路径 → 基准路径 → 类型名对照，逐条列。贴不出映射表的项视同没做。
