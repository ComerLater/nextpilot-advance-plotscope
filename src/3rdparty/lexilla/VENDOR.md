# Lexilla vendoring 说明

上游：<https://www.scintilla.org/Lexilla.html>（HPND，见 `LICENSE`）。

## 基线

- 发布版 **5.6.0**（站点 2026-12-04；上游包 `lexilla560.tgz`，1,142,544 字节，`gzip -t` 通过）。
- Lexilla 版本线独立于 Scintilla：当前 Scintilla 5.6.9 配 Lexilla 5.6.0。

## 纳入范围（裁剪）

- `include/`：`Lexilla.h` / `SciLexer.h` / `LexicalStyles.iface`，原样。
- `lexlib/`：30 个 lexer 公共支撑源码，原样。
- `lexers/`：仅 `LexLua.cxx` / `LexPython.cxx`，原样。
- `LICENSE`：原样。

未纳入：其余 123 个 lexer、`access/` / `src/` / `examples/` / `test/` / `scripts/` / `doc/`。

## 与上游构建的差异

- 上游 `src/Lexilla.cxx` 的 `CreateLexer` 静态枚举并链接全部 lexer；只留两种语言会链接失败，故不编它。
- 改由 contrib 层的小工厂直接 `extern` 声明 `lmLua` / `lmPython`，调 `LexerModule::Create()` 生成 `ILexer5*`，经 `SCI_SETILEXER` 注入编辑器。补丁在使用方代码，不改本目录源码。

## C++ 标准

上游 `src/makefile` 标 `--std=c++20`，但源码实测无 C++20 专有语法（命中处均为注释；`string_view` 属 C++17）。已实测 `lexlib/` + 两个 lexer 在 `g++ -std=c++17` 下 `-fsyntax-only` 全部通过，与本仓 `cxx_std_17` 一致。

## 维护约定

- 源码不接受无登记手改；升级时整目录替换为新发布版，确认 `LexLua.cxx` / `LexPython.cxx` 与 `lexlib/` 依赖不变。
