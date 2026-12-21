"""``psc setup mount`` 的回归集：一次性接线怎么挂、怎么报现状、怎么撤。

口径（与 ``psc setup hook`` 分开的两件事）：

- ``hook``：每次进目录自动现算（``~/.bashrc`` 里的钩子块）；
- ``mount``：这个终端 / 编辑器 / git 仓库从哪进来（一次性），并且是 ``env.*``
  缓存唯一的写入点——文件消费者（cmd 的 ``call``、PowerShell 的 ``. env.ps1``）只读文件。

所以这里验三件事：受管块写进去不碰用户其它内容、``--list`` 如实报现状、
摘除只删自己的受管块/受管键。
"""

from __future__ import annotations

import json
import os
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

TOOLS = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(TOOLS))

from runtime.env import PLATFORM  # noqa: E402
from runtime.toolchain import shell_hook  # noqa: E402
from runtime.toolchain.manifest import DepsManifest  # noqa: E402


class _MountHome:
    """把 ``Path.home()`` 指到临时目录，避免碰到真实用户的 .bashrc / settings.json。"""

    def __init__(self) -> None:
        self.home = Path(tempfile.mkdtemp(prefix="ps-mount-home-"))

    def __enter__(self) -> Path:
        self._patch = mock.patch.object(Path, "home", staticmethod(lambda: self.home))
        self._patch.start()
        return self.home

    def __exit__(self, *exc: object) -> None:
        self._patch.stop()
        shutil.rmtree(self.home, ignore_errors=True)


def _profile():
    import setup  # noqa: F401 - 导入即把所有组件收进 ToolBase.__subclasses__()
    from setup.profile import ProfileMount

    return ProfileMount


def _vscode():
    import setup  # noqa: F401
    from setup.vscode import VscodeMount

    return VscodeMount


def _profile_name() -> str:
    from setup.vscode import PROFILE_NAME

    return PROFILE_NAME


PROFILE_NAME = _profile_name()


@unittest.skipIf(
    os.name == "nt",
    "Windows 的 $PROFILE 由 powershell.exe 现探测，测试没法把它隔离到临时 HOME；"
    "这条在 POSIX 上验，Windows 侧由真机端到端覆盖",
)
class ProfileMountTest(unittest.TestCase):
    @staticmethod
    def target(home: Path) -> Path:
        return home / ".bashrc"

    def test_mount_writes_hook_block_and_unmount_clears_it(self):
        with _MountHome() as home:
            tool = _profile()(DepsManifest, Path("/tmp/ps-mount-root"))
            tool.mount()
            text = shell_hook.read_text(self.target(home))
            self.assertTrue(shell_hook.has_block(text))
            # 挂的是 hook 的同一块：一次 cd 现算，不是 source 共享文件
            self.assertIn("psc setup env", text)
            self.assertNotIn(shell_hook.LEGACY_BEGIN, text)
            self.assertIn("已挂", tool.mount_status())

            tool.unmount()
            self.assertEqual(shell_hook.read_text(self.target(home)), "")
            self.assertIn("未挂", tool.mount_status())

    def test_mount_keeps_user_content_around_block(self):
        with _MountHome() as home:
            target = self.target(home)
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_text("export MY=1\n", encoding="utf-8")
            tool = _profile()(DepsManifest, Path("/tmp/ps-mount-root"))
            tool.mount()
            tool.unmount()
            self.assertEqual(shell_hook.read_text(target), "export MY=1\n")


@unittest.skipIf(
    os.name == "nt",
    "VSCode 用户设置走 %APPDATA%，同样无法在临时 HOME 里隔离，这条在 POSIX 上验",
)
class VscodeMountTest(unittest.TestCase):
    #: 平台相关的两个受管键：POSIX 走 linux 那对，Windows 走 windows 那对
    PROFILES_KEY = (
        "terminal.integrated.profiles.windows" if PLATFORM.is_windows else "terminal.integrated.profiles.linux"
    )
    DEFAULT_KEY = (
        "terminal.integrated.defaultProfile.windows"
        if PLATFORM.is_windows
        else "terminal.integrated.defaultProfile.linux"
    )

    def settings(self, home: Path) -> Path:
        if PLATFORM.is_windows:
            return home / "AppData" / "Roaming" / "Code" / "User" / "settings.json"
        return home / ".config" / "Code" / "User" / "settings.json"

    def test_mount_registers_profile_and_unmount_removes_only_ours(self):
        with _MountHome() as home:
            f = self.settings(home)
            f.parent.mkdir(parents=True)
            f.write_text(
                json.dumps({"editor.fontSize": 14, "terminal.integrated.profiles.linux": {"bash": {}}}), "utf-8"
            )
            tool = _vscode()(DepsManifest, Path("/tmp/ps-mount-root"))

            tool.mount()
            cur = json.loads(f.read_text(encoding="utf-8"))
            self.assertEqual(cur["editor.fontSize"], 14)  # 用户别的键原样
            self.assertIn("bash", cur[self.PROFILES_KEY])
            self.assertIn(PROFILE_NAME, cur[self.PROFILES_KEY])
            self.assertIn("已挂", tool.mount_status())

            tool.unmount()
            cur = json.loads(f.read_text(encoding="utf-8"))
            self.assertEqual(cur["editor.fontSize"], 14)
            self.assertIn("bash", cur[self.PROFILES_KEY])
            self.assertNotIn(PROFILE_NAME, cur[self.PROFILES_KEY])
            self.assertNotIn(self.DEFAULT_KEY, cur)
            self.assertIn("未挂", tool.mount_status())


class MountTargetsTest(unittest.TestCase):
    """点名挂载：名字错了要明确报错，且挂载目标集合固定（不多不少）。"""

    def test_unknown_name_is_rejected(self):
        import setup  # noqa: F401
        from runtime.toolchain.director import mount_targets
        from runtime.toolchain.manifest import DepsManifest

        root = Path(tempfile.mkdtemp(prefix="ps-mount-root-"))
        try:
            with self.assertRaises(RuntimeError) as ctx:
                mount_targets(DepsManifest, root, ["nope"])
            self.assertIn("不是挂载目标", str(ctx.exception))
        finally:
            shutil.rmtree(root, ignore_errors=True)

    def test_known_targets(self):
        import setup  # noqa: F401
        from runtime.toolchain.director import mount_targets
        from runtime.toolchain.manifest import DepsManifest

        root = Path(tempfile.mkdtemp(prefix="ps-mount-root-"))
        try:
            names = {t.name for t in mount_targets(DepsManifest, root)}
        finally:
            shutil.rmtree(root, ignore_errors=True)
        # git 的挂载点是 core.hooksPath，也走同一个入口
        self.assertEqual(names, {"git", "profile", "vscode", "winterm"})


@unittest.skipIf(os.name == "nt", "git-bash 下 git config 行为不同，这条只在 POSIX 验")
class GitMountStatusTest(unittest.TestCase):
    def test_status_reads_current_hooks_path(self):
        import setup  # noqa: F401
        from setup.git import REPO, GitTool

        status = GitTool(DepsManifest, REPO.root).mount_status()
        self.assertIn("core.hooksPath", status)


if __name__ == "__main__":
    unittest.main()
