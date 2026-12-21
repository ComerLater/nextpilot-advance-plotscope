"""目录自动激活：进仓库根就把环境现算一遍，不靠手动 source。

**为什么不是 ``source env.sh``**：一个 ``~/.ps-deps/env.sh`` 全机只有一份，多版本
checkout 会互相覆盖；而且"记得 source"这件事本身就不该由人承担。这里改成在 shell
启动时装一个小钩子：每次提示符出现前看一眼目录变了没，变了且当前目录是仓库根，
就 ``eval "$(psc setup env)"`` 一次——环境永远跟着目录走。

三条硬约束：

- **块外一个字不动**：只在 ``# >>> psc setup hook >>>`` 与 ``# <<< ... <<<`` 之间
  动刀，用户自己的 rc 内容不碰；重复安装就地替换同一块，不叠加。
- **不阻塞提示符**：目录没变直接返回；不是仓库根直接返回；没有 psc 直接返回。
- **换代要清干净**：老版本写的是 ``# >>> ps-setup env >>>``（直接 source 共享文件），
  两者同时存在会重复注入，安装时把旧块一并摘掉。

``psc setup hook`` 只负责这一件事：打印 / 安装 / 卸载 / 查看。写终端与编辑器的
其它配置不在这里（那是 ``psc setup mount``）。
"""

from __future__ import annotations

import os
import sys
from pathlib import Path

# tools/ 进 sys.path：脚本方式直跑与 psc 按包名加载都能 import 底座。
if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from runtime.utilities import userconfig  # noqa: E402

#: 本块的边界。改这两个字符串等于换一代，安装时会把旧块删掉再写。
MARK_BEGIN = "# >>> psc setup hook >>>"
MARK_END = "# <<< psc setup hook <<<"

#: 上一代（直接 source 共享 env 文件）的边界：安装时顺手摘掉，避免重复注入。
LEGACY_BEGIN = "# >>> ps-setup env >>>"
LEGACY_END = "# <<< ps-setup env <<<"

#: 仓库根的标记文件：有它才认为"进了仓库"，其余目录一律不动环境。
REPO_MARKER = Path("tools") / "psc"


def render_sh() -> str:
    """POSIX 钩子：bash 走 PROMPT_COMMAND，zsh 走 precmd。"""
    return f"""{MARK_BEGIN}
# 进仓库根就现算一次环境；环境跟着目录走，不依赖任何全机共享文件。
__ps_hook_dir=""
__ps_hook() {{
  [ "$PWD" = "$__ps_hook_dir" ] && return
  __ps_hook_dir="$PWD"
  [ -f "$PWD/{REPO_MARKER.as_posix()}/psc" ] || return
  command -v psc >/dev/null 2>&1 || return
  eval "$(psc setup env 2>/dev/null)" || true
}}
if [ -n "${{ZSH_VERSION:-}}" ]; then
  autoload -Uz add-zsh-hook 2>/dev/null && add-zsh-hook precmd __ps_hook
else
  case "${{PROMPT_COMMAND:-}}" in
    *__ps_hook*) ;;
    *) PROMPT_COMMAND="__ps_hook${{PROMPT_COMMAND:+;$PROMPT_COMMAND}}" ;;
  esac
fi
{MARK_END}
"""


def render_ps1() -> str:
    """PowerShell 钩子：包一层 prompt，目录变了先现算再交给原 prompt。"""
    return f"""{MARK_BEGIN}
$global:__psHookDir = $null
if (-not $global:__psHookPrompt) {{ $global:__psHookPrompt = $function:prompt }}
function global:prompt {{
  if ($PWD.Path -ne $global:__psHookDir) {{
    $global:__psHookDir = $PWD.Path
    $marker = Join-Path $PWD.Path '{REPO_MARKER.as_posix()}/psc.ps1'
    if ((Test-Path $marker) -and (Get-Command psc -ErrorAction SilentlyContinue)) {{
      $code = & psc setup env --shell ps1 2>$null
      if ($code) {{ . ([scriptblock]::Create(($code -join "`n"))) }}
    }}
  }}
  if ($global:__psHookPrompt) {{ & $global:__psHookPrompt }} else {{ "PS $($PWD.Path)> " }}
}}
{MARK_END}
"""


def render(shell: str) -> str:
    """按方言给钩子正文；Windows 只有 ps1 一条路（cmd 没有提示符钩子）。"""
    if shell == "sh":
        return render_sh()
    if shell == "ps1":
        return render_ps1()
    raise RuntimeError(f"--shell {shell} 没有钩子姿势；cmd 请用 init 文件或直接跑 psc setup env")


def target_files(shell: str, home: Path | None = None) -> list[Path]:
    """钩子该装到哪些启动文件：sh 覆盖 bash 与 zsh，ps1 覆盖各 $PROFILE。"""
    home = home or Path.home()
    if shell == "sh":
        files = [home / ".bashrc"]
        zshrc = home / ".zshrc"
        if zshrc.is_file() or os.environ.get("SHELL", "").endswith("zsh"):
            files.append(zshrc)
        return files
    if shell == "ps1":
        # psc 常由 cmd / 入口壳拉起，那里没有 $PROFILE 变量，所以按固定位置 + 已存在的文件猜。
        candidates = [
            home / "Documents" / "PowerShell" / "Microsoft.PowerShell_profile.ps1",
            home / "Documents" / "WindowsPowerShell" / "Microsoft.PowerShell_profile.ps1",
        ]
        found = [path for path in candidates if path.is_file()]
        if found:
            return found
        return [candidates[0]]
    raise RuntimeError(f"--shell {shell} 没有钩子姿势")


def strip_block(text: str, begin: str = MARK_BEGIN, end: str = MARK_END) -> str:
    """摘掉标记块（含边界行）。块不存在时原文返回，不猜、不半删。"""
    out: list[str] = []
    inside = False
    for line in text.splitlines(keepends=True):
        if not inside and line.strip() == begin:
            inside = True
            continue
        if inside:
            if line.strip() == end:
                inside = False
            continue
        out.append(line)
    return "".join(out)


def upsert_block(text: str, block: str) -> str:
    """就地替换本块；同时摘掉上一代块。块外内容原样保留。"""
    text = strip_block(text)
    text = strip_block(text, LEGACY_BEGIN, LEGACY_END)
    if text and not text.endswith("\n"):
        text += "\n"
    return text + block


def has_block(text: str) -> bool:
    return MARK_BEGIN in text


def read_text(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="ignore") if path.is_file() else ""


def install(shell: str, home: Path | None = None) -> list[Path]:
    """把钩子写进启动文件，返回真正动过的文件。"""
    block = render(shell)
    touched: list[Path] = []
    for path in target_files(shell, home):
        text = read_text(path)
        updated = upsert_block(text, block)
        if updated != text:
            path.parent.mkdir(parents=True, exist_ok=True)
            userconfig.write(path, updated)
            touched.append(path)
    return touched


def uninstall(shell: str, home: Path | None = None) -> list[Path]:
    """把钩子从启动文件里摘掉，返回真正动过的文件。"""
    touched: list[Path] = []
    for path in target_files(shell, home):
        text = read_text(path)
        if not has_block(text):
            continue
        updated = strip_block(text)
        userconfig.write(path, updated)
        touched.append(path)
    return touched


def status(shell: str, home: Path | None = None) -> list[tuple[Path, bool]]:
    """每个启动文件装了没有：报告用，不改磁盘。"""
    return [(path, has_block(read_text(path))) for path in target_files(shell, home)]
