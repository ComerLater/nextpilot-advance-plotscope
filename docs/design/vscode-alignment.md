# VSCode 命名对位表

用途：设计文档、提交说明、代码注释里出现的**每个新名字**，都要能在这张表里指到出处；表里没有的，先补表再用。

参考基线固定为 `microsoft/vscode` tag `1.148.0`（commit `661626d0e72f97806550790a98fb87116c9db825`，2026-11-25）。下文所有 VSCode 路径均以该 tag 为准，核对时用 `https://github.com/microsoft/vscode/blob/1.148.0/<path>`，不要拿 `main` 当参照。

口径：照 VSCode 原类名、原路径，不翻译、不加复数、不换同义词。ADS 与 SARibbon 是既有的 docking / ribbon 实现，保持现状；对位表只对齐工作台机制与命名，不要求替换这两个控件库。

对位基准：**VSCode `1.148.0`**（`microsoft/vscode` tag `1.148.0`）。表中「出处」的文件路径与行号以该 tag 为准；不以 `main` 分支为依据（main 会漂移，2026-12 复核时四个关键文件与 1.148.0 逐行一致，但基准仍取 tag）。

已删除的非 VSCode 概念：`ShellBinder`（“绑定器”这一层）。现状是 ADS 停靠体系生命周期归 `Layout`（对位 `WorkbenchLayout` + `Grid`），各区域装配归各自的 `Part`（`RibbonPart` / `ActivitybarPart` / `SidebarPart` / `PanelPart` / `EditorPart` / `StatusbarPart`），Workbench 组装入口在 `code/electron-browser/workbench/workbench.cpp`。表里 `⚠️` 的行表示路径/命名尚未核对，引用前必须用源码或官方文档核一次，核完改成 `✅` 或删掉。

## 1. 结构类（workbench 布局与控件）

| 本项目                    | VSCode 对位                                    | 出处（VSCode 仓 `src/` 下）                                                                        | 状态                                                             |
| ------------------------- | ---------------------------------------------- | -------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------- |
| `Part`                    | `Part`                                         | `vs/workbench/browser/part.ts`                                                                     | ✅                                                               |
| `WorkbenchLayout`         | `Layout`（类名无前缀；本项目加前缀属仓内习惯） | `vs/workbench/browser/layout.ts`                                                                   | ✅（前缀差异已知）                                               |
| `EditorPart`              | `EditorPart`                                   | `vs/workbench/browser/parts/editor/editorPart.ts`                                                  | ✅                                                               |
| `SidebarPart`             | `SidebarPart`                                  | `vs/workbench/browser/parts/sidebar/sidebarPart.ts`                                                | ✅                                                               |
| `ActivitybarPart`         | `ActivitybarPart`                              | `vs/workbench/browser/parts/activitybar/activitybarPart.ts`                                        | ✅                                                               |
| `StatusbarPart`           | `StatusbarPart`                                | `vs/workbench/browser/parts/statusbar/statusbarPart.ts`                                            | ✅                                                               |
| `RibbonPart`              | `TitlebarPart`                                 | `vs/workbench/browser/parts/titlebar/titlebarPart.ts`                                              | ⚠️（本仓顶部 chrome 由 SARibbon 承载，卡面沿用 `RibbonPart` 名） |
| `PanelPart`               | `PanelPart`                                    | `vs/workbench/browser/parts/panel/panelPart.ts`                                                    | ✅                                                               |
| `Grid`                    | ADS `CDockManager`（由 `Layout` 持有）         | 1.148.0 无独立 `grid.ts`，网格逻辑并入 `vs/workbench/browser/layout.ts`（`WorkbenchGridRenderer`） | ✅（借第三方网格实现，语义对位 `Grid`）                          |
| `CompositeBar`            | `CompositeBar`                                 | `vs/workbench/browser/parts/compositeBar.ts`                                                       | ✅                                                               |
| `ViewPane`                | `ViewPane`                                     | `vs/workbench/browser/parts/views/viewPane.ts`                                                     | ✅                                                               |
| `PaneView`                | `PaneView`                                     | `vs/base/browser/ui/splitview/paneview.ts`（新版可能移到 `paneview/paneview.ts`）                  | ⚠️                                                               |
| `ViewContainerModel`      | `ViewContainerModel`                           | `vs/workbench/services/views/common/viewContainerModel.ts`（1.148.0 实际路径）                     | ✅                                                               |
| `ActionBar`               | `ActionBar`                                    | `vs/base/browser/ui/actionbar/actionbar.ts`                                                        | ✅                                                               |
| `MenuId` / `MenuRegistry` | 同名                                           | `vs/platform/actions/common/actions.ts`                                                            | ✅                                                               |
| `IAction`                 | `IAction`                                      | `vs/base/common/actions.ts:31`                                                                     | ✅                                                               |
| `IMenuItem`               | `IMenuItem`                                    | `vs/platform/actions/common/actions.ts`（`appendMenuItem`/`getMenuItems` 的条目）                  | ✅                                                               |
| `LineNumbers`             | `LineNumbers`（view part）                     | `vs/editor/browser/viewParts/lineNumbers/lineNumbers.ts`                                           | ✅                                                               |
| `FindWidget`              | `FindWidget`                                   | `vs/editor/contrib/find/browser/findWidget.ts`                                                     | ✅                                                               |
| `FindController`          | `FindController`                               | `vs/editor/contrib/find/browser/findController.ts`                                                 | ✅                                                               |
| `TokenTheme`              | `TokenTheme`                                   | `vs/editor/common/languages/supports/tokenization.ts`                                              | ✅                                                               |
| `revealLineInCenter()`    | `ICodeEditor.revealLineInCenter`               | `vs/editor/common/editorCommon.ts`                                                                 | ✅                                                               |
| `AbstractTextEditor`      | `AbstractTextEditor`                           | `vs/workbench/browser/parts/editor/textEditor.ts`                                                  | ✅（Qt 侧合并 EditorPane 与 CodeEditorWidget 两层）              |
| `TextFileEditor`          | `TextFileEditor`                               | `vs/workbench/contrib/files/browser/editors/textFileEditor.ts`                                     | ✅（继承 `AbstractTextEditor`）                                  |

## 2. 服务与契约

