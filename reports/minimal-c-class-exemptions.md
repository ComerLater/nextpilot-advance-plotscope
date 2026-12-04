# C 类豁免清单 · 逐项判定依据

> 基准：VSCode `1.148.0` / commit `661626d0`，本地副本 `/tmp/vscode-1148`（逐行取证）。
> 本文为 `minimal-deep-audit-1to1.md` 第四节 C 类 10 项的展开。每项给出：本仓现状 / 基准对应 / 差异性质 / 豁免理由 / 否决后果 / 建议。
> 判定口径沿用铁律：**只有 ads、SARibbon、语言差异（C++ vs TS / Qt / QWidget / std::function / 类型擦除 / 闭包具名化）、代码风格、破坏 headless、深度复杂且暂时用不上的模块**可豁免；其余必须 1:1。

## 快速判定表

| #   | 项                                                | 差异性质                                       | 属于哪类例外                 | 建议                              | 你若否决，要做什么                                                                 |
| --- | ------------------------------------------------- | ---------------------------------------------- | ---------------------------- | --------------------------------- | ---------------------------------------------------------------------------------- |
| 1   | `scoreFuzzy` 两参                                 | **签名不一致**（基准四参）                     | 无合格例外                   | ✅ **已否决豁免并重构**           | 已按基准补四参、对齐顺序与语义，调用点+测试全改，ctest 32/32                       |
| 2   | `StatusBarItem`                                   | 对位 API 层类型名，实现形态不同                | 语言差异 / Qt 承载           | 同意豁免                          | 改名为基准实现类名 `ExtHostStatusBarEntry`（但那是对接层，本仓无 extHost）         |
| 3   | `IconRegistry`                                    | 基本一致（单例 vs 函数访问）                   | 语言差异（单例承载）         | 同意豁免                          | 改为基准 `getIconRegistry()` 自由函数形态                                          |
| 4   | `StorageService` 实现类命名                       | 缺基准 `AbstractStorageService` 抽象层         | 无合格例外                   | ✅ **已否决豁免并按基准建抽象层** | 已建 AbstractStorageService + IStorage 后端 + FileStorage，StorageService 改为子类 |
| 5   | `IDescriptor`/`SingletonServiceDescriptor`        | C++ 类型擦除必需                               | 语言差异（headless DI 容器） | 同意豁免                          | 无可行 1:1（TS 用 any + 结构化类型，C++ 无对应）                                   |
| 6   | `SettingsEditorWidget`                            | QWidget 承载基准自管 DOM 的编辑器              | 语言差异 / Qt                | 同意豁免                          | 无法 1:1（基准 EditorPane 是 DOM，本仓必须 QWidget）                               |
| 7   | `CommandPalette` 类                               | 基准无独立 UI 类，但对位 QuickAccessController | 报告表述需修正 + 语言差异    | 同意豁免（修正依据）              | 报告"全库无此类"改为"无独立 UI 类，机制对位 quickaccess"                           |
| 8   | f1 分支                                           | 本仓走 metadata 全量收集                       | **空壳清零**（非纯豁免）     | 同意豁免                          | 补 `appendMenuItem(MenuId.CommandPalette)`，但本仓无消费者→死代码，违反铁律        |
| 9   | `SyntaxHighlighter`/`ps_native_abi`               | Qt 平台形态 / 无 Node 扩展对接                 | 语言差异 / 平台              | 同意豁免                          | 无可行 1:1（基准用 Monarch tokenizer + Node 原生扩展）                             |
| 10  | Search / debug / scm / terminal / notebook / chat | 深度复杂模块                                   | 用户明确"不搬"               | 同意豁免                          | 若否决：逐个从基准搬 TextSearch 引擎、Debug 会话、SCM 模型等完整机制               |

---

## 逐项判定依据

### 1. `scoreFuzzy` 两参 —— ✅ 已否决豁免并重构（用户裁定）

> **落地状态**：已按基准对齐——签名 `scoreFuzzy(target, query, queryLower, allowNonContiguousMatches)`、`queryLower` 作为调用方预小写缓存、`allowNonContiguousMatches=false` 强制连续子串；调用点 `commandsQuickAccess.cpp` 与测试 `test_minimal_workbench.cpp` 全改，build + ctest 32/32 通过。以下为当初的取证依据，保留备查。

