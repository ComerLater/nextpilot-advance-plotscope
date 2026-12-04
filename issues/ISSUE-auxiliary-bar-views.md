# [1to1] 完善右侧辅助面板（Secondary Side Bar / AuxiliaryBar）的视图内容

> 从 PR `refactor/1to1-layout-include-ikzx9p` 拆出，本期不改，PR 合并后单独处理。
> 标签建议：`1to1` `views` `enhancement`

## 背景

VSCode 右侧有辅助面板（Secondary Side Bar / AuxiliaryBar），默认放"大纲/时间线"等视图。本仓**机制骨架齐全但内容为空**：

- 已有：`ViewContainerLocation::AuxiliaryBar`、命令 `workbench.action.toggleAuxiliaryBar`（`Ctrl+Alt+B`，对位 `auxiliaryBarActions.ts`）、Ribbon「显示/隐藏辅助栏」按钮、layout 映射 `RightDockWidgetArea`、状态栏显示逻辑。
- 缺失：全仓**没有任何 view container 注册到 `area="auxiliaryBar"`**。骨架里唯一的 view container 是 `workbench.panel`（`area="panel"`）；业务侧的"属性/大纲"视图在 contrib 里、空 workspace 不加载。

实测：`Ctrl+Alt+B` / 命令面板执行 Toggle Secondary Side Bar 后，状态栏提示"已显示"，但右侧**没有任何可见面板**——因为没有内容可停靠，dock 宽度为零。

相关文件：

- `src/minimal/workbench/contrib/auxiliarybar/auxiliaryBarActions.cpp`（命令骨架）
- `src/minimal/workbench/services/views/browser/viewsService.cpp:128-133`（area → location 映射，auxiliaryBar 分支存在）
- `src/minimal/workbench/browser/parts/views/viewsViewlet.cpp:41-75`（builtin view contributions，只有 panel）
- `src/minimal/workbench/browser/layout.cpp:678`（AuxiliaryBar dock 创建/查找）

## 与 VSCode 基准的差距

基准 `workbench.contribution.ts` / `outline.contribution.ts` / `timeline.contribution.ts` 在 `ViewContainerLocation.AuxiliaryBar` 注册了 `outline`、`timeline` 等视图容器，本仓一个都没有。机制对位、功能（可见内容）缺位。

## 验收标准

- [ ] 至少注册一个骨架视图容器到 `area="auxiliaryBar"`（建议对位基准的"大纲" `outline` 或"属性"，走 builtin workbench views contribution）。
- [ ] 该视图声明遵循现有 `IViewContainer`/`IView` 契约（id/title/icon/area/order），经 `ViewsRegistry` 注册。
- [ ] 空 workspace 启动后，命令面板 `Toggle Secondary Side Bar`（Ctrl+Alt+B）或 Ribbon「显示/隐藏辅助栏」能真实显示右侧面板，含可见内容。
- [ ] 视图切换/关闭/owner 卸载行为与 sidebar/panel 一致（复用 ViewsService.openView / Layout 摆放）。
- [ ] 全量 build + ctest 32/32 + clang-format + preflight 全绿，补一条 GUI/单测断言辅助栏可显示。

## 备注

属"功能缺位"而非"机制不一致"：命令、快捷键、落区机制都已 1:1 对位，只差注册进视图内容。
