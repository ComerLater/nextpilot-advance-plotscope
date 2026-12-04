# [1to1] storage 后端 1:1：JSON 文件 → SQLite state.vscdb

> 从 PR `refactor/1to1-layout-include-ikzx9p` 拆出，本期不改，PR 合并后单独处理。
> 标签建议：`1to1` `storage` `enhancement`

## 背景

当前 minimal 工作台的持久化用 JSON 文件（`application.json` / `workspace.json`），结构为嵌套 QJsonObject，例如：

```json
{ "workbench.layout": { "adsLayout": "AAAB...", "layoutVersion": 5 } }
```

生成代码：`src/minimal/platform/storage/common/fileStorage.cpp:106`（`QJsonDocument(m_data).toJson()`）、`storageService.cpp:16`（建两个 JSON 文件）。

## 与 VSCode 基准的差距（1.148.0 @ 661626d0）

| 维度     | 基准                                                                                                                              | 当前                          |
| -------- | --------------------------------------------------------------------------------------------------------------------------------- | ----------------------------- |
| 后端     | SQLite `state.vscdb`（`base/parts/storage/node/storage.ts:343`、`platform/storage/electron-main/storageMain.ts:294`）             | JSON 文件                     |
| 表结构   | `ItemTable(key TEXT UNIQUE ON CONFLICT REPLACE, value BLOB)`                                                                      | 嵌套 QJsonObject              |
| key 命名 | 离散 `workbench.xxx`（`layout.ts:3522` 的 `STORAGE_PREFIX='workbench.'`，如 `workbench.activityBar.visible`、`editorpart.state`） | 聚合成单个 `workbench.layout` |
| scope    | APPLICATION / PROFILE / WORKSPACE / APPLICATION_SHARED                                                                            | 只有 Application / Workspace  |

**注**：契约层（`IStorage` / `AbstractStorageService` / `StorageScope` / get/set/getObject/flush）已对齐基准，本 issue 只处理**后端与 on-disk schema**，不动契约。

## 验收标准

- [ ] `FileStorage` 换成基于 Qt `QSqlite` 的后端，落 `state.vscdb` + `ItemTable(key, value)`，key 唯一、value 为字符串/BLOB。
- [ ] key 改回离散 `workbench.xxx`，按分区拆开（如 `workbench.sidebar.hidden` / `workbench.panel.hidden` / `editorpart.state` 等），不再聚合成单个 `workbench.layout`。
- [ ] `adsLayout` 作为其中一个 value 保留（ADS 停靠系统属用户允许的豁免项，VSCode 无对应物）。
- [ ] 提供旧 JSON 文件的一次性迁移读取，避免已有用户状态丢失（版本门槛/kDockLayoutVersion 现有机制可复用）。
- [ ] `StorageScope` 补齐 PROFILE / APPLICATION_SHARED（至少留出枚举与 getStorage 分支骨架，单 profile 场景可落同一后端）。
- [ ] 全量 build + ctest 32/32 + clang-format + preflight 全绿。

## 备注

此差距已在 `docs/design/vscode-alignment.md` 与审计报告登记；非"语言差异"——Qt 有 QSqlite，能做 SQLite 后端，故不自创 JSON 豁免。
