# 会话交接状态（工作快照，非任务 plan）

> **用途**：防止会话中断后丢失上下文。任何接手的 agent/session 开工前先读本文件，再读 [`AGENTS.md`](../../AGENTS.md) 的硬纪律。
> **更新时机**：每完成一个阶段、每次推送、每个被用户裁定的架构决策，都回头更新本文件。
> **任务 plan 仍走 gitee issue**，本文件只记录"当前进度 + 待决分叉 + 已定方案"，不替代 issue。
> 最后同步：**2026-12-09 18:10 GMT+8**
> 角色定位：**用户=需求方（只管需求），agent=架构师（架构决策自行裁定，不回抛）**。

---

## 1. 当前仓库状态（已用 git 核实）

- 工作分支：`feat/p0-data-plane`（本地与 `origin/feat/p0-data-plane` 一致，head=`475c9914`，ahead/behind=0/0；相对 `origin/main=bd717437` ahead 3）。
- **PR !352**（P0 数据平面补全 + dataload 深度整理）open，review/test 已批准；3 个提交已全部推送：`b4381c01`（P0 基线）→ `093c6e5f`（视图层拆分 + 死代码删除）→ `475c9914`（Session/Manager 命名降噪）。不强推 amend，避开 Gitee hook 的 author≠committer 拒推。**未经用户明确授权不合并**。
- `main` 分支已同步 `origin/main`（PR !347/!349/!350/!351 均已合并，见下）。
- **两个 PR 均已合并到 main**（均经用户明确授权）：
  - **PR !347**（内容寻址身份 + psc 缓存统一指纹，阶段 A/B-1/B-2/B-3 + CI 修复）：`c162826e`，squash 合并；因 main 保护分支不可强推，用户裁定接受 squash 现状。
  - **PR !349**（3b 完整所有权下沉——kernel 内串行化门消除并发别名 UB）：`015ca5fc`，**rebase 合并**（用户明确要求 rebase 模式）。
- 本会话产出提交链（main 上，从旧到新）：

| commit     | 内容                                                                          |
| ---------- | ----------------------------------------------------------------------------- |
| `bcc4d429` | build: 默认全量编译并修复 GitHub CI 与文档漂移                                |
| `437f4f29` | refactor(extensions): 建立 `contributes.languages` 格式声明契约（VSCode 1:1） |
| `525c7b08` | refactor: 删除旧装配层死代码岛（ViewActionService/BatchRunner）               |
| `bb41cb0b` | refactor(data): 建立 `IDataService` 契约并接入 DI 容器（阶段A）               |
| `d370f468` | refactor(data): 命令链路消费契约并修复容器 double-free（阶段B-1）             |
| `7c44962e` | refactor(data): 非命令路径构造注入 + 退役注册树（阶段B-2 代码提交）           |
| `ba820932` | docs: 同步 B-2 完成状态到会话交接文件                                         |
| `b0427d06` | refactor: 退役通用容器并独立 recording 模块（阶段B-3）                        |
| `fc93281d` | fix(docs): 修 CI markdownlint 失败（裸 `get<T>` 与无语言代码块）              |
| `c162826e` | PR !347 合并提交（squash）                                                    |
| `015ca5fc` | feat(kernel): 3b 完整所有权下沉——kernel 内串行化门消除并发别名 UB（PR !349）  |

更早相关：`22f6522a` 消除 CTest 重复注册；`0984cb3f` 全量统一 doctest 并合并同依赖 exe；`975448be` 删除 4 个过期测试。

## 2. 铁律（用户反复强调，违反即返工）

- 契约名 / 服务 id / 消费端真实对位；**不能只 grep，要读代码**；不留空壳 / 死枚举。
- 一个 PR 多次提交，不要拆散；**先 format 再 push**；改动提交到 PR。
- **未经用户明确授权，不合并 PR**（含 !347）。
- 默认全量编译（`PS_WORKBENCH_ONLY=OFF`）；`ON` 仅用于 workbench-only 门禁。
- 改不动的测试改测试、改不了的删除；但"parse 改造大部分有用"，不要过度删除 parser——只删 Pack 和 bench，保留 FormatParser / SPI parser。
- qtest 保留，不转 doctest；其余测试统一 doctest。
- 修测试只改等待机制、不改断言、不删测试（macOS `QFileSystemWatcher` flaky 教训）。