- **本仓现状**：`base/common/fuzzyScorer.h:10` `int scoreFuzzy(const QString &query, const QString &target)`，两参；调用点 `commandsQuickAccess.cpp:331-332`。
- **基准对应**：`fuzzyScorer.ts:25` `scoreFuzzy(target, query, queryLower, allowNonContiguousMatches)`，**四参**。
- **差异性质**：不只是"语言差异"——基准多出 `queryLower`（预小写缓存）和 `allowNonContiguousMatches`（是否允许非连续匹配）两个语义参数。本仓两参是简化。
- **豁免理由**：**不成立**。这两参不是 Qt/C++ 承载必需，是基准语义本身；参数顺序也不同（基准 target 在前，本仓 query 在前）。
- **否决后果 / 要做的**：把签名改为 `scoreFuzzy(target, query, queryLower, allowNonContiguousMatches)`，调用点补 `query.toLower()` 与 `false`（或按基准语义决定是否允许非连续），补对应测试。
- **建议**：**否决豁免，本轮补参**。这是 10 项里唯一实质未对位的签名。

### 2. `StatusBarItem` —— 同意豁免

- **本仓现状**：`workbench/services/statusbar/browser/statusbar.h` 定义 `class StatusBarItem`（UI 句柄），实现在 `parts/statusbar/statusbarPart.cpp:236`，带 show/hide/dispose/setText/getId 等。
- **基准对应**：扩展 API 层 `vscode.StatusBarItem`（`vscode.d.ts` 声明，`extHost.api.impl.ts:940 createStatusBarItem`）；工作台内部 `IStatusbarEntryAccessor`（`statusbar.ts:232` 更新句柄）。
- **差异性质**：本仓把 API 层的公开类型名 `StatusBarItem` 用作工作台内部句柄，基准内部句柄叫 `IStatusbarEntryAccessor`、API 实现叫 `ExtHostStatusBarEntry`。本仓无 extHost 进程，两个角色合并。
- **豁免理由**：**语言差异 / 架构承载**——基准是主进程+扩展宿主进程双进程，本仓单进程，无法 1:1 复刻 `ExtHost*` 类型；对位的是**扩展 API 层的公开名** `StatusBarItem`，这个名字基准真实存在。
- **否决后果**：改名为 `ExtHostStatusBarEntry` 会误导（本仓无 extHost），改名为 `IStatusbarEntryAccessor` 则丢掉 API 层名——两者都更糟。
- **建议**：同意豁免，报告补注"对位 API 层 `vscode.StatusBarItem`，非工作台内部 `IStatusbarEntryAccessor`"。

### 3. `IconRegistry` —— 同意豁免（形式差异）

- **本仓现状**：`platform/theme/common/iconRegistry.h:45` `class IconRegistry`，进程级单例 `instance()`（`iconRegistry.cpp:33`）；消费者 `titlebarPart.cpp:272`。
- **基准对应**：`theme/common/iconRegistry.ts:160` `class IconRegistry extends Disposable implements IIconRegistry`；访问入口 `getIconRegistry()`（`:309`）自由函数；接口 `IIconRegistry`（`:94`）。
- **差异性质**：类名、结构、方法基本对位；差异在访问方式——本仓用 Meyers 单例 `instance()`，基准用模块级 `getIconRegistry()` 函数。
- **豁免理由**：**语言差异**——C++ 无 TS 模块级惰性初始化语义，单例是等价承载；类名 `IconRegistry` 本身基准真实存在，非自造。
- **否决后果**：改成 `getIconRegistry()` 自由函数可行（低代价），但只是形式，不改任何功能/契约语义。
- **建议**：同意豁免；若你坚持形式一致，可低成本改成 `getIconRegistry()`，不违反任何约束。

### 4. `StorageService` 实现类命名 —— ✅ 已否决豁免并按基准建抽象层（用户裁定）

> **落地状态**：用户裁定否决豁免——"现在功能没有不代表以后没有，骨架先立起来，注释标明当前只实现了 storage"。已按基准建 `AbstractStorageService` 抽象基类 + `IStorage` 后端接口 + `FileStorage` 具体实现，`StorageService` 改为继承抽象基类、只实现 5 个 abstract 钩子；通用 get/store/remove/keys/flush/initialize 下沉到基类。无消费者机制（key-target、空闲调度、profile/workspace 切换）建骨架 + 注释标明范围。build + ctest 32/32 通过。以下为当初的取证依据，保留备查。