| 本项目                                                                                                             | VSCode 对位                                                                                                              | 出处                                                                                                                                | 状态                                                                                                                                                                                                                                                                                                    |
| ------------------------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `IEditorService`                                                                                                   | `IEditorService`                                                                                                         | `vs/workbench/services/editor/common/editorService.ts`                                                                              | ✅                                                                                                                                                                                                                                                                                                      |
| `KeybindingsRegistry`                                                                                              | `KeybindingsRegistry`（VSCode 复数）                                                                                     | `vs/platform/keybinding/common/keybindingsRegistry.ts`                                                                              | ✅（已为复数）                                                                                                                                                                                                                                                                                          |
| `IEditorResolverService`                                                                                           | 同名                                                                                                                     | `vs/workbench/services/editor/common/editorResolverService.ts`                                                                      | ✅（实现类 `EditorResolverService`；`registerEditor(editor, provider): IDisposable` 对位基准 `registerEditor(globPattern, editorInfo, options, factory)`——声明+注册一次完成、句柄精确撤销；扩展点解析路径保留 `registerEditor(viewType, provider, owner)` 重载仅挂 provider。不做 default editor 关联） |
| `ViewsRegistry`                                                                                                    | 同名                                                                                                                     | `vs/workbench/common/views.ts`（`class ViewsRegistry`）                                                                             | ✅（只做容器/view 声明；无 `ViewContainerLocation` 索引、无 `registerViews2`）                                                                                                                                                                                                                          |
| `ViewProviderService`                                                                                              | 无同名类；对位 `IWebviewViewService.register(viewType, resolver): IDisposable`                                           | `vs/workbench/contrib/webviewView/browser/webviewViewService.ts`                                                                    | ⚠️ 本仓适配名（只有 QWidget factory，无 webview/tree 之分）；契约 `registerProvider(): IDisposable` 已按 E11 对齐基准。基准 1.148.0 无 `treeViewService.ts`/`ITreeViewService`（旧登记引用已纠正）                                                                                                      |
| `IStatusbarService`                                                                                                | 同名                                                                                                                     | `vs/workbench/services/statusbar/browser/statusbar.ts`                                                                              | ✅（工作台内实现面在 `StatusbarPart`；1.148.0 文件名为 `statusbar.ts`，旧登记 `statusbarService.ts` 已纠正）                                                                                                                                                                                            |
| `IViewDescriptorService`                                                                                           | 同名                                                                                                                     | `vs/workbench/services/views/browser/viewDescriptorService.ts`                                                                      | ⚠️（本仓未引入，见 §9；基准在 `browser/`，非 `common/`）                                                                                                                                                                                                                                                |
| `StatusBarItem` / `createStatusBarItem`                                                                            | `vscode.StatusBarItem` / `vscode.window.createStatusBarItem`                                                             | 《API 参考》StatusBarItem                                                                                                           | ✅                                                                                                                                                                                                                                                                                                      |
| `contributes.customEditors`                                                                                        | 同名                                                                                                                     | 《扩展清单》`contributes.customEditors`（`viewType`/`displayName`/`selector` 均必填）                                               | ✅                                                                                                                                                                                                                                                                                                      |
| `CustomEditorProvider` / `registerCustomEditorProvider`                                                            | 同名                                                                                                                     | 《API 参考》CustomEditorProvider                                                                                                    | ✅                                                                                                                                                                                                                                                                                                      |
| `contributes.configuration` / `IConfigurationNode` / `IConfigurationPropertySchema`                                | `contributes.configuration`（扁平 `properties` 点号键）                                                                  | 《扩展清单》`contributes.configuration`；`vs/platform/configuration/common/configurationRegistry.ts`                                | ✅                                                                                                                                                                                                                                                                                                      |
| `IConfigurationService`                                                                                            | `IConfigurationService`                                                                                                  | `vs/platform/configuration/common/configuration.ts`                                                                                 | ✅                                                                                                                                                                                                                                                                                                      |
| `SettingsEditorWidget`（viewType `workbench.editor.settings2`）                                                    | `SettingsEditor2`（editor pane ID = `'workbench.editor.settings2'`；input typeId 是 `'workbench.input.settings2'`）      | `vs/workbench/contrib/preferences/browser/settingsEditor2.ts`；`vs/workbench/services/preferences/common/preferencesEditorInput.ts` | ✅                                                                                                                                                                                                                                                                                                      |
| `workbench.action.openSettings`                                                                                    | 同名（内置命令）                                                                                                         | 《API 参考》commands / `vs/workbench/contrib/preferences/common/preferencesContribution.ts`                                         | ✅                                                                                                                                                                                                                                                                                                      |
| `IWorkspace`（服务 id `vscode.workspace`）                                                                         | `vscode.workspace`（`Workspace` 命名空间）                                                                               | `vs/workbench/api/common/extHostWorkspace.ts`                                                                                       | ✅                                                                                                                                                                                                                                                                                                      |
| `IDisposable` / `Disposable` / `toDisposable`                                                                      | 同名                                                                                                                     | `vs/base/common/lifecycle.ts`                                                                                                       | ✅                                                                                                                                                                                                                                                                                                      |
| `ContextKeyExpr`（`platform/contextkey/common/contextkey.h`）                                                      | `ContextKeyExpr`（`ContextKeyExpr.deserialize` / `and` / `or` / `not` / `equals` / `evaluate`）                          | `vs/platform/contextkey/common/contextkey.ts`                                                                                       | ✅                                                                                                                                                                                                                                                                                                      |
| `ContextKeyService`（`platform/contextkey/common/contextKeyService.h`；`ContextKeyScope` = Shell/Panel/View 三层） | `ContextKeyService`（对位 `IContextKeyService` 实现类；本仓无独立接口）/ `ContextKeyScope`（`createScoped`、`getValue`） | `vs/platform/contextkey/common/contextkey.ts`                                                                                       | ✅（固定三层 + overlay，无 createScoped 动态树）                                                                                                                                                                                                                                                        |
| `RawContextKey`（`platform/contextkey/common/contextkey.h`）                                                       | `RawContextKey<T>`（`key()` / `getValue()` / `setValue()` / `reset()`）                                                  | `vs/platform/contextkey/common/contextkey.ts`                                                                                       | ✅（服务以参数传入，仓内无全局单例）                                                                                                                                                                                                                                                                    |
| `EditorInputCapabilities` / `hasCapability`                                                                        | `EditorInputCapabilities`（位标志）/ `EditorInput.hasCapability`                                                         | `vs/workbench/common/editor.ts:822`（枚举）、`vs/workbench/common/editor/editorInput.ts:144`                                        | ✅（数值逐位一致，`Readonly=1<<1`；本仓只用到 `Readonly`/`Untitled`，其余位预留）                                                                                                                                                                                                                       |
| `EditorInput::saveAs(ref) → EditorInputPtr`                                                                        | `EditorInput.saveAs` 返回"结果 input"（新资源身份）或 `undefined`                                                        | `vs/workbench/common/editor/editorInput.ts:262`；`vs/workbench/services/editor/browser/editorService.ts:1077`（replaceEditors）     | ✅（C++ 以 `EditorInputPtr` 承载；失败返回 `nullptr`；工作台拿结果 input 重建视图替换旧页签）                                                                                                                                                                                                           |
| `ScintillaFindWidget` / `FindController`（Scintilla contrib）                                                      | `FindWidget` / `FindController`                                                                                          | `vs/editor/contrib/find/browser/findWidget.ts`、`vs/editor/contrib/find/browser/findModel.ts:61`                                    | ✅（Scintilla 版查找浮层；命令 id `actions.find` 与基准一致）                                                                                                                                                                                                                                           |
| `editor.action.toggleWordWrap`                                                                                     | 同名（`TOGGLE_WORD_WRAP_ID`）                                                                                            | `vs/workbench/contrib/codeEditor/browser/toggleWordWrap.ts:55`                                                                      | ✅（Scintilla `SCI_SETWRAPMODE` 实现；基准按 model 存 transient override，本仓切 widget wrap mode）                                                                                                                                                                                                     |
| `workbench.action.files.saveAs` / `workbench.action.files.saveAll`（Ctrl+Shift+S / Ctrl+K S）                      | `SAVE_FILE_AS_COMMAND_ID` / `workbench.action.files.saveAll`（Ctrl+K S 绑在 `SAVE_ALL_COMMAND_ID='saveAll'`）            | `vs/workbench/contrib/files/browser/fileConstants.ts`；`vs/workbench/contrib/files/browser/fileCommands.ts:533`                     | ✅（命令 id 均为基准真实 id；保存语义经 `IEditorService.save/saveAs` 下沉到 `EditorInput`）                                                                                                                                                                                                             |

