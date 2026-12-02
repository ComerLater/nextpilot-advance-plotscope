# src 目录

当前物理布局按 VSCode 的 `base / platform / workbench / code` 分层，产品根只有 `src/minimal`。

```text
src/
├── minimal/
│   ├── base/          通用基础设施
│   ├── platform/      平台服务（commands/configuration/instantiation/workspace/…）
│   ├── workbench/
│   │   ├── browser/   Workbench、Parts、Layout
│   │   ├── common/    跨层契约与接口
│   │   ├── contrib/   内建功能（files/settings/quickaccess/…）
│   │   └── services/  工作台服务（editor/extensions/statusbar/theme/…）
│   └── code/
│       ├── electron-browser/workbench/gui_main.cpp
│       └── node/cli_main.cpp
├── contrib/           业务扩展源码；默认只编译 examples/hello
├── toolbox/           领域工具箱源码；默认不编译
└── 3rdparty/          vendored 第三方源码
```

## 对位

| VSCode                               | 本仓库                                        |
| ------------------------------------ | --------------------------------------------- |
| `vs/base`                            | `src/minimal/base`                            |
| `vs/platform`                        | `src/minimal/platform`                        |
| `vs/workbench`                       | `src/minimal/workbench`                       |
| `vs/workbench/contrib`               | `src/minimal/workbench/contrib`               |
| `vs/code/electron-browser/workbench` | `src/minimal/code/electron-browser/workbench` |
| `vs/code/node`                       | `src/minimal/code/node`                       |

`src/contrib` 与 `src/toolbox` 是尚未接回工作台的业务扩展源码，不是当前产品层。它们默认跳过构建，接回时按 `docs/develop/workbench-first.md` 的步骤逐个恢复。

## 命名空间（过渡态）

本仓类型的全名是 `nextpilot::plotscope::…`（1395 处声明，2026-12-02 实测）。前缀里的组织名与产品名在跨项目复用时是纯负担，但整体改名回归成本极高（声明 + 全部引用 + `plotscope.data` 等扩展标识），因此先引入**别名入口**：

```cpp
#include "base/common/Namespace.h" // 需链 `ps_foundation`；显式 include，不间接强制
using plotscope::base::IDisposable; // 等价于 nextpilot::plotscope::base::IDisposable
```

规则：

1. 既有声明不改，**不**做 `#define` 宏重写；别名只做类型/命名空间引用。
2. 新代码、对外头注释、跨项目样例统一写 `plotscope::`；本仓内部编译单元可继续用全名，避免无谓改动。
3. 最终迁移：让 `plotscope` 直接承载声明（去掉 `nextpilot::` 前缀与产品名），届时只改 `Namespace.h` 的 alias，调用方写法不变。在此之前，别名头不代表"已经中性别名化"。

`plotscope.data` / `plotscope.script` 等扩展标识是**字符串**契约，与命名空间无关，迁移时单独评估。

## 产物

| 目标 | 路径                                                   |
| ---- | ------------------------------------------------------ |
| GUI  | `build-minimal/src/minimal/code/plotscope-minimal`     |
| CLI  | `build-minimal/src/minimal/code/plotscope-minimal-cli` |
| 测试 | `build-minimal/tests/ps_test_*`                        |

`src/product`、`plotscope-gui`、`plotscope` 旧目标与旧装配层均已删除。
