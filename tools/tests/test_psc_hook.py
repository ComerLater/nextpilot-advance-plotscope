"""``psc setup hook`` 的回归集：目录自动激活的标记块怎么进、怎么换代、怎么摘。

三件事必须成立：

1. **块外一个字不动**：只动 ``# >>> psc setup hook >>>`` 与 ``# <<< ... <<<`` 之间；
2. **可重复安装**：同一块就地替换，不叠加；上一代（``ps-setup env`` 直接 source）
   的块在写入时一并摘掉，否则启动会注入两遍；
3. **钩子本身不贵**：目录没变、不是仓库根、没有 psc，三个条件任一不满足就直接返回。

跑法：``python3 -m unittest discover -s tools/tests -p 'test_*.py'``
"""

from __future__ import annotations

import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(TOOLS))

from runtime.toolchain import shell_hook  # noqa: E402


class BlockTest(unittest.TestCase):
    def test_upsert_keeps_surrounding_content(self):
        text = "export FOO=1\n"
        out = shell_hook.upsert_block(text, shell_hook.render_sh())
        self.assertIn("export FOO=1", out)
        self.assertTrue(shell_hook.has_block(out))

    def test_upsert_twice_does_not_stack(self):
        once = shell_hook.upsert_block("", shell_hook.render_sh())
        twice = shell_hook.upsert_block(once, shell_hook.render_sh())
        self.assertEqual(twice.count(shell_hook.MARK_BEGIN), 1)
        self.assertEqual(once, twice)

    def test_legacy_block_is_removed(self):
        # 上一代块直接 source 全机共享的 env.sh；两者并存会注入两遍。
        legacy = (
            f"{shell_hook.LEGACY_BEGIN}\n[ -f ~/.ps-deps/env.sh ] && . ~/.ps-deps/env.sh\n{shell_hook.LEGACY_END}\n"
        )
        out = shell_hook.upsert_block("keep\n" + legacy, shell_hook.render_sh())
        self.assertNotIn(shell_hook.LEGACY_BEGIN, out)
        self.assertIn("keep", out)
        self.assertIn(shell_hook.MARK_BEGIN, out)

    def test_strip_only_touches_the_block(self):
        text = shell_hook.upsert_block("a\n", shell_hook.render_sh()) + "b\n"
        self.assertEqual(shell_hook.strip_block(text), "a\nb\n")

    def test_strip_without_block_is_identity(self):
        text = "no block here\n"
        self.assertEqual(shell_hook.strip_block(text), text)


class InstallTest(unittest.TestCase):
    def setUp(self) -> None:
        self.home = Path(tempfile.mkdtemp(prefix="ps-hook-home-"))

    def tearDown(self) -> None:
        shutil.rmtree(self.home, ignore_errors=True)

    def test_install_uninstall_roundtrip(self):
        touched = shell_hook.install("sh", self.home)
        self.assertTrue(touched, "一个启动文件都没写")
        bashrc = self.home / ".bashrc"
        self.assertTrue(shell_hook.has_block(shell_hook.read_text(bashrc)))

        removed = shell_hook.uninstall("sh", self.home)
        self.assertIn(bashrc, removed)
        self.assertFalse(shell_hook.has_block(shell_hook.read_text(bashrc)))

    def test_status_reports_without_writing(self):
        shell_hook.install("sh", self.home)
        state = shell_hook.status("sh", self.home)
        self.assertTrue(any(installed for _, installed in state))
        before = shell_hook.read_text(self.home / ".bashrc")
        shell_hook.status("sh", self.home)
        self.assertEqual(before, shell_hook.read_text(self.home / ".bashrc"))

    def test_zsh_user_gets_zshrc(self):
        (self.home / ".zshrc").write_text("", encoding="utf-8")
        names = {p.name for p in shell_hook.target_files("sh", self.home)}
        self.assertEqual(names, {".bashrc", ".zshrc"})


class HookBodyTest(unittest.TestCase):
    @unittest.skipIf(
        os.name == "nt",
        "git-bash 的 bash/dash 对 stdin 脚本（UTF-8 注释 + CRLF）行为不可靠；语法由 ubuntu job 承担",
    )
    def test_sh_hook_is_valid_syntax(self):
        body = shell_hook.render_sh()
        for shell in ("bash", "dash"):
            if shutil.which(shell) is None:
                continue
            with self.subTest(shell=shell):
                proc = subprocess.run(  # noqa: S603 - 固定参数
                    [shell, "-n"],
                    input=body,
                    text=True,
                    encoding="utf-8",  # 钩子正文带中文注释，不能靠 Windows 的 cp1252
                    capture_output=True,
                    check=False,
                )
                self.assertEqual(proc.returncode, 0, proc.stderr)

    @unittest.skipIf(os.name == "nt", "git-bash 里 cd 到盘符路径不可靠，这条只在 POSIX 验")
    def test_sh_hook_is_cheap_on_non_repo_dir(self):
        # 非仓库目录：不调用 psc、不改环境（这是"不拖慢提示符"的底线）。
        body = shell_hook.render_sh()
        script = body + '\ncd "$TMPDIR_X"; __ps_hook; echo "ROOT=${PS_DEPS_ROOT:-none}"\n'
        tmp = tempfile.mkdtemp(prefix="ps-hook-cwd-")
        # 外层 shell 可能已经把 PS_DEPS_ROOT 导出来了，这里要一个干净的起步状态。
        clean = {k: v for k, v in os.environ.items() if not k.startswith("PS_DEPS_")}
        try:
            proc = subprocess.run(  # noqa: S603 - 固定参数
                ["bash", "-c", script],
                env={**clean, "TMPDIR_X": tmp, "PATH": "/usr/bin:/bin"},
                text=True,
                encoding="utf-8",
                capture_output=True,
                check=False,
            )
        finally:
            shutil.rmtree(tmp, ignore_errors=True)
        self.assertEqual(proc.returncode, 0, proc.stderr)
        self.assertIn("ROOT=none", proc.stdout)

    def test_ps1_hook_wraps_original_prompt(self):
        body = shell_hook.render_ps1()
        # 包一层 prompt 必须留住原 prompt，否则用户的提示符就没了。
        self.assertIn("$function:prompt", body)
        self.assertIn("psc setup env --shell ps1", body)


if __name__ == "__main__":
    unittest.main()