## 3. 用户已批准的最终架构方案

- **旧机制全部退役，采用 VSCode 契约**（用户原话："旧的机制全部退役，采用vscode的契约"）。
- 退役清单：`RegistryNode`/`registryTree`、`DataService` 全局单例、`PS_REGISTER_PACK`、`AppContext`/`Intent` 死装配层、`DatasetRegistry`/`common/registry`。
- `IWorkspace`（数据访问版）/ `IDatasetAccess` 是自研废弃契约，**不恢复**。
- `DataService` 是"假服务 + 上帝类"，去上帝类化；跨模块读数据**不能 include dataload 实现头**。
- Parser 三层：
  1. 格式声明层：`contributes.languages` / FormatParser
  2. 发现层：`FormatCatalog` / `LanguagesRegistry`
  3. 执行层：SPI parser / vtable
- dataload 不直接知道 ccc；parser 发现支持 toolbox 声明格式。
- Dataset 方案（A 方案，Rust kernel 管理索引）：内容指纹与文件名无关；psc 与 dataset 共用同一指纹；派生数据只存配方、**绝不写回**；派生重算在 Rust 侧；C++ 无感按普通列读取。

## 4. 已完成与验证

- 阶段1：`contributes.languages` 声明契约 + `FormatCatalog` + 声明/发现/撤销闭环，端到端测试通过（commit `437f4f29`）。
- 死代码删除：`ViewActionService`/`BatchRunner`/`IScriptCapabilities`（commit `525c7b08`）。
- 构建/CI/文档：默认全量、GitHub CI 修复、文档口径统一（commit `bcc4d429`）。
- 验证结果：全量 Release **34/34**、工作台 Debug **129/129**（本阶段 +1 契约测试）、零重复注册；架构守卫 / format / preflight / push hook **8/8 全绿**。
- format 门禁已按用户要求"先修 format 再推"处理完毕。
- **契约化阶段 A**：建立 `IDataService` 契约 + `kDataServiceId` + `registerSingleton`，DataService 实现接口，容器与全局访问器共享同一实例；新增契约测试。全量 34/34、工作台 129/129 全绿。
- **契约化阶段 B-1（本次）**：命令执行链路真实消费契约——`executeCommandValue`/`executeIfRegistered` 改走真实 `executeById`（修空 accessor bug）；DataExplorerContribution 43 个 + DataContribution 3 个命令 handler 改 `AccessorCommandHandler`，经 `serviceFrom(accessor)` 优先从容器取服务；`dataService()` 定位为对位 VSCode `Registry.as` 的进程级门面。修复阶段 A 遗留的 double-free（容器 SyncDescriptor dispose 误删外部实例）→ 新增 `ExternalDescriptor`（对位 `ServiceCollection.set(id, instance)` 借出语义）+ `registerSingleton` 擦除类型重载。全量 Release **34/34**、工作台 **130/130**（+1 契约测试）全绿，smoke 连续 3 次 rc=0。

### 契约化阶段 B-3（已完成并推送，提交 `b0427d06`）

用户拍板："`orderedTable`/`staticTable`/`entryBase` 通用容器也不要了"、"recording 要成为真正独立模块"、"我只要结果"。架构师裁定一次性落地：

- **通用容器物理删除**：`src/contrib/common/registry/` 整目录删除（`OrderedTable` / `StaticTable` / `EntryBase` 三个头文件 + CMakeLists）。全仓改用 Qt 容器：`QMap<Key,T>` 管键值、`QList<T>` 管序列；值条目去 `EntryBase` 虚基类改纯 struct。
  - `DatasetRegistry` / `SourceRegistry` / `DerivedSeriesStore`：成员改 `QMap`，`find` 用 `constFind()/find()` iterator，`remove` 用返回 count 判断命中；`get<T>()`/`getRaw()` 全删。
  - `Transform`：成员 `QMap<QString,TransformDescriptor>`，`registerBuiltins(QMap&)`，重复 id 先到者为准。
  - `ParserService`：`QMap<QString,ParserEntry>` + `QMap<QString,std::shared_ptr<void>> handles`，遍历用 `constFind`。
  - 守卫：`architecture_contract.py` 移除 `ps_business_registry` 层登记与 registry purity；`check-architecture-contract.py` 的 registry purity 守卫改为"目录不存在跳过"（防复活）。
