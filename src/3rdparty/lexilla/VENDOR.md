# Lexilla vendoring 说明

上游：<https://www.scintilla.org/Lexilla.html>（HPND，见 `LICENSE`）。

## 基线

- 基线版本：`5.6.0`（站点 2026-12-04；上游包 `lexilla560.tgz`，1,142,544 字节，`gzip -t` 通过）。
- Lexilla 版本线独立于 Scintilla：当前 Scintilla 5.6.9 配 Lexilla 5.6.0。

## 纳入范围（裁剪）

- `include/`：`Lexilla.h` / `SciLexer.h` / `LexicalStyles.iface`，原样。
- `lexlib/`：30 个 lexer 公共支撑源码，原样。
- `lexers/`：仅 `LexLua.cxx` / `LexPython.cxx`，与上游逐字节一致。

未纳入：其余 123 个 lexer、`access/` / `src/` / `examples/` / `test/` / `scripts/` / `doc/`。

## 本地文件（上游没有，清单记为 local）

- `CMakeLists.txt`：嵌入本仓构建的版本（CMake 静态库，只编 lexlib + 两个 lexer）。
- `LICENSE`：上游根名为 `License.txt`，本仓统一改名 `LICENSE`（内容逐字节一致，见文首）。
- `VENDOR.md`、`vendor.sha256`：本说明与校验清单。

## 与上游构建的差异

- 上游 `src/Lexilla.cxx` 的 `CreateLexer` 静态枚举并链接全部 lexer；只留两种语言会链接失败，故不编它。
- 改由 contrib 层的小工厂直接 `extern` 声明 `lmLua` / `lmPython`，调 `LexerModule::Create()` 生成 `ILexer5*`，经 `SCI_SETILEXER` 注入编辑器。补丁在使用方代码，不改本目录源码。

## C++ 标准

上游 `src/makefile` 标 `--std=c++20`，但源码实测无 C++20 专有语法（命中处均为注释；`string_view` 属 C++17）。已实测 `lexlib/` + 两个 lexer 在 `g++ -std=c++17` 下 `-fsyntax-only` 全部通过，与本仓 `cxx_std_17` 一致。

## 基线自检

清单 `vendor.sha256` 由 `--gen` 生成，勿手改：

```bash
tools/ci/check-vendoring.py --lib lexilla           # 离线，只算本地哈希
tools/ci/check-vendoring.py --lib lexilla --gen     # 取 5.6.0 发行包，重算清单
```

失败条件：与基线不同且未登记、新增文件未登记、补丁被上游内容覆盖、清单与本文基线不一致。校验在 `tools/ci/preflightcheck.py` 的 vendoring 段与 CI 的 `vendoring` workflow（matrix 含 lexilla）两处跑。

## 升级步骤

1. 改本文基线版本号，用新发行包的 `include/` / `lexlib/` / `lexers/LexLua.cxx` / `lexers/LexPython.cxx` 覆盖同名文件。
2. 确认 `LexLua.cxx` / `LexPython.cxx` 与 `lexlib/` 依赖不变。
3. 跑 `--lib lexilla --gen` 重算清单，连跑两次确认幂等。
4. 同步 `CMakeLists.txt` / `THIRD_PARTY_NOTICES.md` 的版本号，编译与回归全绿后再提交。
5. 升级单独开卡，不与功能改动混在一个 PR。
