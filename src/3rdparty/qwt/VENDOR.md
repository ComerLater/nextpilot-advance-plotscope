# Qwt 7 vendoring 说明

上游：<https://github.com/czyt1988/QWT>（Gitee 镜像：<https://gitee.com/czyt1988/QWT>）。
许可：Qwt License, Version 1.0（LGPL 附加商业友好例外，见 `COPYING`；3D 模块见 `COPYING-qwtplot3D`）。

## 基线

- 基线版本：`v7.7.1`（2026-12-20 发布，上游 latest stable release）

## 与本仓的差异

- `src/`、`cmake/`、`CMakeLists.txt`、`COPYING`、`COPYING-qwtplot3D` 除下表三条补丁外，与 `v7.7.1` tarball 的 `QWT-7.7.1/` 顶层逐字节一致。
- 裁剪掉的上游顶层项：`examples/`、`playground/`、`tests/`、`bindings/`、`docs/`、`src-amalgamate/`、`designer/`、`classincludes/`、`tools/`、`skills/`、`.github/`、`.gitmodules`、`.clang-format`、`AGENTS.md`、`CLAUDE.md`、`QWEN.md`、`CHANGES*.md`、`README*.MD`、`build.md`、`build.ps1`、`mkdocs.yml`、`requirements-docs.txt`、`xmake.lua` 等示例、绑定、文档与构建辅助产物。
- 构建选项在本仓 `src/CMakeLists.txt` 第三方统一块里关闭示例/playground/测试/绑定、OpenGL canvas 与 3D 模块，当前编 `qwt::core`、`qwt::plot`。`QWT_CONFIG_QWTPLOT_3D` 暂关：`plot3d` 无条件链接 `OpenGL::GLU`，而 CI 未装 `libglu1-mesa-dev`；待迁移 3D 视图时启用并补齐 CI 依赖。

## 本地补丁

| 文件 | 改动 | 出处 |
| ---- | ---- | ---- |
| `src/core/qwt_simd_argminmax_sse42.cpp` | 把 3 处 `_mm_cmp_pd(..., _CMP_LE_OQ / _CMP_LT_OQ / _CMP_GT_OQ)` 换成等价的 SSE2 `_mm_cmple_pd` / `_mm_cmplt_pd` / `_mm_cmpgt_pd` | 本仓 |
| `src/core/qwt_simd_bounds_sse42.cpp` | 同上，5 处 `_mm_cmp_pd` 换成等价 SSE2 比较 intrinsic | 本仓 |
| `src/plot/qwt_simd_point_reduce_sse42.cpp` | 同上，7 处 `_mm_cmp_pd` 换成等价 SSE2 比较 intrinsic | 本仓 |

原因：上游给这三个 SSE4.2 内核只加了 `-msse4.2`，但 GCC 13 把 `_mm_cmp_pd`（`__builtin_ia32_cmppd`）绑到 AVX target，报 `target specific option mismatch`；Clang/MSVC 下 SSE2 比较 intrinsic 同样可用且语义完全一致（有序 quiet 比较，NaN 返回 false）。补丁保住 SSE4.2 路径与 `_mm_blendv_pd` 加速，不引入 AVX 指令依赖。上游修复后升级时删除本表并重跑 `--gen`。

## 基线自检

```bash
tools/ci/check-3rdparty-vendoring.py --lib qwt           # 离线
tools/ci/check-3rdparty-vendoring.py --lib qwt --gen     # 联网取基线 tarball，重算清单
```

## 升级步骤

1. 改本节顶部的基线版本，跑 `--lib qwt --gen` 重算清单。
2. 用上游同版本 tarball 的 `src/`、`cmake/`、`CMakeLists.txt`、`COPYING`、`COPYING-qwtplot3D` 覆盖本目录对应项，保持裁剪清单不变。
3. 回归：`ps_workbench_browser`、绘图相关测试全绿。