## 2.1 base/common 形状

`src/minimal/base/common/` 与 `vs/base/common/` 同形：头文件平铺在 `base/common/` 下，不再分子目录。`IDisposable` / `DisposableStore` / `MutableDisposable` 定义在 `base/common/lifecycle.h`（对位 `vs/base/common/lifecycle.ts`）；`Result` 已按铁律迁出 minimal 到 `src/contrib/common/result.h`，base 层不存在。

include 只有一个根：`src/minimal`（由 `ps_foundation` 的 INTERFACE 传递，`src/minimal` ↔ `vs`）：

```cpp
#include "base/common/lifecycle.h"
```

不要再加 `base/common/include/` 容器目录，也不要给 `base/common` 第二套 `-I`：同一字符串在两个根下会解析到不同文件，编译期可能静默选错（A0-M7u 已踩过一次）。

## 3. 无 VSCode 对位（仓内类型，注释里必须标注“无 VSCode 对位”）

| 本项目                         | 说明                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                        |
| ------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `Subscription`                 | 事件退订的仓内映射（`= QMetaObject::Connection`）；VSCode 订阅返回 `Disposable`。落点 `src/minimal/base/common/event.h`（`foundation` 命名空间别名）                                                                                                                                                                                                                                                                                                                                                                                                                                        |
| `IConfigurationNode.id`        | 配置分组稳定 id，供 `openSettings(section)` 精确聚焦；VSCode 的 `contributes.configuration` 只有 `title`。                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  |
| `layout.dockVersion`           | 无 VSCode 对位：ADS 停靠快照的适配器版本号，由 `Layout`（对位 `layout.ts` 的 `Layout`）持有；ADS 是表头豁免控件，基准无对应键                                                                                                                                                                                                                                                                                                                                                                                                                                                               |
| `layout.adsLayout`             | 无 VSCode 对位：ADS 停靠布局快照文本，同上由 `Layout` 持有                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  |
| `titlebar.ribbonPage`          | 无 VSCode 对位：SARibbon 当前页签下标，由 `RibbonPart`（对位 `TitlebarPart`）持有                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           |
| `EditorInput::addSaveListener` | 1TO1-EXEMPT:addSaveListener。无 VSCode 对位：基准 `EditorInput`（`vs/workbench/common/editor/editorInput.ts:61`）只暴露 `onDidChangeDirty`/`onDidChangeLabel`/`onDidChangeCapabilities`/`onWillDispose` 四个事件，无 `onDidSave`、无 save-listener。此处为何必须有：本仓每视图持有独立 `QTextDocument`/Scintilla 保存点，输入 `save()` 落盘后须逐个通知视图清保存点；VSCode 的 text model 是共享单例，保存点随模型统一失效，天然不需要此通道。被否替代：复用 `onDidChangeDirty`/`setDirtyCallback` 会把 dirty 事件与 save 事件混为一谈（undo 回保存点也会触发），语义错位，故单列此通知口。 |

| `RegistryTree` / `registryTree()` | 1TO1-EXEMPT:registryTree。无 VSCode 对位：基准 1.148.0 的 `vs/workbench/common/views.ts:588`、`contributions.ts:143,434` 用 `Registry.add(...)` + `static INSTANCE`（`platform/registry/common/platform.ts`）做**字符串键服务定位**，不是"活对象构造即上树、(id,area) 列目录"；本仓 minimal 未移植该泛型 Registry，Qt 亦无对应设施。此处为何必须有：dataset/interaction 等 contrib 的可观测注册表需要在不传树的前提下自注册，供诊断视图按 id 枚举（`diag.registries`）。被否替代：① 硬套 `Registry.add` 会把活对象当服务，丢掉 attach/detach 生命周期与 (id,area) 唯一性；② 每节点构造函数注入树要改数十个构造器并让 headless/自注册通道失效；③ 多个全局树会让 id 冲突无法判重。约束：进程一份、函数局部 static + 返回引用、无 setter、仅持节点弱引用、attach/detach 私有，对外只读；已标 `[静态纪律·合法]`。 |

> 说明：`ResourceRef`、`ContributionParser` 已按铁律删除（前者并入 `EditorInput` 对位形态，后者并入 `contributions.ts` 的 `contributes` 纯数据，仅在注释中留“并入自”字样）；`IconRegistry` 不是自造——基准 `platform/theme/common/iconRegistry.ts` 有同名对位物，已从本表移除。

### 3.1 C++ 承载形式差异（有基准对位物，仅形态不同；铁律允许的语言差异例外）

以下两项基准有对位机制，但 C++/Qt 无对应能力，用承载形式实现，功能结果一致。登记在此避免后续审计按“基准无此名”重复误报：

