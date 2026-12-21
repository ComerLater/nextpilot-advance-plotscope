"""setup.profile：shell 启动文件挂载目标（.bashrc / $PROFILE）。

写入的内容与 ``psc setup hook`` 完全一致——都是"进仓库根就现算一次环境"那个钩子，
只是入口不同：``psc setup repair`` 走挂载链自动补齐，``psc setup hook --install``
是显式装。**一个真源**：块正文只由 ``runtime/toolchain/shell_hook.py`` 生成，
这里不再自己拼一份 source env.sh 的旧块（旧块会在写入时就地摘掉）。
"""

from __future__ import annotations

import os
import sys
from pathlib import Path

# tools/ 进 sys.path：脚本方式直跑与 psc 按包名加载都能 import 底座。
if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from runtime import log, proc  # noqa: E402
from runtime.env import PLATFORM, find_command  # noqa: E402
from runtime.toolchain import (
    ToolBase,  # noqa: E402
    shell_hook,  # noqa: E402
)
from runtime.utilities import userconfig  # noqa: E402

#: 受管块的两行边界（与 ``psc setup hook`` 同一块，见 shell_hook.MARK_BEGIN）。
MARK_BEGIN = shell_hook.MARK_BEGIN
MARK_END = shell_hook.MARK_END


def get_powershell_profiles() -> list[Path]:
    """Windows PowerShell 与 pwsh 的 $PROFILE。不能只读进程里的 PROFILE：
    psc 常由 cmd / 入口壳拉起，那里没有 PROFILE 变量。"""
    found: list[Path] = []
    if os.environ.get("PROFILE"):
        found.append(Path(os.environ["PROFILE"]))
    for exe in ("powershell.exe", "pwsh.exe"):
        path = find_command(exe)
        if not path:
            continue
        out = proc.capture_output([path, "-NoProfile", "-Command", "$PROFILE"])
        if out:
            found.append(Path(out))
    if PLATFORM.is_windows and not found:
        # 兜底：Windows PowerShell 5.1 的固定位置（OneDrive 文档目录除外）。
        found.append(Path.home() / "Documents" / "WindowsPowerShell" / "Microsoft.PowerShell_profile.ps1")
    seen: set[str] = set()
    out_list: list[Path] = []
    for f in found:
        key = str(f).lower()
        if key not in seen:
            seen.add(key)
            out_list.append(f)
    return out_list


class ProfileMount(ToolBase):
    """shell 启动文件：Linux 写 .bashrc，Windows 写各 $PROFILE。"""

    name = "profile"
    visible = False

    def build_block(self, posix: bool) -> str:
        """块正文只有一份：``psc setup hook`` 打印的也就是它。"""
        return shell_hook.render("sh" if posix else "ps1")

    def mount(self) -> None:
        """把钩子块写进 shell 启动文件；已存在就地替换，不叠加、不留旧块。"""
        posix = not PLATFORM.is_windows
        targets = [Path.home() / ".bashrc"] if posix else get_powershell_profiles()
        block = self.build_block(posix)
        for f in targets:
            text = shell_hook.read_text(f)
            updated = shell_hook.upsert_block(text, block)
            if updated == text:
                log.info(f"标记块已是最新，跳过：{f}")
                continue
            f.parent.mkdir(parents=True, exist_ok=True)
            userconfig.write(f, updated)
            log.info(f"已写入 {f}")

    def unmount(self) -> None:
        """把标记块摘掉；块外内容原样保留（没挂过也正常返回）。"""
        shell = "ps1" if PLATFORM.is_windows else "sh"
        for path in shell_hook.uninstall(shell):
            log.info(f"已摘掉 {path}")

    def mount_status(self) -> str:
        shell = "ps1" if PLATFORM.is_windows else "sh"
        state = shell_hook.status(shell)
        if not state:
            return "无可写入的启动文件"
        return "、".join(f"{p}：{'已挂' if ok else '未挂'}" for p, ok in state)