- **本仓原状**：`platform/storage/common/storageService.h` `class StorageService final : public IStorageService`，接口在 `storage.h`。
- **基准对应**：`storage.ts:61 IStorageService`（对位）；`:330 AbstractStorageService extends Disposable implements IStorageService`（承载全部通用实现，经 `getStorage(scope)` 转发）；5 个具体子类（Browser/InMemory/Remote/UserProfile/ApplicationMain）；`base/parts/storage/common/storage.ts:77 IStorage` 后端接口。
- **原差异性质**：缺基准的抽象基类层——本仓把通用逻辑直接写在唯一具体类里；基准为多后端复用而抽象。
- **重构做法**：骨架 1:1 对齐——`AbstractStorageService` 持有 `IStorage* getStorage(scope)` 钩子，get 系列/store/remove/keys/storeAll/flush/initialize 全下沉；事件用 Qt signal 承载（onDidChangeValue/onDidChangeTarget/onWillSaveState）；5 个 abstract 钩子（hasScope/doInitialize/getStorage/getLogDetails/switchToProfile/switchToWorkspace）；`FileStorage` 实现 `IStorage` 承载本地 JSON 文件后端；`StorageService` 只实现钩子。
- **当前实现范围（注释标明）**：PROFILE/ApplicationShared scope 无后端、key-target 映射、flushWhenIdle、profile/workspace 切换均为骨架占位（无消费者），以后接后端不改结构。

### 5. `IDescriptor` / `SingletonServiceDescriptor` —— 同意豁免

- **本仓现状**：`platform/instantiation/common/instantiation.h:70` `createInstanceRaw(const IDescriptor&)`；`workbench/common/contributions.h:97` 用 `shared_ptr<const IDescriptor>`；`workbench.cpp:189` 遍历 `getSingletonServiceDescriptors()`。
- **基准对应**：`instantiation/common/instantiation.ts` / `descriptors.ts` 用 `SyncDescriptor<T>` + `ServiceIdentifier` + 结构化对象，`getSingletonServiceDescriptors(): [ServiceIdentifier<any>, SyncDescriptor<any>][]`，靠 TS 泛型 + any 承载任意类型。
- **差异性质**：C++ 无 any/泛型擦除，DI 容器要存异构服务描述符，必须用类型擦除（`IDescriptor` 接口 + 虚 `createInstanceRaw` 返回 `void*`）。`SingletonServiceDescriptor` 是 descriptor 的具名化。
- **豁免理由**：**语言差异（headless DI 容器）**——这是 C++ 实现异构依赖注入的最低限度机制，删掉容器就无法 headless 构造服务。
- **否决后果**：无可行 1:1 方案（C++ 无 TS 的结构化类型 + any）。
- **建议**：同意豁免，报告已登记为"语言差异"。

### 6. `SettingsEditorWidget` —— 同意豁免

- **本仓现状**：`workbench/contrib/preferences/browser/settingsEditorWidget.h/.cpp`，QWidget 承载设置页面；`preferences.contribution.cpp` 里 `qobject_cast<SettingsEditorWidget*>` 聚焦 section。
- **基准对应**：`preferences/browser/settingsEditor2.ts:121` `class SettingsEditor2 extends EditorPane`，自管 DOM（`searchWidget`、`settingsTargetsWidget` 等子 widget）。
- **差异性质**：基准 EditorPane 渲染到 DOM，本仓必须渲染到 QWidget；`Widget` 后缀是本仓对 QWidget 承载的命名约定。
- **豁免理由**：**语言差异 / Qt 承载**——DOM 无法在 headless C++ 里 1:1 复刻。
- **否决后果**：无可行 1:1（无法生成 DOM）。
- **建议**：同意豁免。

### 7. `CommandPalette` 类 —— 同意豁免（但报告依据需修正）

- **本仓现状**：`workbench/browser/commandPalette.h/.cpp`，`CommandPalette::Item` 结构，`buildCommandItems()` / `buildQuickItems()` / `buildLineItems()`（`workbench.cpp:1156/1211/1271`）。
- **基准对应**：**没有** `class CommandPalette` 独立 UI 类（`grep -rln "class CommandPalette" src/vs` 为空）；但对位机制存在：
  - `MenuId.CommandPalette`（`actions.ts:100`）；
  - `ICommandPaletteOptions`（`actions.ts:785`）；
  - `QuickAccessController` / `commandsQuickAccess.ts` 是实际命令面板实现。
- **差异性质**：报告第 58 行"基准 661626d0 全库无此类/文件"**表述过强**——准确说法是"无同名独立 UI 类，机制对位 quickaccess"。本仓把命令面板 UI 聚成一个 `CommandPalette` 类，是 C++ 承载选择。
- **豁免理由**：**语言差异 / 承载**——基准命令面板是 QuickAccess 框架 + 贡献点拼装，本仓聚成单类；机制已对位（A6 已补 `IQuickAccessRegistry` 等契约）。
- **否决后果**：要把 `CommandPalette` 拆成基准的 QuickAccess provider + 贡献点，属于深度重构但可行；当前单类不影响契约（面板入口已走 `IQuickAccessRegistry`）。
- **建议**：同意豁免，但**修正报告第 58、32 行的依据表述**（把"全库无此类"改成"无同名独立 UI 类，机制对位 quickaccess"）。