| 本项目                                                                                | 基准对位                                                                                                                                                                                                                                                | 为何不删/不拆                                                                                                                                                                                                                                                                                                                                                                                                                       |
| ------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `ViewFactory`                                                                         | 基准视图用 `SyncDescriptor<View>` + `IViewDescriptorService.registerViews`（`common/views.ts:612`）声明式实例化                                                                                                                                         | 基准 `SyncDescriptor` 只承载无参 ctor，无法注入本仓创建 QWidget 所需的 `Workbench&`/`ICommandService&`/父控件三上下文；C++ 用 `std::function` 工厂承载                                                                                                                                                                                                                                                                              |
| `ViewProviderService`（契约已按 E11 整改）                                            | 基准 `IWebviewViewService.register(viewType, resolver): IDisposable`（`webviewViewService.ts:72-95`）；**基准 1.148.0 无 `ITreeViewService`/`treeViewService.ts`**（原登记引用有误，已纠正）                                                            | 本仓无 webview/tree 之分，视图统一是 QWidget，故以单一 service 承载（语言差异 + 破坏 headless）。**契约已对齐基准**：`registerProvider(...): unique_ptr<IDisposable>` 按 token 精确撤销、幂等重复返回空操作句柄、非法参数返回 nullptr（承载基准 throw）；`unregisterOwner` 为同进程卸载扩展。E11 已否决豁免、完成整改                                                                                                               |
| `EnvironmentService::Options`                                                         | 基准 `NativeEnvironmentService` 构造函数接收 `(NativeParsedArgs, INativeEnvironmentPaths, IProductService)` 三个 DI 依赖（`platform/environment/common/environmentService.ts:310`）                                                                     | TS 以对象字面量/注入传参，C++ 需具名聚合类型承载同样的启动路径与开关字段；类型为类内嵌套，作用域限定 `EnvironmentService::Options`，不与基准任何文件级类型重名，不构成新抽象                                                                                                                                                                                                                                                        |
| `CommandPresentation`（`platform/commands/common/commands.h`）                        | 基准命令展示信息分散三处：`contributes.commands`（title/category/icon）、`contributes.menus`（when/group）、`contributes.keybindings`（shortcut），由 `MenuRegistry`/`KeybindingsRegistry` 分别承载（`commands.ts` 的 `ICommandMetadata` 只做参数校验） | C++ 无 package.json，命令由代码注册；Ribbon + 命令面板呈现需要把命令的 title/icon/when/shortcut/checkable/large/galleryGroup 聚合为一条记录。该类型与四个 API（`addCommandPresentation` 等）是 SARibbon 合法豁免，与基准 `ICommandMetadata`（参数校验）已彻底分离，不再同名异义                                                                                                                                                     |
| `ICommandArgument.constraint`（QString）                                              | 基准 `ICommandMetadata.args[].constraint: TypeConstraint = string \| Function`（`base/common/types.ts:252`）                                                                                                                                            | TS 约束可为运行时函数；C++ 不宜在执行期传 std::function 做类型判定，收敛为类型名字符串（"string"/"number"/"boolean"/"array"/"object"），注册期按 QVariant 实际类型做严格校验，功能结果一致。属语言差异，`schema` 以 QJsonObject 对位 IJSONSchema                                                                                                                                                                                    |
| `LocalExtensionManagementService` + 本地 VSIX 安装（`extensionManagementCLI.h/.cpp`） | 基准 `IExtensionManagementService`（`extensionManagement.ts:632`）的 getInstalled/install/uninstall/getManifest/locate + `ExtensionManagementCLI` 的 `installVSIX`（`extensionManagementCLI.ts:263`）                                                   | 本仓扩展是 native/declarative（package.json + C++ 动态库），无 JS 扩展宿主；基准 install 两条路径中「远程 gallery 下载 JS 扩展」对位物不存在且下载后用不了，故只落「本地 VSIX 安装」这条（本仓 VSIX = 含 package.json 的扩展目录）。5 个 CLI 公开方法名 1:1，install 走 staging 原子替换、update 按 semver.gt、uninstall 递归删目录，复用 `scanNativeExtensions` fail-closed 校验——非空壳，功能真实可用。属语言差异 + 破坏 headless |
| `MigratingStorage::m_writeView`                                                       | 基准 `MigratingStorage.get`（`base/parts/storage/common/storage.ts:463-481`）在读路径直接 `this.migratedKeys.add(key)` / `this.set(...)` / `this.persistMigratedKeys()`                                                                                 | TS 无 const 成员概念；C++ `get` 是 `IStorage::get() const override`，用构造期缓存的非 const 写视图消除 `const_cast`（clang-tidy `cppcoreguidelines-pro-type-const-cast`），不改接口、不给 signal 加 const，迁移行为逐句对位。属语言差异                                                                                                                                                                                             |

| find action 的 mac 键位（`workbench.cpp` kDefaults + `registerSecondary`） | 基准 `StartFindReplaceAction` 的 `kbOpts.mac.primary = Cmd+Alt+F`（`vs/editor/contrib/find/browser/findController.ts:1011`） | 本仓 `IKeybindingRule` 无平台条件字段（Qt `QKeySequence` 跨平台统一），以同命令的 `secondary`（对位基准 `IKeybindingRule.secondary`）承载 mac 变体 `Ctrl+Alt+F`；primary 的 Ctrl+H 在 mac 上由 Qt 自动映射为 Cmd+H，功能结果一致。属 C++/Qt 语言差异 |
| `WorkbenchContributionCtor` | 基准 `registerWorkbenchContribution2(id, ctor, instantiation)`（`common/contributions.ts:420-422`）第二参 `IWorkbenchContributionSignature<Services>` = `new (...services) => IWorkbenchContribution`，第三参 `WorkbenchPhase`（`:31-62`） | TS 以装饰器注入服务、可直接传类；C++ 无反射/装饰器，以工厂 callable 承载构造签名（入参 `ServicesAccessor` 即注入点，返回贡献实例），`WorkbenchPhase` 枚举表达实例化时机。签名形状 `(id, ctor, instantiation)` 与基准一致，不再用 `SyncDescriptor` 包装；四值与 `LifecyclePhase` 一一对应。属语言差异 |

## 4. 值域字符串

- 菜单 place：`menubar/<pageId>`（VSCode `MenuId.MenubarFile = 'menubar/File'` 同形），**不许写成点号**。
- 其余 place 走 VSCode 原值：`view/title`、`view/item/context`、`viewContainer/title`。
- `customEditors[].viewType` 全局唯一；重复 → 后到者拒载 + 诊断，且**非法条目不得占 id**（校验通过再 `claimId`）。
- `contributes.configuration[].properties` 的键是**相对键**：不带 scope 前缀（`theme`、`startup.recovery`、`plot.time.format`）。落盘位置由声明的 `scope` 决定（App → `app/<key>`，Workspace → `ws/<key>`），消费方按同一相对键以 `scopedValue(App, key)` 读取；键里出现 `app/` 前缀会落成 `app/app/<key>`，视为 bug。
- 状态栏条目 id `editor.scintilla.cursor`（Scintilla 编辑器的 Ln/Col 项）：本仓自定义 id；VSCode 基准把光标位置并入 `status.editor.info`（"File Information"，含选中计数，见 `vs/workbench/browser/parts/editor/editorStatus.ts:601`），无独立 cursor id。采本仓 id 是因项内容与基准合并项不同（只显示 Ln/Col），属实现命名差异，非自造新概念。

## 5. 撤销三件套（边界写死，不许互相替代）

| 场景                               | 类型                                                   | 谁负责                               |
| ---------------------------------- | ------------------------------------------------------ | ------------------------------------ |
| 运行层注册（provider、状态栏条目） | `IDisposable`（`std::unique_ptr`，`dispose()` 幂等）   | 注册者持有；owner 卸载时宿主代撤     |
| 事件退订                           | `workbench::Subscription`（`QMetaObject::Connection`） | `ISubscriptions::add` / `disposeAll` |
| owner 整批撤                       | `unregisterOwner(owner)`                               | registry 表自身                      |

禁止：三者互相替代；`IDisposable` 自带 owner 撤销（第二套聚合）；拿 `Subscription` 当注册句柄。

## 6. 参考项目与边界

原则：**借结构，不借代码，不借依赖。** 看别人的项目是为了确认某个部件的形状，不是把它的技术栈搬进来。

### 可借鉴（只取结构，采用前先核源码）

| 来源                          | 借什么                                                                                                 | 对应本仓                                                                                                                     |
| ----------------------------- | ------------------------------------------------------------------------------------------------------ | ---------------------------------------------------------------------------------------------------------------------------- |
| ADS `examples/centralwidget`  | 编辑区作为**永久中央区**，不走普通 dock 的关/浮逻辑                                                    | 中央区 `EditorPart`                                                                                                          |
| ADS Perspective 保存/恢复     | 布局二进制流 + 恢复顺序                                                                                | `Layout::saveState/restoreState` + `MainWindow::captureState/applyState`（已收进 Workbench 层）                              |
| ADS `examples/dockindock`     | **只看不取**：嵌套分组属于“面板再嵌面板”，本仓视图层级只到 `sidebar / panel / auxiliary`，不引入第四层 | —                                                                                                                            |
| 通用命令面板实现（QuickOpen） | 搜索框 + 模糊匹配 + 最近项                                                                             | `workbench.action.showCommands`（内建命令最小集）；**候选来源必须是 `commands` / `MenuRegistry` 贡献，工作台不许自带命令表** |

