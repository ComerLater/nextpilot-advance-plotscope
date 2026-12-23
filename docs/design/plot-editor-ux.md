# PlotEditor 用户体验设计（参考 PlotJuggler 4）

> 随码设计文档，描述 `*.psplot` 绘图编辑器的交互体验与参考边界。
> 交互手势与界面呈现以 [PlotJuggler 4](https://github.com/PlotJuggler/PlotJuggler) `main` 分支为参照，渲染内核用 Qwt 7、subplot 容器用 ADS。
> 架构、分层与契约一律遵循 VSCode 口径（见 [架构设计记录](architecture.md) 与 [VSCode 命名对位](vscode-alignment.md)），不引入 PlotJuggler 的架构模型。
> 只写当前状态与设计口径，不抄会随提交变动的计数。

## 参考边界与取舍

**借鉴范围**：只学 PlotJuggler 4 的交互手势与界面呈现——信号树拖放、空白区投放引导、时间轴联动、X/Y 轴锁定缩放、游标读数、图例操作、变换入口、布局复用。
**不借鉴范围**：不引入 PlotJuggler 4 的架构、分层、数据模型与注册机制（`pj_datastore` 列式存储、`pj_runtime` 服务层、`DerivedObject` 体系、XML 布局格式、`PlotDocker`/`TabbedPlotWidget` 的代码组织一概不搬）。本编辑器仍是 VSCode 式工作台：`CustomTextEditorProvider` + `EditorInput` 持有文档、Contribution 注册命令与贡献、DataProvider 注入通道、服务经 DI 解析。分层与契约的设计判据以 VSCode 对位文档为准，PlotJuggler 4 只回答"用户怎么操作、界面长什么样"。

PlotJuggler 4 定义了工程师熟悉的一套时序可视化手势：左侧信号树、左键拖信号入图、右键拖两列建 XY 图、空白区显示投放引导、全局时间轴联动、滚轮与滑块导航、变换与自定义函数、布局保存复用。本编辑器对标这套**桌面时序绘图 UX**，取舍如下：

| 维度            | PlotJuggler 4                     | 本编辑器                                                      |
| --------------- | --------------------------------- | ------------------------------------------------------------- |
| 单图渲染        | Qt RHI / GPU retained 画布        | Qwt 7（vendored `qwt::core` / `qwt::plot`）                   |
| 多 subplot 容器 | ADS `CDockManager`（每 tab 一套） | ADS：每页一个子 `CDockManager`，每 subplot 一个 `CDockWidget` |
| 信号树          | `CurveTreeView` 停靠面板          | 复用现有 DataExplorer 数据源树，不另造一套列表                |
| 顶层外壳        | 独立应用 + SARibbon 风格工具栏    | VSCode 风格工作台壳 + SARibbon，绘图页是 customEditor         |
| 多模态/3D 场景  | `pj_scene2D` / `pj_scene3D`       | 只做时序与飞控仪表/频谱/轨迹，不移植多模态管线                |

Qwt 只负责**单个 subplot 内**的曲线绘制与坐标交互；subplot 的排列、拖拽、浮动、重排、持久化全部由 ADS 承担。飞控专属能力（时间语义、A/B 测量、书签、播放头、派生曲线）在宿主侧基于 Qwt + ADS 自建，不依赖 Qwt 提供。

## 术语

- **page（页）**：`.psplot` 的 `pages[]` 一项，对应编辑器里的一个绘图页签；运行期一个 `QwtSubplotPage`（页内一套 ADS `CDockManager`）。
- **subplot**：页内一块绘图区，运行期一个 `QwtSubplotWidget`（ADS `CDockWidget` 内的 Qwt 画布）；文档布局树节点为 `kind:"subplot"`、内容对象键 `"subplot"`。
- **chartType**：12 种图表类型之一（`timeseries/xy/scatter/traj3d/map/bar/histogram/fft/surface3d/horizon/compass/gauge` 及 `track/waterfall/attitude` 别名），文档字段 `chartType`，Qwt 侧 `QwtSubplotWidget::chartType()` 与 `QwtChartSpec::chartType` 同名。
- 旧 `.psplot` 的 `canvas` / `viewType` / `extraAxes` 只作为读兼容别名，装载时迁移，不再作为现行术语。

## 核心交互清单

| PlotJuggler 4 交互                    | 本编辑器落点                                                                                                          | 当前状态                                                       |
| ------------------------------------- | --------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------- |
| `CurveTreeView` 树 + 过滤框           | DataExplorer 数据源树（`DataSourceTreeWidget`），按源 → 表 → 列分层                                                   | 已具备树与拖拽源；过滤沿用现有实现                             |
| 左键拖信号到已有图：叠加曲线          | `channel_mime` 投到目标 subplot，追加一条曲线（同源叠加，异源新建 subplot）                                           | 已实现                                                         |
| 拖信号到空白区：投放引导 + 新建图     | 空页显示投放引导占位；`channel_mime` 投到页内空白 dock 区，新建 `CDockWidget` 并铺一条曲线                            | 已实现                                                         |
| 右键拖两列信号：新建 XY 图            | 选两列右键拖到空白 dock 区，新建 XY 模式 subplot，以第一列为 X、第二列为 Y                                            | 已实现                                                         |
| subplot 间拖曲线移动                  | `series_mime` 投到另一 subplot，源 subplot 移除、目标 subplot 追加                                                    | 已实现                                                         |
| 全局 link X：所有图共享时间轴         | 一页内所有 subplot 的 Qwt X 轴范围由页级时间视口统一驱动，可开关联动                                                  | 已实现                                                         |
| 滚轮缩放、按住 `X`/`Y` 单轴缩放       | 滚轮缩放 X；按住 `X` 或 `Y` 再滚轮只缩放对应轴；框选放大、拖拽平移                                                    | 已实现                                                         |
| 时间滑块 / Speed / Step size 导航     | 底部 `TimelineWidget` + `PlaybackEngine`，与页级时间视口联动                                                          | 播放条与播放头下发已接线                                       |
| 游标读数、逐样本检查                  | `CurveTracker` 式十字光标与逐曲线读数，一页内游标 X 跨 subplot 同步                                                   | 已实现                                                         |
| 多 tab + 可停靠面板                   | 文档内 `QTabWidget` 页签（一页一套 ADS 子 `CDockManager`）+ subplot 停靠                                              | 已实现（支持拖拽、浮动、重排）                                 |
| 悬浮工具栏（悬停浮现按钮/双击重命名） | 每 subplot 顶部 `QwtSubplotToolbar`：悬停浮现左右拆分/上下拆分/全屏/关闭，双击标题内联重命名，抓手拖动转发 ADS 标题栏 | 已实现                                                         |
| 图例项点击显隐/改色                   | 点击图例项切换曲线可见性、右键改色/移除                                                                               | 已实现                                                         |
| Transform Editor / Custom Function    | 复用 scripting contrib 的 `LuaEngine` 与 `FilterCatalogue` 生成派生曲线                                               | 已实现（`FilterOps` 经 DI 注入，subplot.derived 声明派生曲线） |
| 布局保存与复用                        | `.psplot` 文档存 `page.layout.dockState`（ADS `saveState`），兼容旧 `root.children[]` 网格                            | 已实现                                                         |
| 多数据集时间对齐、叠加对比            | 多源 `datasetOrigin` + 时间偏移，同一 subplot 叠加                                                                    | 多源注入契约已具备                                             |

PlotJuggler 4 把"link X、图例、网格、时间偏移开关"作为全局偏好而非文档状态，使存档的绝对时间视口在不同开关配置下都能定位到同一时刻。本编辑器沿用这一区分：视图开关走工作台偏好，文档只存曲线集合、布局与视口。

## 落地状态

- `common/chart/qwtplot/`：`QwtSubplotWidget`（单画布曲线/XY/散点 + 缩放/平移/游标/图例/A-B 测量/书签/X·Y 单轴锁定缩放 + 拖放接收端）与 `QwtSubplotPage`（页内 ADS 子 `CDockManager` + `CDockWidget` subplot、link X、跨画布游标同步、`saveState`/`restoreState`、空页引导占位）已实现并经 `qwt_subplot_test` 验证。
- `QwtSubplotToolbar`：每 subplot 顶部悬浮工具栏，交互按 PlotJuggler 4 `DockToolbar` 口径实现——抓手光标拖动经合成 `(0,0)` 事件转发给 ADS 标题栏（保留浮动/重排）、鼠标悬停浮现左右拆分/上下拆分/全屏按钮、双击标题内联重命名（Enter 提交、Esc/失焦撤销）、单 subplot 全屏与关闭。与 PJ4 的差异是 UI 用纯代码构建（PJ4 用 `.ui`）；图标用与 PJ4 相同的 Material Symbols SVG 形状（`QwtSubplotIcons.h` 内嵌），经 `QSvgRenderer` 按 `applyColors` 下发的 ink 着色渲染（PJ4 按主题加载 SVG 资源文件）；按钮只发 `splitRequested/fullscreenRequested/closeRequested/titleChanged` 信号，由宿主 `PlotEditorWidget` 走 `QwtSubplotPage::splitSubplot` → 文档回写 → `commitQwtSubplots` 重建链路，不直接操作 ADS/PlotDocker。`CDockWidget` 以稳定 `id` 作 `objectName`，避免重命名或同标题破坏 `dockState`。
- `PlotEditorWidget` 已按文档声明式后端接入 `qwtplot` + ADS：工作台 provider 默认启用 `qwt-ads`，文档也可在 `doc` / `page` / `root` 上以 `renderer: "qwt-ads"` 逐页声明。12 种 chart type 全部由 Qwt 承载：`timeseries/xy/scatter` 走 `QwtPlotCurve` + Qwt 轴/网格/图例；`traj3d/map/bar/histogram/fft/surface3d/horizon/compass/gauge`（含 `attitude/track/waterfall` 别名）走 `QwtChartItem` 自绘参照系并收起 Qwt 轴/网格/图例。旧的 `fastplot` 绘图库已退役并删除，历史 `.psplot` 存档（旧字段 `kind:"canvas"` / `canvas` / `viewType` / `layout.extraAxes`）仍可正常打开，装载时自动迁到 `subplot` / `chartType` / `layout.extraSubplots` 并在保存时写回新格式。页内拖放、同源叠加、异源新建、曲线移动、link X、游标同步、显示开关、视图历史、播放头、A/B 与书签均在 Qwt 页上真实生效。
- 布局持久化走 `page.layout.dockState`（ADS `saveState` 的 base64），保存时刷新、打开时还原，并兼容旧 `root.children[]` 网格声明。
- `qwt_subplot_test` 与 `ps_test_plot_editor_qwt_ads` 分别覆盖承载层契约与编辑器集成契约。
- 派生曲线经 `uischema::FilterOps` 纯 JSON 回调契约接入：script 模块用 bundled `FilterCatalogue` 兑现并按 `registerSingleton(kFilterOpsId)` 注册，绘图贡献从 DI 取用后透传给每个 editor；subplot 以 `derived: [{ source, filter, params, name }]` 声明派生通道，渲染时走同一条取数与 replot 路径，绘图侧不反向依赖 scripting。`ps_test_filter_catalogue` 覆盖 DI 服务契约。

## 布局与持久化模型

每页结构为"一个子 `CDockManager` + N 个 `CDockWidget` subplot"，与工作台顶层 `CDockManager` 分属不同的窗口层级：子管理器挂在页签的 content widget 内，不注册进顶层 `dockWidgetsMap()`，避免浮动拖拽与焦点高亮互相干扰。

- 每个 subplot 对应一个 `CDockWidget`，其内嵌一个 Qwt 绘图控件；subplot 标题取曲线名或用户命名。
- 空页显示投放引导占位，提示左键拖入曲线、右键拖两列建 XY 图；拖入首条曲线后占位隐藏。
- 布局持久化用 ADS `saveState()` / `restoreState()` 序列化为字节数组，存进 `page.layout.dockState`；同时保留每条 subplot 的曲线集合、样式与视口。
- 旧文档只有 `root.children[]` 网格声明，打开时按网格建 `CDockWidget` 并补齐 `dockState`，不丢历史存档。
- 页级时间视口独立于 subplot 的 Y 轴范围：缩放时间只改页级 X 视口，各 subplot 的 Y 自适应或保持手动范围。
- 渲染后端只有 `qwt-ads`：12 种图表类型全由 Qwt 承载，旧 `fastplot` 库已删除；link X、游标同步、网格/边框/图例开关随会话偏好，不写入 `.psplot`。

## 拖放协议

复用已有线协议，不引入新的 MIME 类型：

| MIME                                | 载体                          | 源                | 汇                            |
| ----------------------------------- | ----------------------------- | ----------------- | ----------------------------- |
| `application/x-ngplotscope-channel` | `datasetId\|table\|column`    | DataExplorer 列项 | subplot 空白处 / 已有 subplot |
| `application/x-ngplotscope-series`  | 源画布 id + 曲线三元组 + 标题 | subplot 内曲线    | 另一 subplot（移动）          |

拖放只传逻辑标识，不传控件指针；接收端经 `PlotEditorWidget::DataProvider` 走同一条取数路径。左键拖到已有 subplot 叠加、拖到空白新建，右键拖两列建 XY 图，手势与 PlotJuggler 4 一致。

## 验收口径

- 从 DataExplorer 左键拖一列到绘图页空白，新建 subplot 并显示该曲线；拖到已有 subplot，叠加第二条曲线；右键拖两列到空白，新建 XY subplot。
- 从页内一条曲线拖到另一 subplot，曲线从源 subplot 移到目标 subplot。
- 一个 subplot 内拖动标题栏可重排/浮动，布局存入 `.psplot` 后重开能还原 subplot 位置与曲线。
- 鼠标悬停 subplot 顶部工具栏浮现左右拆分/上下拆分/全屏按钮：拆分在 ADS 中真新增一个 subplot 并落到文档；全屏隐藏其余 subplot、再点恢复；双击标题内联重命名（Enter 提交、Esc/失焦撤销），重命名与关闭均同步回文档并保持 `dockState`。
- 缩放任一 subplot 的 X 轴，若 link X 开启则同页其余 subplot 时间范围同步变化；滚轮与 `X`/`Y` 轴锁定缩放生效。
- 游标在一个 subplot 上移动时，同页其余 subplot 同步显示时间指示与对应曲线读数。
- 工作台默认打开的时序绘图页走 Qwt/ADS 页容器；12 种图表类型（含仪表/频谱/3D/瀑布）均在 Qwt 画布上渲染，历史存档可正常打开。
- 现有 `test_plot_editor`、`ps_test_plot_editor_qwt_ads`、`qwt_subplot_test`、`ps_test_state_view` 全绿，headless/offscreen 模式下不崩溃。