- **recording 独立模块**：`git mv src/contrib/dataload/recording/* -> src/contrib/recording/`；新建 `CMakeLists.txt`，target `ps_recording`（L1，STATIC），`find_package(Qt6 Core Gui Network)`；`dataload/CMakeLists.txt` 链接 `ps_recording`；`src/CMakeLists.txt` 加 `add_subdirectory(contrib/recording)`。
  - `RecordingBackend` / `RecordingFormat`：去 `StaticTable`，改函数内 static `QList` + register/unregister/find/ids/reset；内置格式/后端由 `Recorders` 构造函数显式 `installBuiltin*`，不依赖静态对象自注册。
  - **关键坑（已修）**：`ps_recording` 初版作 OBJECT 库，对象文件不跨 OBJECT 边界传播，`plotscope-cli`/`plotscope` 链接报一串 `undefined reference to rec::*`；改 STATIC 后 PUBLIC 链接依赖正确传到最终可执行文件。
  - `ps_dataset` include 补 `${CMAKE_SOURCE_DIR}/src/contrib/common/include` 以解析 `ErrorCodes.h`（registry 删除后传递 include 断了）。
- **测试同步**：删 `test_registry_standalone.cpp`（通用容器单测），`test_migration_guards.cpp` 删通用容器守卫，`test_registry_node.cpp` 保留领域断言；`test_dataset_contribution.cpp` 两处 `RecordingXxxRegistry::count()` 改 `ids().size()`（count 已随 StaticTable 删除）。
- **验证（全绿）**：全量 Release **34/34**、工作台 Debug **127/127**（删 3 个过期测试由 130→127）、零编译错误；smoke 连续 3 次 rc=0；format develop 阶段零改动；push 门禁 8/8 全绿。
- **文档同步**：`architecture.md` §5.4 全景表 + 选型纪律 + 目录归属表 + L1 库清单全部重写为新口径；`SESSION_STATE.md` 本条。

### 阶段 P0（2026-12-09，分支 `feat/p0-data-plane`）

用户授权"动手开工 P0"，并附带三问（dataload 混乱 / DerivedSeriesStore 要不要 / StorageService 是什么）。架构师核查后的裁定与改动：

- **死代码清理**：`context::StorageService` 与 `WorkspacePreset` 全仓零消费端（除自身 .cpp 与 CMake 登记），是死代码岛——物理删除 4 文件 + CMake 登记。真实的 `data.workspace.save` 走 `DataExplorerContribution` 的 QSettings，与这俩类无关。注意与 `src/minimal/platform/storage/` 的 VSCode `IStorageService` 对位实现区分——后者有真实消费端与测试，保留。
- **DerivedSeriesStore 保留**：有 30+ 真实消费端（`data.derive.*` 只读结果宿主、数据树穿透读取、`test_dataset_contribution` 断言），不是死代码。
- **P0-1 文本值读取槽——核查后无需改代码**：Rust FFI `ps_dataset_text_at` + C++ `Dataset::textAt/readTextRows` + `executeParams` 全链路早已实装，`data.params` 回传真实 name→value。`architecture.md` 旧注释"文本值暂留占位"是过期文档，已纠正。
- **P0-2 解析参数端到端——已修**：`data.load.pick` 早已把 `options` 放进 args，但 `data.load` handler 与 `loadAndOpen` 忽略了它。补齐 `args["options"]` → `loadAndOpen` → `IngestOptions.parserOptions` → 解析器 `configure` 透传；工作区快照落盘 `parserOptions`、restore 读回重放。顺带修 restore 用错键（`parsers`→`format`，`data.load` 只认 `format`/`data`）。新增守卫测试（分号 CSV + delimiter 参数改变列数，证明 options 未被丢弃）。
- **文档纠偏**：`architecture.md` 澄清录制格式×后端（写入侧，非摄取）、时间缩放/平移（派生 filter 参数，走 data.derive）不属于 `data.load`。

### P0 追加：dataload 深度审查（用户要求"分类不清/文件巨大/概念退役"）

