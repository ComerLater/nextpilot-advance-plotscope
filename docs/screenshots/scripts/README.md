# 截图场景记录（非可执行脚本）

本目录的 `*.json` 是文档截图的**场景意图记录**：描述每张 `docs/screenshots/*.png` 在当时是怎样摆出来的（加载什么数据、点哪个页、截哪一步）。它们是给人看的复现笔记，不是机器可重放的自动化脚本。

## 为什么不能直接跑

文件的 `steps[].op` 用的是一套历史意图词表（`load` / `plot-all-channels` / `shot` / `page` / `intent` / `dialog` / `action` 等）。这套词表从未有对应的可执行播放器——它们从一开始就是场景描述，仓库里不存在消费这些 op 的程序。因此：

- 用当前工作台驱动（`BrowserWindowDriver::runScript`）跑这些 JSON 会报「未知 op」；驱动的词表是另一套，真源在 `src/minimal/workbench/services/driver/browser/driver.cpp`（`command` / `capturePage` / `settle` / `key` / `click` / `setValue` / `typeInEditor` / `terminate`）。
- 不要把这里的操作名当成驱动支持的 op；两者没有语义映射，也没有可验证的真源能把一套翻译成另一套。

## 想重新生成截图

走工作台自带的截图入口（真源在 `src/minimal/code/electron-main/app.cpp`）：

- `--shot <path>`：起窗后全屏截图落盘并退出。
- `--shot-command <id>`：截图前先执行一次命令 id。
- `--enable-smoke-test-driver --driver-script <json> --driver-out-dir <dir>`：按驱动词表写步骤，逐步执行并截图。

需要带数据进场时，用驱动词表的 `command` 步骤调 `data.load`（配合 `--driver-script`），或先在数据画廊里载入 `tests/fixture/demo_flight.csv`。本目录的旧 JSON 仅作场景参考，不作为 `--driver-script` 的输入。