### 8. f1 分支 `MenuId.CommandPalette` —— 同意豁免（空壳清零）

- **基准对应**：`actions.ts:848` `registerAction2` 在 `f1` 为真时 `MenuRegistry.appendMenuItem(MenuId.CommandPalette, { command, when })` + `addCommand(command)`。
- **本仓现状**：`workbench.cpp:383` 有 `appendMenuItem` 调用，但命令面板走 `buildCommandItems()` 的 **metadata 全量收集**（`workbench.cpp:1156+`），不依赖菜单项登记。
- **差异性质**：基准靠贡献点收集命令，本仓靠遍历注册表收集。**若强行补 `appendMenuItem(MenuId.CommandPalette)`，这些菜单项无人消费**（本仓命令面板不读菜单注册表），成为死代码。
- **豁免理由**：**空壳清零**——不是纯语言差异，而是"补了也白补"的死代码，违反铁律中"形式空壳清零"的要求。
- **否决后果**：补登记 → 引入无消费者死代码；或连带重构命令面板改为读菜单注册表（大工程，且与 A6 quickaccess 机制重复）。
- **建议**：同意豁免，报告把理由从"语言差异"更正为"空壳清零"（现已如此）。

### 9. `SyntaxHighlighter` / `ps_native_abi` —— 同意豁免

- **本仓现状**：`workbench/contrib/files/browser/syntaxHighlighter.h/.cpp`；`workbench/services/extensions/common/ps_native_abi.h`。
- **基准对应**：
  - 语法高亮：基准编辑器用 Monarch tokenizer（`editor/standalone/common/monarch/`）+ `TokenizationRegistry`，绑定浏览器 DOM 渲染；本仓无编辑器 DOM。
  - 原生扩展：基准有 Node/Electron 原生模块（`.node` ABI），本仓无 Node 运行时。
- **差异性质**：平台形态差异（Qt 无 Monarch/DOM，C++ 无 Node ABI）。文件名已按铁律小写化。
- **豁免理由**：**语言差异 / 平台形态 / AGENTS 已豁免**。
- **否决后果**：无可行 1:1（无 DOM、无 Node）。
- **建议**：同意豁免。

### 10. Search / debug / scm / terminal / notebook / chat —— 同意豁免（深度复杂）

- **本仓现状**：`workbench/contrib/` 下只有 `debug`、`files`、`keybindings`、`markers`、`output`、`preferences` 六个 contrib 目录；**无** search / scm / terminal / notebook / chat。
- **基准对应**：这些是 VSCode 工作台的完整子系统：
  - Search：TextSearch 引擎 + ripgrep SDK + 结果树；
  - Debug：DebugSession + DAP 协议 + 断点/变量/调用栈模型；
  - SCM：SourceControl 模型 + 变更列表 + 提交操作；
  - Terminal：pty 宿主 + xterm.js 终端渲染；
  - Notebook / Chat：各自的编辑器模型与 AI 会话。
- **差异性质**：**深度复杂、暂时用不上**——这些模块依赖 Node/Electron RPC、xterm.js、DAP 等完整机制，minimal 工作台不承载。
- **豁免理由**：**用户明确"不搬"**（深度复杂模块不搬的铁律）。
- **否决后果**：若否决，需逐个从基准搬完整子系统（TextSearch 引擎、DAP、pty 等），工作量以万行计，且依赖当前 minimal 不具备的运行时。
- **建议**：同意豁免。

---

## 裁定进度

1. ~~**第 1 项 `scoreFuzzy`**：建议否决豁免、本轮补参~~ → ✅ **已执行**：用户裁定否决，已按基准对齐四参并验证通过，移出豁免清单。
2. ~~**第 4 项 `StorageService` 抽象层**~~ → ✅ **已执行**：用户裁定否决豁免，已按基准建 `AbstractStorageService` + `IStorage` + `FileStorage`，验证通过，移出豁免清单。
3. **第 7 项 `CommandPalette` 依据**：报告"全库无此类"表述过强，建议改为"无同名独立 UI 类，机制对位 quickaccess"。是否修正？

其余待裁定项建议同意豁免（第 2/3/5/6/8/9/10 项）。