- **再删死代码**：`UdpByteSource`（LiveConnections 中只定义从不实例化的拉取视图壳，实际走 readyRead 推送）与 `common/dataset/include/IngestChannel.h`（仅 CMake 登记、零引用，注释里的 `IIngest` 概念早退役）——物理删除。
- **巨型文件拆分**：`DataExplorerContribution.cpp` 原 **3347 行**、塞 55+ 命令 handler + 数据源树 widget，按职责拆三层：
  - `DataExplorerContribution.cpp`（**1964 行**，命令层）：数据命令 handler + 贡献装配；
  - `DataExplorerTree.cpp`（**1345 行**，视图层）：数据源树 widget + viewsContainers/views 声明；
  - `DataExplorerShared.h`（内部头）：命令 id / 树节点角色 / 薄辅助的**单一真相源**（`inline` 避免多 TU 冲突）；
  - `DataExplorerTree.h`：视图层入口声明。
  - widget 只经命令总线（`executeCommandValue`）调用，不直接 include handler——视图与领域命令解耦，对位 VSCode view/command 分层。
  - 采用**机械切分**（逐行搬家、不重写逻辑）+ 编译/测试双重验证：工作台 128/128 全绿，行为不变。
- **保留项**（有真实消费者，非死代码）：TextModel 四件套（PlotEditor 真用 createModelReference）、LiveConnections（data.live.*）、XlsxWriter（导出切片）、DerivedSeriesStore。`data.recent` 只注册一次（Explorer），DataLoad 仅调用——子审计"双重注册"判断有误，已排除。
- **收尾验证（2026-12-09 17:47，全绿）**：全量 Release 编译 rc=0 / ctest **34/34**；工作台 Debug 重编 rc=0 / ctest **128/128**；C++ format（scope=HEAD）零改动、Markdown prettier 全过；smoke×3（工作台 `plotscope-minimal` + 全量 `plotscope`）各 3 次 rc=0、warnings=0 criticals=0。待提交后跑 `--stage push` 增量门禁并续推 PR !352。

### P0 追加：命名降噪——去 Session/Manager 大概念（用户"为什么要叫 live session、名字叫这么大"）

- **裁定**：用户批评成立。配置面（origin/parserIds/parserOptions + 派生配方）早已统一进 `DataSourceInfo` + workspace 快照，数据面在 Rust kernel；这两个持有者只剩"活跃连接/录制路集合"一个职责，`Session`/`Manager` 名不副实。但职责不能删——socket（QUdpSocket/QTcpServer/fd+notifier）是 Qt C++ 活对象，物理上进不了 Rust、也不可能是静态配置。故**保留职责、降噪命名**。
- **改名（机械，零行为变更）**：
  - `LiveSessionManager`→`LiveConnections`、`LiveSessionInfo`→`LiveConnectionInfo`；文件 `LiveSession.h/.cpp`→`LiveConnections.h/.cpp`；内部 `struct Session`→`Connection`、`m_sessions`→`m_connections`、`session()`→`connection()`、注释"会话"→"连接"。
  - `RecordSessionManager`→`Recorders`、`RecordSessionInfo`→`RecorderInfo`；文件 `RecordSessionManager.h/.cpp`→`Recorders.h/.cpp`；内部 `struct Session`→`Entry`、`m_sessions`→`m_entries`、`session()`→`info()`、注释"会话"→"录制路"。
  - 命令 id（`data.live.*`/`data.record.*`）是对外契约，保留不变。
- **验证（2026-12-09 18:07，全绿）**：工作台/全量编译 rc=0；ctest **128/128** + **34/34**；C++/Markdown format 全过；smoke×3 各 3 次 rc=0、warnings=0 criticals=0。

### 2026-12-09 19:00-19:40　架构整改第二批（审计 IL1OA1 处置 + 用户四裁定，已落地）

**审计处置**：五部分逐条裁定（采纳/部分采纳/不采纳+理由）已回复到 issue IL1OA1（评论 52726751）。

**已完成（commit 7b630b53 + 1aace67e）**：

1. **TextModelResolverService 归 minimal**：IFileService/IUriIdentityService 注册移回 workbench.common.main.cpp；
   新增 minimal 通用 resolver + `registerTextModelContentProvider(scheme, provider)`（契约本就有，provider 改回
   VSCode 异步语义 Promise→Deferred）；dataload 退役 DatasetTextModelService 自注册，只留
   DatasetTextModelContentProvider 经 DataTableEditorContribution 按契约注册 4 个 scheme。`Deferred::takeObject`
   所有权转移 + 弱桥接（无环无泄漏）。
