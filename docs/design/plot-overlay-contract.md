# Subplot Overlay 脏标记分层契约

> 随码设计文档，描述 `src/plotscope/workbench/contrib/plotting/common/chart/qwtplot` 画布（Qwt 7）的绘制分层、脏标记传播规则与性能不变量。
> **定位声明：这是我们对标 PJ4「游标移动不重算稳态内容」体验的稳态叠加层缓存方案，不是 PJ4 GPU retained layer 的等价物**——
> PJ4 的分层服务其自研渲染后端；Qwt 侧把稳态叠加层（StateBand / Bookmark / A-B 测量）绘制进透明 `QPixmap` 缓存，游标组不进缓存。

## 分层与绘制顺序

`QwtSubplotWidget` 画布每帧按以下顺序合成（下→上）：

| 层         | 内容                                                   | 缓存策略                                                                           | 脏标记                                                                               |
| ---------- | ------------------------------------------------------ | ---------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------ |
| 静态层     | 网格、轴、标题、边框                                   | Qwt 原生绘制（`QwtPlotGrid` / 轴 / `QwtPlotLayout`）                               | Qwt `replot()`；特殊图表由 `QwtChartItem` 自绘并收起坐标轴                           |
| 曲线层     | `QwtPlotCurve` 曲线 / XY / 散点                        | Qwt 曲线采样缓存（宿主按 LOD/采样喂点）                                            | `setSeries` 更新采样即重绘                                                           |
| 稳态叠加层 | StateBand / Marker / Bookmark / A-B 测量               | `QwtOverlayItem`：透明 `QPixmap`（`m_cache`）+ 视口签名（x/y 比例尺 + 尺寸 + DPR） | `m_dirty` + `m_dirtyLayers` 位掩码（`LayerStateBand/Marker/Bookmark/ABMeasure/All`） |
| 游标组     | Crosshair / CursorReadout / 播放头 / 同步游标 / 橡皮筋 | 不进叠加层缓存，每帧实时画（`QwtPlotMarker` 等）                                   | 每帧                                                                                 |

`QwtOverlayItem` 每帧做两件事：脏或签名不符时重建透明缓存，然后把缓存整体贴到画布上。
缓存的是稳态层的**绘制结果**，跳过的是它的重算，而不是跳过把它显示出来。

## 脏标记传播规则

1. **置位即延迟重绘**：稳态层内容变更（书签增删/拖动、marker 生成、A/B 开关、
   状态带数据变化）调用 `QwtOverlayItem::invalidate(layer)`：置 `m_dirty = true` 与对应
   `m_dirtyLayers` 位掩码，然后 `plot()->replot()` 触发下一帧。不直接画。
2. **合成时重建**：下一帧 `QwtOverlayItem::draw()` 发现 `m_dirty` → 重建透明缓存
   （`paintSteady` 重画稳态层）→ 清脏标记 → `++m_rebuilds`（诊断计数
   `overlayCacheRebuilds()`）。
3. **游标组永远不进缓存**：播放头（`QwtPlotMarker`）、同步游标、十字光标/读数框
   每帧变化，直接画在画布上；游标移动不应增加 `overlayCacheRebuilds()`。
4. **视口变化级联**：`setXRange/setYRange` 改变 Qwt `QwtScaleMap`，视口签名
   （x/y 的 `s1/s2/p1/p2`）不符 → 下一帧自动重建稳态缓存。
5. **尺寸/DPR 变化**：缓存按 `QRectF` 对齐尺寸 × `devicePixelRatioF()` 校验，尺寸不符即重建。

## revision 短路（契约层配套）

与画布脏标记正交的另一处防重复开销：`PersistentStateEntry`（`src/plotscope/dataengine/ingest`）支持可选
`revision` 回调——`collect()` 在版本未变时**复用上次序列化结果**（`m_serializeCache`），
跳过昂贵的 serialize（如导出全部曲线样式）。约束：serialize 的输出必须只依赖 revision
覆盖的内容。诊断计数 `lastCacheHits()`。

## 性能不变量（测试锚点）

| 不变量               | 测试                                                  | 断言                                                                         |
| -------------------- | ----------------------------------------------------- | ---------------------------------------------------------------------------- |
| 游标移动稳态层零重建 | `tests/test_qwt_subplot.cpp`（`QwtOverlayItem` 用例） | 首帧建缓存后 20 次 `setSyncCursor` + `grab()`，`overlayCacheRebuilds()` == 0 |
| 稳态置脏正确重建     | 同上                                                  | `setBookmarks` 后 +1、`setABMarkers` 后 +1（置脏延迟到下一帧）               |
| 视口变化触发重建     | 同上                                                  | `setXRange` 后下一帧 rebuild 计数 +1                                         |
| 稳态层像素正确落地   | `tests/test_state_view.cpp`（Qwt 状态带用例）         | 状态带以 0.82 alpha 调色板合成色出现在抓图里；清空后行数归零且可重绘         |
| 特殊图表不叠坐标轴   | `tests/test_qwt_subplot.cpp`（`QwtChartItem` 用例）   | 11 种特殊 kind 的 `gridVisible/boxVisible` 为 false，切回普通曲线即恢复      |

## 缺测判定语义

数据缺测有两种信号，绘制端将其判为断线（不把缺测区间连成直线）：

1. **显式缺测**：内核对全 null 桶输出 `(NaN, NaN)` 桶（LOD 路径），或数据点本身
   x/y 非有限（稀疏路径）——直接 flush 当前段。
2. **静默缺测**：数据源未采样、无 NaN 标记，仅表现为相邻有效点的 x 时间跳跃——
   间距超过"正常间距中位数 × 3"即断开。中位数按各路径自身的相邻间距自适应
   （1kHz 流与 10Hz 流的正常间隔差 100 倍，固定阈值必误判）。

**语义边界（按设计）**：单点缺测（gap = 2×median）**不断线**。原因：LOD 桶聚合
与像素列聚合本身就是近似语义（桶内部分样本缺失时 min/max 仍由其余样本给出），
只有跨越多个采样间隔的持续性缺测才被认为值得断开。该阈值是启发式，系数 3
为经验值，未提供配置口——如未来需要按流配置断线灵敏度，在数据绑定层扩展。