### 命令面板的两段结构（A0-M7j / IKZGRK）

快速访问面板 `CommandPalette` 拆成两段，对位 VSCode Quick Access 的 provider + 打分模型：

1. **前缀 provider 分派**（`platform/quickinput/common/quickAccess.h` 的 `IQuickAccessProvider`）：同一面板按输入首字符分派数据源——`""` 默认（`buildQuickItems`，编辑器/面板/Activity）、`">"` 命令（`buildCommandItems`）、`":"` 行号（`buildLineItems`）、`"@"` 符号（`buildSymbolItems`）、`"%"` 文件搜索（`buildFileItems`）。后三者里的跳转类动作调 `AbstractTextEditor::revealLineInCenter`，文件项复用 file-explorer 的 `editorService` 打开链。对位 VSCode `IQuickAccessProvider` 的 prefix / placeholder / provide。Ctrl+Shift+P 预填 `>`、Ctrl+P 走默认；删掉前缀回退默认，Esc 关闭并归还焦点。
2. **模糊打分 + 排序**（`base/common/fuzzyScorer.h/.cpp`）：`scoreFuzzy(target, query, queryLower, allowNonContiguousMatches)` 一维扫描，连续命中/词边界/camelCase/首字符命中加分、gap 惩罚，不匹配返回 -1（签名与参数顺序对位基准 `fuzzyScorer.ts:25`）。**E12 已否决豁免并整改**：补输出参数 `QList<int> *outPositions`，命中时填升序匹配位置，对位基准 `FuzzyScore=[score, positions]`（`fuzzyScorer.ts:16,155`），默认 nullptr 兼容只消费分数的调用。标题拼接串与命令 id 各打一次取高值。排序为「分数降序 → 同分看 MRU → 保持原序」，灰显项（`reason` 非空，含 `when` 不满足/`disabledReason`）仍展示但统一置后、回车不执行。

**`@` / `%` 的数据源边界**：两者走最小可用数据源，不依赖重量级服务——`@` 纯文本正则扫活动编辑器文档的声明行（非 LSP 符号表）；`%` 遍历 `workspaceFolder`（上限 500 项）。升级为语义级符号跳转 / ripgrep 文件索引需各自先有 `DocumentSymbolProvider` / search service 数据源，单独开卡。

### 中央区多组（EditorGroup）

中央区由若干 `EditorGroup` 组成，每组一条页签栏、一个当前页；打开内容默认落激活组。

- 分裂：以激活组 area 为参照 `CDockManager::addDockWidget(RightDockWidgetArea, placeholderDock, area)`，新组先用占位 dock 占住 area，首个内容到达时替换。
- 空组回收：中央页签显式开 `DockWidgetDeleteOnClose`——ADS 默认的“关闭”只把页签隐藏、仍留在 area 里，空组会永远判不空；组内最后一个页签销毁后 area 一并消失，组从列表移除。首组常驻，不回收。
- 跨组拖拽：中央 area 的 `allowedAreas` 只放 `CenterDockWidgetArea`，页签可在组间拖，拖向侧边栏或浮窗被拦回。
- 激活组：`CDockManager::focusedDockWidgetChanged` 与各组 `CDockAreaWidget::currentChanged` 双路同步；命中已有页签时先激活它所在的组再置前。
- 范围外：组布局的持久化恢复。

### 同文档多视图（EditorInput）

同一资源（如一个脚本文件）可以在两个组各开一份视图，两视图共享同一份模型。

- 身份与模型：`EditorInput`（`workbench/common/editor/editorInput.h`）持有共享模型与脏态，同一性只认 `uri + mime`（`title` 只作页签显示名）；一个资源一个输入，多视图共用。
- 契约：`CustomTextEditorProvider::createInput()` 默认返回 `nullptr`（不支持共享，退化为「一资源一视图」）；`createView()` 默认委托 `createEditor`，既有 provider 不改也能编译。
- 归属：输入类型由 provider 自持（`createView` 用 `dynamic_cast` 校验，类型不符返回空），服务层缓存键带 `viewType`，同一资源换 provider 不复用上一家的模型。
- 服务层：`EditorService` 按「资源键 → 共享输入」「资源键 → 视图列表」两级索引；落点组已有该资源视图则置前，已在别的组且支持共享则用同一个输入再建一份视图，不支持共享维持旧行为；所有视图关闭后丢弃输入，下次打开重新读盘。
- 内置文本编辑器：`TextFileInput` 持文本与脏态，`TextFileEditor` 只作视图；视图编辑后 provider 把内容对齐到其余视图（各视图仍持有自己的页面文档），保存走文件、保存后同资源所有视图一起清脏。
- 壳侧行为：工作台只认 `CustomTextEditorProvider::createInput` / `createView` 这两个口——同一 ref 输入建一次、每多一组建一份视图；同一组重复打开聚焦已有页签；不实现 `createInput` 的 provider 退化为「一资源一视图」。视图是否还开着按「在不在某个组里」判定（页签关掉后控件可能只是隐藏），全部关掉即丢弃输入，再打开重新建模型。壳不认识仪表、画布、曲线这些业务概念。
- 保存契约（对位 VSCode `EditorInput.save` / `IEditorService.save`）：保存语义归 `EditorInput`（`save()` / `saveAs(ref)` / `isDirty()` / `setDirtyCallback` 对位 `onDidChangeDirty`），provider 只负责创建，不再承担保存。Ctrl+S 由 `workbench.action.files.save` 命令层取 `activeGroup.activeEditor`，经 `IEditorService.save(input)` 转发到 `input.save()`（对位 `fileCommands.ts::saveSelectedEditors`），换任何编辑器后端都不丢保存。
- 保存通知：输入 `save()` 成功后经 `addSaveListener`（仓内通知口，已登记为无 VSCode 对位例外，见 §3）通知同资源所有视图清保存点；视图自保存时经 `savedCallback` 把内容对齐回共享模型并清脏；`dirtyCallback` 只负责报脏。
- 同步细节：模型随每次内容变化即时更新，视图间对齐按 150ms 防抖；对齐只替换不同的中段，保留其余视图的选区（anchor/position）与撤销栈（对位 VSCode「多视图共享模型、各自视图态独立」）。
- 范围外：画布（`plot.workspace` / `plot.instrument`）的多实例**接入**另立卡——壳侧口子已就绪，缺的是业务 provider 实现 `createInput`/`createView`（画布文档状态要先从面板组件抽成模型）。

### 明确否决