2. **3 个 bug**（审计第四部分 P0 全采纳）：unbindParser ctxs 同步 erase；disconnect 先取所有权再释放（含串口
   notifier 竞态防御）；导出文件名 safeFileName 净化。
3. **live/file 统一（用户裁定）**：LiveConnections.{h,cpp} 删除，connectUdp/Tcp/Serial 并入 IngestOrchestrator
   （单一"源+解析绑定+数据集"编排，差别只在字节驱动）；LiveConnectionInfo→SourceConnectionInfo；
   IDataService 七子系统→五（live() 退役），data.live.* 改调 orchestrator()。
4. **Recorders 归 recording（用户裁定）**：rec::kRecordersService 标识归 ps_recording（Recorders.h）；
   DataService 删 m_record、IDataService::record() 退役；`data.record.*` 改 accessor.get(kRecordersService)；
   DI 登记在 DataContribution.cpp（ps_recording 不反向依赖骨架装配）；DataService ctor 注入 Recorders*
   给编排器做字节旁路。

- 验证：工作台 ctest 128/128；全量 Release ctest 34/34。基线 main=bd717437，分支 HEAD=1aace67e，未推送。

**待办（已立任务卡）**：

- #746 DerivedSeriesStore 整体退役（用户裁定：C++ 门面里派生列=普通列；需确认 Rust 侧派生列枚举，
  必要时加 ps_dataset_list_derived ABI；配方持久化走 workspace 配置）
- #739 QSettings 自建配置改接 IStorageService/IConfigurationService（4 处 key 分流；live/config 空壳删除）
- #740 QMessageBox/QFileDialog 改接 INotificationService/IDialogService（14 处）
- #741 g_dataService/ownerStack 全局旁路退役（handler 已带 accessor，删回退分支）
- 目录归类/文件名/命名空间收敛（批次 4）

## 5. 角色与决策权限

- **用户是需求方，只管需求；agent 是架构师，架构决策自行裁定，不回抛给用户选。**
- 除非新需求引入真正的架构分叉且必须先澄清业务意图，否则不再用"你选 A 还是 B"打断用户。技术选型、重构范围、演进节奏由架构师定。

## 6. 架构师裁定（已拍板，不再重开）

### 阶段3：dataload 所有权下沉 —— **裁定采用 3a**

**裁定：先做内容指纹 → handle 只读索引，保留现有 Rust 所有权边界。3b（完整所有权下沉）原降级为未来里程碑，2026-12-09 经用户要求已启动并完成——采用「kernel 内串行化」形态落地，见本节末「3b 已完成」。**

裁定理由：

1. **技术硬约束**：`PsDataset` 的 FFI ABI 为 `*mut`，`read()` 签名 `&mut self`，`Arc<PsDataset>` 会制造多个 `&mut` 别名 = UB。要上 3b 必须先把 Rust 侧重构为 `&self` + 内部可变性（Mutex/RwLock），那是独立大工程，不是本次能顺带完成的。
2. **需求已全被 3a 覆盖**：用户核心需求——内容指纹与文件名无关、psc/dataset 共用指纹、派生数据不写回、C++ 无感按普通列读取——**全部在 3a 阶段就能拿到**，不依赖 Rust 所有权下沉。3b 解决的是实现层的所有权归属，不是需求。
3. **演进原则**：渐进优于大爆炸。3a 改动面小、可验证、可回滚；3b 牵扯 FFI ABI + Rust 内核 + C++ 门面 + 缓存一致性，一次性改风险不可控。等出现真实痛点（多模块并发写性能）再启动 3b。

3a 落地要点（供执行）：

- 指纹层：psc/dataset 共用内容指纹，与文件名无关，基于内容字节 / Rust 侧唯一编码。
- handle 层：C++ 门面只持有 handle（不持有 `PsDataset`），handle 指向 Rust kernel 索引项；只读访问经串行化封装（`read` 的 `&mut self` 用 mutex 或 kernel 内串行化保证独占）。
- 跨模块：读数据走契约服务（VSCode `ServicesAccessor` 风格），不 include dataload 实现头。
- 参照文件：`ps-abi/src/lib.rs`、`ps_kernel.h`、`Dataset.cpp`、`DatasetRegistry.*`（后者本期退役）。

