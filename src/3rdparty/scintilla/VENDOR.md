# Scintilla vendoring 说明

上游：<https://www.scintilla.org/>（HPND，见 `LICENSE`）。

## 基线

- 发布版 **5.6.9**（站点 2026-11-02；上游包 `scintilla569.zip`）。
- 来源：官方站 GET 被 CDN 拦截，实际经 SourceForge 镜像节点断点续传取得；与官方 HEAD 的 `content-length=1904549` 一致，前后两段前 64KB 的 MD5 相同，`unzip -t` 全绿。

## 纳入范围（裁剪）

- `include/`：Scintilla 公共头（`Scintilla.h` / `ILexer.h` / `ScintillaMessages.h` 等），原样。
- `src/`：核心 33 个 `.cxx` + 全部 `.h`，原样。
- `qt/ScintillaEditBase/`：`PlatQt` / `ScintillaQt` / `ScintillaEditBase` 及 `.pro`，原样。
- `LICENSE`：原样。

未纳入：上游 `gtk/` / `cocoa/` / `win32/` / `test/` / `doc/` / `scripts/` / `bin/` / `call/`，以及需要 `WidgetGen.py` 生成的 `ScintillaEdit/`（本产品直接用 `ScintillaEditBase` 的 `send()` 消息接口）。

## 本地补丁

本仓约定：vendored 源码逐字节保持上游内容，补丁以旁路文件实现，不改上游源码。

- **QTextCodec 兼容**：Qt6 把 `QTextCodec` 移入可选模块 `Qt6Core5Compat`，本仓未引入。Scintilla Qt 端口仅在非 UTF-8 文档分支用它（本仓文档统一 UTF-8，属死代码）。`compat/QTextCodec` 提供最小同名实现（`QString::fromUtf8` / `toUtf8`），编译时将 `compat/` 置于 include 路径最前，上游源码不改一字。

## C++ 标准

上游 makefile 标 `--std=c++17`（`ScintillaEditBase.pro` 为 `c++1z`）。已实测核心 + Qt 端口全部源码在 `g++ -std=c++17` 下 `-fsyntax-only` 通过。

## 维护约定

- 本目录源码不接受无登记的手改；升级时整目录替换为新发布版，重放 `compat/` 旁路补丁。
- Lexilla 是独立版本线（见 `../lexilla/VENDOR.md`），不随 Scintilla 版本号走。
