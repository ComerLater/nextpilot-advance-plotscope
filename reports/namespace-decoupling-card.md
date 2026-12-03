# 卡片：工作台命名空间解耦（minimal 独立产品可复用）

> 状态：**已立卡，本轮不改代码**。用户拍板"先做低风险解耦准备，命名空间全局迁移（165 文件、高风险）先立卡，后续专项做"。
> 依据：用户 1:1 精简版 VSCode 工作台指令；契约 §19/§20（第二产品可复用）。

## 目标

把工作台核心（`src/minimal`）从 `nextpilot::plotscope::*` 命名空间中解耦，使工作台可作为独立产品供第三方复用，`plotscope` 只是其中一个使用方。

## 现状（解耦已做到的部分）

- **链接层独立**：`src/minimal/code/CMakeLists.txt` 只链接 `ps_minimal/ps_workbench_browser/ps_workbench_theme/ps_base_browser`，用 `ps_guard_shell_links` + `ps_guard_closure_has_no_business` 硬拦业务 target。
- **产品身份可注入**：`ProductConfiguration` 是值语义结构，工作台从构造参数 `spec` 取身份，零产品常量分支；`gui_main.cpp` 自行填 minimal 身份，不依赖任何具体产品工厂。本轮已删除死代码 `plotScopeProductConfiguration()`。
- **基本功能归位**：output/markers/debug/notification 全部在 minimal 核心，数据源为 `Workbench::log()`，零业务依赖（批次2/3）。

## 缺口（需后续专项）

1. **命名空间**：约 165 个 `.h/.cpp` 使用 `nextpilot::plotscope::{base,code,commands,configuration,workbench,...}` 命名空间。第三方复用工作台须全局改名或引入中性顶层命名空间（如 `nextpilot::workbench`）。高风险：改动面覆盖全仓 include/using/类型限定，需分批 + 全量编译验证。
2. **服务标识字符串**：`ServiceTypeTag::value()` 中部分带 `vscode.` 前缀（已中性），但命名空间类型仍带 plotscope。
3. **产品配置工厂**：完整产品身份在用方的 `registry::plotScopeProductSpec`（测试/装配层），不在 minimal 核心——已正确，复用方提供自己的 spec 即可。

## 执行建议（后续专项）

- 分批迁移：platform → base → editor → workbench，每批独立编译 + ctest 双配置。
- 保留过渡别名（如 `namespace plotscope = workbench;`）降低一次性改动风险，待全量迁移完成后移除。
- 每批更新 `reports/1to1-naming-mapping.md` 与架构契约 include 规则，确保守卫不削弱。
- 命名空间迁移不改变文件物理路径（已 1:1 落位），只改命名空间标识符。

## 本轮动作

不加代码改动。此卡作为后续专项的输入，已随 PR !313 回填告知管理员。