### 3b 已完成（2026-12-09，分支 `feat/kernel-3b-shared-ownership`）

用户要求落地 3b。裁定原文给了两条等价路径：「`&self` + 内部可变性（Mutex/RwLock）」或 3a 要点里的「kernel 内串行化保证独占」。采用后者——它达成同一目标（消除多持有者并发读的 `&mut` 别名 UB），且不动 4749 行核心的 88 处字段访问、不改 C ABI、不碰刚合并进 main 的 `PsDataset` 自引用指针语义（`rebuild_infos` 里的 `self_ptr`）：

- **内核侧串行化门**：`ps-abi/src/lib.rs` 新增 `ds_lock` 模块——按 dataset 句柄地址分片的 striped 锁表（64 shard），每个句柄绑定一把独占 `Mutex<()>`。
- **49 个数据面 FFI 入口统一加 `ds_gate!(ds)` 宏**：RAII 取锁，函数返回即释放；同一 dataset 的读/写严格串行，不同 dataset 并行。读 FFI 表面仍是 `*mut`（内部 `read()` 要归并 pending 段），但 `&mut` 别名现在被内核锁强制互斥，"调用方自行串行化"从文档契约变成代码强制。
- **锁表回收**：`ps_dataset_free` 在释放对象后 `ds_lock::remove`，避免锁条目随创建/销毁无限增长；在途 guard 仍持 Arc，安全。
- **无死锁**：FFI 间无嵌套调用（括号精确匹配验证），`add_channel` 等辅助函数只收 `&mut PsDataset` 引用、在已持锁的 FFI 内调用，不二次取锁。
- **并发验收测试**：新增 `ps-abi/tests/shared_ownership.rs`——4 线程经 `Arc` 共享一个句柄并发读（value_at + read_window 混合路径），断言值与串行读一致；另测释放后地址复用。Cargo 自动发现。
- **验证**：全量 `cargo test --release`（32+10+2+1+67+69+2+43 全绿，含新增并发测试）、全量 Release **34/34**、零编译错误。

**`&self` 完整 FFI 签名重构——2026-12-09 已裁定为「非问题，不再作为待办」**（用户不懂技术、授权架构师判断"是问题就修"）。实证核对结论：

- **UB 已真正消除**：接收 `PsDataset` 的 50 个 FFI 全部入口 `ds_gate!` 加锁（脚本括号匹配复核，零遗漏）；`ps_dataset_free` 自身也走同一把锁，与在途读严格串行——不存在 free 与读的竞态窗口。C++ 侧 `shared_ptr` 最后一个引用释放才调 free，此时无在途读者。
- **`&self` 改造不改任何可观测行为**：它只是把 `*mut`→`*const`、锁从 FFI 边界移进结构体内部，语义与当前 kernel 内串行化完全等价。不是修 bug，是架构美化。
- **风险收益不匹配**：改 51 个 FFI 签名会连锁改 C 头 + C++ 门面 + 自引用指针语义（`rebuild_infos` 的 `self_ptr`），动的正是刚合并进 main 的稳定数据面。

裁决：**不修**。此条从"遗留待办"中永久移除；除非将来出现"多模块并发写性能"真实痛点（当前无、且 C++ 侧无并发写路径），否则不再启动。

### 契约化阶段 B-1（已完成）

命令执行链路已真实消费 `IDataService` 契约：`serviceFrom(accessor)` 优先 `accessor.get(kDataServiceId)`、回退进程级访问器（测试/未装配场景，两路恒为同一实例）。46 个命令 handler 全部改 `AccessorCommandHandler`，`executeCommandValue` 走真实 `executeById`。`dataService()` 明确定位为对位 VSCode `Registry.as` 的进程级门面（非假服务本体）。

**阶段 A 遗留 double-free 已修**：`registerSingleton` 原用 `SyncDescriptor`（容器 dispose 时 delete 实例），但 DataService 实例所有权在 DataContribution/测试 → smoke 退出时 double-free（SIGSEGV，栈在 `SyncDescriptor<IDataService>::destroyRaw`）。修复：新增 `ExternalDescriptor`（createRaw 同、destroyRaw 空，对位 `ServiceCollection.set(id, instance)` 借出语义）+ `registerSingleton` 擦除类型重载。smoke 连续 3 次 rc=0 坐实。