| 项目/方案                                            | 否决理由                                                                                                                 |
| ---------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------ |
| Perseus IDE（C++23 + Qt6 + Qt WebEngine + xterm.js） | 技术栈方向不同：我们要绘图分析工作台，不是 IDE；WebEngine 与终端会显著抬高构建/打包成本（CI 三平台），且本项目无终端需求 |
| CodeAstra / CodeWizard（tree-sitter、LSP）           | 成熟度与规范不足；LSP/tree-sitter 不属于编辑器契约层，也不属于布局层                                                     |
| QCodeEditor                                          | Qt5 时代产物，Qt6 适配与维护成本高；高亮需求用 `QSyntaxHighlighter` 自写规则即可                                         |
| CodeMirror / Monaco（浏览器栈编辑器内核）            | 浏览器栈与本项目 Qt Widgets + SARibbon + ADS 的 UI 栈冲突，体积与 IPC 成本不可接受；原生 Qt 编辑器控件不在此列           |

### 第三方依赖白名单

`src/3rdparty/` 现只有：`ads`（Qt Advanced Docking System，vendored，基线提交见 `src/3rdparty/ads/VENDOR.md`）、`saribbon`、`lua`、`mavlink`、`scintilla`（Scintilla 5.6.9 + Qt 端口，HPND 许可，vendored）、`lexilla`（Lexilla 5.6.0，Lua/Python lexer，HPND，vendored）。

- 新增任何 **UI 类**第三方库 = 先改本节白名单并取得评审同意，**不许在改动里顺手引入**；
- 数据/协议类库（如新的日志格式解析器）按模块边界单独评审，不进工作台。

### 编辑器能力边界（写死）

- 内置文本编辑器：`workbench.editor.text` 仍是 minimal 的 `QPlainTextEdit` + `QFile`，只保证打开/编辑/保存；产品可用 contrib 声明高 priority 的文本 `customEditors` provider 覆盖它为默认，壳源码不改。`canvas` 走 `customEditors` 的自定义编辑器类型。
- 语法高亮、折叠、补全、跳转由具体编辑器 provider 自行提供，不进编辑器契约层——契约层一旦长进编辑器功能，工作台就会重新开始“懂业务”。高 priority 文本 provider 由 contrib 声明，其第三方内核（当前为 vendored `scintilla`）只在 `src/3rdparty/` 与 `src/contrib/` 落位，不进 `src/minimal`。

## 7. 维护规则

1. 新名字 = 表里加一行；加不出来就说明它不该被造。
2. `⚠️` 行使用前必须核一次，核完改 `✅` 或删掉——不许“大概是这个路径”就写进文档或代码。
3. 本表只覆盖本项目实际用到、需要写进设计与代码的名字，不追求覆盖全 VSCode。
4. **豁免登记单一事实源**：本表（§3 / §3.1）是所有 1:1 例外的唯一登记处。代码里确需就地标注豁免时，写注释 `// 1TO1-EXEMPT:<标记>`，且 `<标记>` 必须在本表出现（如 §3.1 的 `ViewFactory`、`ViewProviderService`）。`tools/ci/check-doc-drift.py` 会校验代码标记与表登记一致——代码私自开豁免而表里没有 → CI 失败。合法例外仅 ads / saribbon / 语言差异 / 代码风格 / 破坏 headless 五类，其余一律整改。

## 8. platform include 形状续作清单（IKZV6L 2/4）

对位 VSCode `vs/platform/<area>/common/<file>`：`platform/<area>/common/<ClassName>.h` 与
`<ClassName>.cpp` 同目录，删掉该库 `include/` 与 `src/` 容器；该库 include 根统一
`${CMAKE_SOURCE_DIR}/src/minimal`，consumer 写 `#include "platform/<area>/common/<ClassName>.h"`。
`vs` 前缀由 include 根承担，路径不重复写 `vs`。

**本步已归位（3 库）**：`commands`、`configuration`、`theme`（`theme` 为平铺头，按 `common/`
落位；`IThemeService`/`ThemeService` 的跨层归位留待 3/4，本步只搬 token 头位置）。

**剩余 9 库已在 IKZX9P 全部归位（2026-12）**：`contextkey`、`dialogs`、`environment`、
`instantiation`、`keybinding`、`notification`、`storage`、`telemetry`、`workspace` 均从
`include/<area>/` 移到 `common/`，头源同目录、include 根统一 `src/minimal`、全仓 consumer
改全路径。连同 2/4 已归位的 3 库，`platform` 侧 `include/` 容器已清零。

## 9. 1:1 落位例外与续作（IKZX9P，2026-12）

IKZX9P 按基准 `1.148.0` 完成 `src/minimal` 的 1:1 落位后，`workbench/common/include/`
容器已清零，不再有保留的 `include/` 容器。

> 原例外 `IThemeTokensService.h`（Gitee 评论 52584268 登记保留）已在轮15按铁律删除：
> `platform/theme/common/themeService.ts` 只有 `IThemeService`，无 `ThemeTokens` 服务类型；
> 本仓已改为照抄基准 `ColorRegistry` / `IColorTheme.getColor` 的色表机制，扩展主题 token
> 读回面随之移除。`themeService.h` 仅留一行删除说明注释，无 active 实现/注册。

其余自创契约在 9P 已按基准锚点归并或删除：

- `ICommands.h` → `platform/commands/common/commands.h`（基准 `commands.ts` 的 `ICommandService`，别名随接口同文件）
- `IConfigurationService.h` → `platform/configuration/common/configuration.h`（基准 `configuration.ts`）
- `IEditorService.h` / `IExtensionService.h` / `IStatusbarService.h` / `IViewsService.h` → 各自 `services/<area>/common/<service>.h`（基准同名 ts）
- `WorkbenchServiceIds.h` → 删除；19 个 id 去 `k` 前缀、对齐基准各服务文件内 `Extensions::XxxService` 常量，分散回各服务头
- `BuiltinExtensions.h/.cpp` → 删除，内置装配并入 `workbench.common.main.cpp`（基准无此类，内置扩展是 `workbench.common.main.ts` 的 import 清单）
- `WorkbenchContributionsRegistry.*` / `IWorkbenchContributionsRegistry.h` / `IWorkbenchContribution.h` → 并回 `workbench/common/contributions.h`（基准 `common/contributions.ts` 单文件）
- `LifecyclePhase.h` → `workbench/services/lifecycle/common/lifecycle.h`（基准 `lifecycle.ts`）
- `ViewsRegistry.*` / `ViewContainerLocation.*` → 并回 `workbench/common/views.h`（基准 `common/views.ts`）
- `ViewRegistry.h/.cpp` → 本次不动，留 `IKZVUT` 删除（避免与 `IKZX98` 抢同一文件）

## 10. storage 后端落位（1TO1-a，2026-12）

### 10.1 类名对位（三层，逐字照基准，不合并、不改名）

| 本项目                                               | VSCode 对位             | 出处                                            | 状态 |
| ---------------------------------------------------- | ----------------------- | ----------------------------------------------- | ---- |
| `IStorage`（`storageBackend.h`）                     | `IStorage`              | `base/parts/storage/common/storage.ts:77`       | ✅   |
| `IStorageDatabase`（`storageBackend.h`）             | `IStorageDatabase`      | `base/parts/storage/common/storage.ts:45`       | ✅   |
| `Storage`（`storageBackend.cpp`）                    | `Storage`               | `base/parts/storage/common/storage.ts:115`      | ✅   |
| `MigratingStorage`（`storageBackend.h`）             | `MigratingStorage`      | `base/parts/storage/common/storage.ts:441`      | ✅   |
| `SQLiteStorageDatabase`（`sqliteStorageDatabase.h`） | `SQLiteStorageDatabase` | `base/parts/storage/node/storage.ts`            | ✅   |
| `AbstractStorageService` / `StorageService`          | 同名                    | `platform/storage/common/storage.ts:330` / 子类 | ✅   |