### 契约化阶段 B-2（已完成并推送，代码提交 `7c44962e`）

残留非命令路径已全部改为构造注入 `IDataService*`，全局 `dataService()` 仅剩装配/测试注入职责：

- **B-2a 构造注入**：
  - `DataTableEditorProvider` 构造注入 `ServicesAccessor`（空 accessor fallback 兼容独立测试），`DataTableEditorContribution` 创建时传 accessor。
  - `DataSourceTreeWidget` 构造注入 `IDataService*`，6 处 `dataService()` 改成员 `m_service`；`createDataSourceTree(editors, service, parent)` 签名加参，`DataExplorerContribution` 构造期 `serviceFrom(accessor)` 解析后值捕获进 lambda。
  - `DatasetTextModelService` 构造注入 `IDataService*`（第 4 参，默认 nullptr 兼容测试），`resolveDataset`/`ensureWatchingDatasets`/`resolvePending` 经 `resolveDataService()` 取服务；装配点 `TextModelServiceRegistrar` 注入 `accessor.get(kDataServiceId)`。
  - `DataLoadContribution` 存成员 `m_accessor`，`loadAndOpen` 首参改 `IDataService*`，调用走 `serviceFrom(m_accessor)`。
  - 命令链路遗漏的 `applyDerive`/`kCmdOpenTable` 也改走 `serviceFrom(accessor)`。
- **B-2b 注册树退役**：
  - 物理删除 `registryNode.h/.cpp`、`registryTree.h/.cpp` 四个文件；`ps_business_registry` 仅保留 `orderedTable.h`/`staticTable.h`/`entryBase.h`（通用容器）。
  - `DatasetRegistry`/`SourceRegistry`/`DerivedSeriesStore` 去掉 `RegistryNode` 继承改直接继承 `QObject`，`count/keysAsStrings/get<T>/getRaw/objectAdded/objectRemoved` 下沉为各自能力（自包含）。
  - 测试同步：`test_registry_node.cpp` 重写保留业务表领域断言（CRUD、`get<T>`、信号）、删注册树机制断言；`test_migration_guards.cpp` 第一条守卫改为"三表由服务持有互不干扰"；`test_dataset_standalone.cpp` 删多余 include。
  - 文档同步：`architecture.md` §5.4 表格+纪律、`vscode-alignment.md` §3 例外登记、`SESSION_STATE.md`。
- **验证（全绿）**：全量 Release **34/34**、工作台 Debug **130/130**、零编译警告；smoke 连续 3 次 rc=0（注册树退役无 double-free）；develop/commit/push 门禁全绿、pre-push hook **8/8**、架构守卫全绿。已推送，本地与远端同步 0/0，工作区干净。
- **推送踩坑**：pre-push hook 基准是 `origin/main...HEAD`（比手动 `--stage push` 的 upstream 基准范围更大），抓到 `test_registry_node.cpp` 一个多余空行——已修并 amend 进 `7c44962e`。教训：推之前除手动门禁外，用 `python3 tools/ci/check-format.py --scope origin/main...HEAD --only cpp` 按 hook 同基准复核。

**命名空间坑（已修）**：`DataExplorerContribution.cpp` 位于 `contrib::data` 命名空间，短名 `data::IDataService` 会解析成 `contrib::data::IDataService`，必须用全限定名 `::nextpilot::plotscope::data::IDataService`（与文件里既有的全限定 `dataService()` 调用一致）。

**Qt 门禁（已绕过）**：改 CMakeLists 触发 reconfigure 时 setup.py 会尝试重新下载 Qt（网络失败）。用 `CI=1` + `PS_QT_DIR/CMAKE_PREFIX_PATH=/root/.ps-deps/toolchain/qt/6.2.4/gcc_64` 绕过。

### 阶段4 / 阶段5

按上述 3a 路线继续推进跨模块工作模式与 DataService 去上帝类；具体需求等用户下发，架构拆分由架构师规划。

## 7. 运维速记

推送、认证、查 CI、Gitee token 路径、GitHub 镜像 CI、clang-tidy 锁定版复现等，全部见 [`AGENTS.md` §7](../../AGENTS.md#7-仓库运维速记gitee-主仓--github-镜像-ci)。**别临时摸索，先读那节。**