`IStorageDatabase` 只保留基准的四个方法（`getItems` / `updateItems(IUpdateRequest)` / `optimize` / `close`）与
`onDidChangeItemsExternal` 事件；基准的 `IUpdateRequest`（`insert` / `delete` 两张表）同形承载。

`platform/storage` 的落盘介质已对齐基准 `platform/storage/electron-main/storageMain.ts`：

| 维度     | 基准（1.148.0）                                                                                                                | 本仓现状                                                                                                                                                                                                |
| -------- | ------------------------------------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 后端     | SQLite `state.vscdb`（`base/parts/storage/node/storage.ts`、`storageMain.ts`）                                                 | `SQLiteStorageDatabase` + `Storage`（Qt6::Sql），同介质                                                                                                                                                 |
| 表结构   | `CREATE TABLE IF NOT EXISTS ItemTable (key TEXT UNIQUE ON CONFLICT REPLACE, value BLOB)`                                       | 逐字一致（单测校验 `sqlite_master` 与 `PRAGMA table_info`）                                                                                                                                             |
| 库落点   | `<userDataDir>/User/globalStorage/state.vscdb`、`User/workspaceStorage/<workspace.id>/state.vscdb`（`storageMain.ts:294/429`） | 同路径；本仓裸壳是**空窗口**，`workspace.id` 取基准 `workspace.ts:156` 的 `empty-window`，故目录为 `User/workspaceStorage/empty-window/`                                                                |
| key 命名 | `workbench.` 前缀（`LayoutStateModel.STORAGE_PREFIX`）+ 离散键                                                                 | `windowsState`（基准 `windowsStateHandler.ts:72`，APPLICATION scope）；`layout.dockVersion` / `layout.adsLayout` / `titlebar.ribbonPage` 见 §3「无 VSCode 对位」；`workbench.` 前缀下**不放**本仓豁免键 |
| scope    | APPLICATION / PROFILE / WORKSPACE / APPLICATION_SHARED                                                                         | 四个枚举值各回各后端：`APPLICATION_SHARED` 独立 `sharedStorage/state.vscdb`，默认 profile 下 `PROFILE` 复用 `APPLICATION`                                                                               |

保留差异（非语言差异，已由用户裁定）：

- 布局不对位 `LayoutStateKeys`（`activityBar.hidden` / `panel.hidden` / 尺寸键等）：本仓暂无对应部件，
  只落 ADS 快照与其版本；ADS 本身是基准没有的豁免项。
- `titlebar.ribbonPage` 是 SARibbon 页签下标，基准无对应键；与 `layout.*` 一并登记在 §3「无 VSCode 对位」，不占 `workbench.` 前缀。
- 不迁移上一版 `state/application.json` / `state/workspace.json`：仓库自建自用，无外部存量。
- `APPLICATION_SHARED` 已按基准拆库：`<userDataDir>/sharedStorage/state.vscdb`（`storageMainService.ts:203`）+ `MigratingStorage`（`base/parts/storage/common/storage.ts:441`）以 application 库做可写回退，迁移过的键记在 `MIGRATED_KEY`。
- `withPausedEmitters` 已按 `PauseableEmitter`（`base/common/event.ts:1544-1593`）实现：暂停计数 + 事件队列，恢复到 0 后按入队顺序逐个发（基准默认不带 merge，故是延迟而非合并）。
- key-target 映射已实做：`TARGET_KEY` 写入 `key→target` JSON、四个 scope 各自缓存并在 `TARGET_KEY` 变更时失效、`keys(scope, target)` 按映射过滤。
- 工作区目录的 `workspace.json` 元数据未写：空窗口下基准 `ensureWorkspaceStorageFolderMeta` 同样无 `folder` / `workspace` 字段可写。

## 11. 审计补齐（1:1 缺口回收，2026-12）

严格 1:1 审计发现三处「枚举/注释声称对位、实现却缩减」的缺口，已全部正面补齐，不新增豁免项：

| 缺口                        | 基准出处                                                                                                                      | 补齐内容                                                                                                                                                                                                                                                                                                 | 状态 |
| --------------------------- | ----------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ---- |
| `neverShowAgain` 整族缺失   | `platform/notification/common/notification.ts:76/96`、`workbench/services/notification/common/notificationService.ts:196-284` | 新增 `NeverShowAgainScope` / `INeverShowAgainOptions`，`INotification` 与 `IPromptOptions` 补 `neverShowAgain` 字段；`NotificationService.notify/prompt` 实现"已选过则 NoOp"判定 + "Don't Show Again" 动作注入（primary 前置/secondary 后置），选择经 `toStorageScope` 持久化到 SQLite `IStorageService` | ✅   |
| `IStatusHandle` 无名无实    | `platform/notification/common/notification.ts:290`                                                                            | 定义真实 `IStatusHandle`（`close()`），`status()`/`showStatusMessage()` 返回它（不再降级 `IDisposable`），新增 `StatusMessageHandle` / `NoOpStatusHandle`                                                                                                                                                | ✅   |
| EditorGroupModel 三个死事件 | `workbench/common/editor/editorGroupModel.ts:438-489`（`registerEditorListeners`）                                            | 新增 `notifyEditorLabel` / `notifyEditorCapabilities` / `notifyEditorWillDispose` 转发入口，让 `EditorLabel` / `EditorCapabilities` / `EditorWillDispose` 三个 `GroupModelChangeKind` 真正可 fire（对位基准重发 EditorInput 事件）                                                                       | ✅   |

补齐后全仓不再有"声明对位但从不 fire"的枚举值；`neverShowAgain` 的持久化走真实 storage（单测用 `QTemporaryDir` + `StorageService` 校验整条去重链路）。

## 12. 脚本调试贡献（IL0JGB，2026-12）

Lua 脚本运行/调试 1:1 接入 VSCode debug 贡献点；旧 `LuaEditorWidget`/`LuaEditorProvider`/
`ScriptingContribution`（QPlainTextEdit + 自带按钮调试、重复 `*.lua` 注册）已删除，
`.lua` 编辑器由 Scintilla contribution 独占（priority 20），脚本自动化能力
（`LuaEngine`/`LuaScriptLibrary`/`FilterEngine`/`BatchRunner` 等）保留。

**架构对位（修订：消除自创接缝）**：断点状态不在编辑器，归 `DebugService.getModel(): IDebugModel`
（VSCode `IDebugService.addBreakpoints/removeBreakpoints/getModel`、`IDebugModel.getBreakpoints/onDidChangeBreakpoints`，
见 `debug.ts:1207-1235/1357,762-785`）；编辑器只提供 `ICodeEditor.getModel()/getPosition()/getSelections()`
（`editorBrowser.ts:890/1290/1300`），经 `ICodeEditorService.getFocusedCodeEditor()/getActiveCodeEditor()`
（`codeEditorService.ts:44/59`）取当前编辑器；断点红点是 `BreakpointEditorContribution` 监听
`onDidChangeBreakpoints` 画的 decoration（`breakpointEditorContribution.ts:394`）。命令 handler
`ToggleBreakpointAction.run()`（`debugEditorActions.ts:37-98`）从编辑器取行号、调 debugService 增删断点。
初版自创的 `IDebugEditor`（把断点塞进编辑器、`getModel()/getPosition()` 编造出处）已废弃。

> 实现范围声明（同 debugService.h 骨架范式）：契约名/方法名逐字对齐基准；本仓无 URI/DAP/ITextModel
> 全套，以字符串 uri + 纯 C++ 接口承载；只实现 IL0JGB 需要的方法子集，其余基准方法不注册空实现。

| 本仓名字（新增/改）                                                                   | VSCode 基准出处                                                                                                                    | 形态说明                                                                                                                                                                                                                                                   |
| ------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `workbench::ICodeEditor`                                                              | `editor/browser/editorBrowser.ts:890/1272/1290/1300` `ICodeEditor.getModel()/hasModel()/getPosition()/getSelections()`             | 编辑器视图契约：`modelUri()`（对位 `getModel().uri`）、`modelValue()`（对位 `getModel().getValue()`）、`currentLine()`（对位 `getPosition().lineNumber`）、`selectedLines()`（对位 `getSelections()[].position.lineNumber`）。`ScintillaEditorWidget` 实现 |
| `workbench::ICodeEditorService`                                                       | `editor/browser/services/codeEditorService.ts:44/59` `ICodeEditorService.getFocusedCodeEditor()/getActiveCodeEditor()`             | 编辑器视图服务：取聚焦/激活 `ICodeEditor`。实现由 `EditorPart` 承载（`parts/editor/editorPart.ts` 的中央区页签），ServiceIdentifier `Extensions::CodeEditorService`                                                                                        |
| `workbench::Breakpoint` / `DebugModel`                                                | `debug/common/debugModel.ts` `Breakpoint` + `DebugModel`；`debug.ts:762-785` `IDebugModel.getBreakpoints()/onDidChangeBreakpoints` | 断点实体（`id`/`uri`/`lineNumber`）+ 集合（`getBreakpoints(filter)` / `addBreakpoints(uri, raw)` / `removeBreakpoints(id)` / `onDidChangeBreakpoints` 信号）。断点状态的唯一源，编辑器不持有断点集合                                                       |
| `DebugService::getModel()/addBreakpoints()/removeBreakpoints()/canSetBreakpointsIn()` | `debug.ts:1207-1235/1357` `IDebugService` 同名方法                                                                                 | 扩展既有 `DebugService` 空壳（注释本就写明待 lua 调试器接入后补）；命令层经 `accessor.get(Extensions::DebugService)` 取，不直接摸 `DebugModel`                                                                                                             |
| `contrib::scripting::ScriptDebugContribution`                                         | `debug/browser/debug.contribution.ts`（`registerWorkbenchContribution2` + `WorkbenchPhase.AfterRestored`）                         | 注册 VSCode debug 命令 + Ribbon，管理每页签一个 `LuaEngine` VM；`unregister()` 按 IDisposable 语义撤销。命令 handler 经 `ICodeEditorService` 取编辑器、经 `DebugService` 增删断点/读源码。静态自注册 TU 对位 VSCode 模块副作用导入                         |
| `workbench.action.debug.start`                                                        | `debugCommands.ts:72` `DEBUG_START_COMMAND_ID`（F5，带断点）                                                                       | 逐字对齐；handler = `runCurrent(true)`（断点调试运行）                                                                                                                                                                                                     |
| `workbench.action.debug.run`                                                          | `debugCommands.ts:73` `DEBUG_RUN_COMMAND_ID`（Ctrl+F5，转发 start 带 `noDebug:true`）                                              | 逐字对齐；本仓无 launch 配置，直接以 `runCurrent(false)`（普通运行）对齐 noDebug 语义                                                                                                                                                                      |
| `workbench.action.debug.continue` / `.stepOver` / `.stepInto` / `.stepOut` / `.stop`  | `debugCommands.ts:64/55/56/58/62` `CONTINUE_ID`/`STEP_OVER_ID`/`STEP_INTO_ID`/`STEP_OUT_ID`/`STOP_ID`                              | 逐字对齐；作用于当前暂停 VM（`m_pausedEngine`），不依赖焦点                                                                                                                                                                                                |
| `editor.debug.action.toggleBreakpoint`                                                | `debugCommands.ts:48` `TOGGLE_BREAKPOINT_ID`；handler `debugEditorActions.ts:37-98` `ToggleBreakpointAction.run()`                 | 逐字对齐；handler 取聚焦 `ICodeEditor`，按 `selectedLines()` 逐行 `DebugService.addBreakpoints/removeBreakpoints`（对位基准 run 的 lineNumbers 循环）                                                                                                      |
| `ribbon.page.script` / `ribbon.group.script.run`                                      | `contributes.menus` 的 menubar page/group id（本仓 Ribbon renderer 承接，见 §3.1 豁免）                                            | 脚本 Ribbon 页/组；经 `MenuId::menubar(page)` 登记 `appendMenuItem`，`registerMenu`/`registerMenuGroup` 只放展示元数据                                                                                                                                     |
| 断点/暂停行号 1 基                                                                    | VSCode 断点 `lineNumber` 与 Lua `lua_Debug.currentline` 都是 1 基                                                                  | `DebugModel` 断点行号 1 基；`ScintillaEditorWidget` 监听 `onDidChangeBreakpoints` 画 decoration 时转 0 基 marker（`line-1`）；暂停行 decoration 对位 `current-line` decoration                                                                             |
| 暂停快照 locals/stack                                                                 | VSCode Debug Console 变量视图 / Call Stack 视图（`debug.contribution.ts`）                                                         | `DebugPause.locals/stack` 经 `LogService.append(level=debug)` 逐行上报进调试控制台（变量 `key = value`、栈帧 `#n frame`）；对位基准两视图的消息流形态                                                                                                      |
| `LuaEngine::debugEvaluate`（对位 `IDebugSession.evaluate()`）                         | `debug.ts` `IDebugSession.evaluate()`（经 Debug Console 输入框调用）                                                               | 能力保留在引擎层并由 `test_lua_engine.cpp` 覆盖；本仓无 Debug Console 输入框 UI（VSCode 该能力经输入框调用、无独立命令 id），不自造命令入口，待 REPL 视图落地后接                                                                                          |
| 调试输出走 `log::LogService.append(level, "脚本", text)`                              | VSCode DebugConsole / Output 面板共用 `ILogService` 消息流                                                                         | 运行/调试/暂停/错误/变量快照统一进同一消息流，`level=debug` 供调试控制台过滤；不新建第二套输出通道                                                                                                                                                         |

新增/修改测试全部用 doctest：`test_script_debug.cpp`（命令注册 + Ribbon 撤销 + `ICodeEditor` 接缝 + `DebugModel` 断点增删 + `runCurrent` 调试端到端）、
`test_lua_engine_workbench.cpp`（commands 通道 + 沙箱白名单）。`LuaEngine` 断点暂停/单步/继续/停止/locals/stack/`debugEvaluate`
已由 `test_lua_engine.cpp` 覆盖。
