"""``psc setup env`` 的回归集：现算可重复、产物干净、落盘与 JSON 两条旁路。

三件事必须成立，否则"进目录自动加载"就是空话：

1. **可重复**：同一个 shell 里 eval 多次，PATH 与 ``*_PATH`` 前缀不叠加
   （靠 ``PS_DEPS_PATH_HEAD`` / ``PS_DEPS_PREPEND_<KEY>`` 记录上次注入再摘掉）；
2. **产物干净**：stdout 只有 shell 代码，``[psc]`` 日志一个字符都不许进来，
   否则 ``eval "$(psc setup env)"`` 会去执行日志行；
3. **不碰磁盘**：缺省只打印；``--render`` 才落盘，``--json`` 只给结构化事实。

跑法：``python3 -m unittest discover -s tools/tests -p 'test_*.py'``
"""

from __future__ import annotations

import contextlib
import io
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

TOOLS = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(TOOLS))

from psc import cli  # noqa: E402
from runtime.toolchain.registry import Registry  # noqa: E402

# 两个组件够覆盖三条投影：PATH 目录、普通变量、前置变量（env_prepend）。
REGISTRY = {
    "schema": 1,
    "tools": {
        "qt": {
            "source": "managed",
            "stage": "build",
            "artifact": "toolchain/qt/6.8.3/gcc_64",
            "path": ["toolchain/qt/6.8.3/gcc_64/bin"],
            "env": {"PS_QT_DIR": "toolchain/qt/6.8.3/gcc_64"},
            "env_prepend": {"CMAKE_PREFIX_PATH": ["toolchain/qt/6.8.3/gcc_64"]},
        },
        "rust": {
            "source": "managed",
            "stage": "build",
            "env": {"RUSTUP_HOME": "toolchain/rust/rustup", "CARGO_HOME": "toolchain/rust/cargo"},
        },
    },
}


class RootFixture(unittest.TestCase):
    """临时环境根：注册表里写绝对路径，测完随临时目录一起消失。"""

    def setUp(self) -> None:
        self.root = Path(tempfile.mkdtemp(prefix="ps-env-"))
        for sub in ("bin", "toolchain/qt/6.8.3/gcc_64/bin", "toolchain/rust/rustup", "toolchain/rust/cargo"):
            (self.root / sub).mkdir(parents=True)
        data = json.loads(json.dumps(REGISTRY))
        for entry in data["tools"].values():
            entry["path"] = [str(self.root / p) for p in entry.get("path") or []]
            entry["env"] = {k: str(self.root / v) for k, v in (entry.get("env") or {}).items()}
            entry["env_prepend"] = {
                k: [str(self.root / v) for v in values] for k, values in (entry.get("env_prepend") or {}).items()
            }
            if "artifact" in entry:
                entry["artifact"] = str(self.root / entry["artifact"])
        (self.root / "registry.json").write_text(json.dumps(data, indent=2), encoding="utf-8")
        self.registry = Registry(self.root)

    def tearDown(self) -> None:
        shutil.rmtree(self.root, ignore_errors=True)

    def run_cli(self, argv: list[str]) -> tuple[str, str, int]:
        out, err = io.StringIO(), io.StringIO()
        with (
            patch.dict(os.environ, {"CI": "true"}, clear=True),
            contextlib.redirect_stdout(out),
            contextlib.redirect_stderr(err),
        ):
            rc = cli.main(argv)
        return out.getvalue(), err.getvalue(), rc


class RenderTest(RootFixture):
    def test_sh_render_has_root_path_and_vars(self):
        text = self.registry.render_env("sh")
        self.assertIn(f'export PS_DEPS_ROOT="{self.root}"', text)
        self.assertIn('export PS_DEPS_PATH_HEAD="$PS_DEPS_ROOT/bin:', text)
        # 根内路径写成 $PS_DEPS_ROOT 引用：整根拷到别处也不用改生成物。
        self.assertIn("export PS_QT_DIR=", text)
        self.assertIn("$PS_DEPS_ROOT/toolchain/qt/6.8.3/gcc_64", text)

    def test_render_carries_the_strip_guard(self):
        # 幂等的前提：注入前先按 marker 把上次那段摘掉。
        text = self.registry.render_env("sh")
        self.assertIn('if [ -n "${PS_DEPS_PATH_HEAD:-}" ]; then', text)
        self.assertIn('if [ -n "${PS_DEPS_PREPEND_CMAKE_PREFIX_PATH:-}" ]; then', text)

    def test_bat_has_no_live_render(self):
        with self.assertRaises(RuntimeError) as ctx:
            self.registry.render_env("bat")
        self.assertIn("--render", str(ctx.exception))

    def test_render_files_use_the_guard(self):
        # source 用的落盘版带"已加载"守卫，与现算版刻意不同。
        self.assertIn('if [ -z "${PS_DEPS_ENV_LOADED:-}" ]; then', self.registry.render_env_sh())


class CliTest(RootFixture):
    def test_stdout_is_only_shell_code(self):
        out, _err, rc = self.run_cli(["setup", "env", "--root", str(self.root)])
        self.assertEqual(rc, 0)
        # 一个 [psc] 都不许混进产物，否则 eval 会去执行日志行。
        self.assertNotIn("[psc]", out)
        self.assertTrue(out.startswith("#"), out[:40])
        # 缺省方言按平台：POSIX 是 sh 的 export，Windows 是 PowerShell 的 $env:。
        expected = "$env:PS_DEPS_ROOT" if sys.platform.startswith("win") else "export PS_DEPS_ROOT="
        self.assertIn(expected, out)

    def test_default_does_not_touch_disk(self):
        env_file = self.root / "env.sh"
        self.assertFalse(env_file.exists())
        self.run_cli(["setup", "env", "--root", str(self.root)])
        self.assertFalse(env_file.exists(), "缺省只打印，不许偷偷落盘")

    def test_render_writes_files(self):
        _out, _err, rc = self.run_cli(["setup", "env", "--root", str(self.root), "--render"])
        self.assertEqual(rc, 0)
        self.assertTrue((self.root / "env.sh").is_file())
        self.assertIn("PS_DEPS_ROOT", (self.root / "env.sh").read_text(encoding="utf-8"))

    def test_json_is_structured_facts(self):
        out, _err, rc = self.run_cli(["setup", "env", "--root", str(self.root), "--json"])
        self.assertEqual(rc, 0)
        data = json.loads(out)
        self.assertEqual(data["ps_deps_root"], str(self.root))
        self.assertEqual(Path(data["path_head"][0]), self.root / "bin")
        self.assertIn("PS_QT_DIR", data["env"])
        self.assertIn("CMAKE_PREFIX_PATH", data["env_prepend"])


class IdempotenceTest(RootFixture):
    """真的把输出喂给 shell 跑三遍：这是"可以重复 eval"的唯一有说服力的验证。"""

    def _eval_three_times(self, shell: str) -> str:
        code = self.registry.render_env("sh")
        script = 'eval "$PS_ENV_CODE"\n' * 3 + 'echo "CMAKE=$CMAKE_PREFIX_PATH"\necho "PATH=$PATH"\n'
        proc = subprocess.run(  # noqa: S603 - 固定参数，无用户输入
            [shell, "-c", script],
            env={**os.environ, "PS_ENV_CODE": code},
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            check=False,
        )
        self.assertEqual(proc.returncode, 0, proc.stderr)
        return proc.stdout

    def test_repeated_eval_does_not_stack(self):
        if sys.platform.startswith("win"):
            self.skipTest("sh 现算只在 POSIX 上有意义：Windows 用 ps1，且 git-bash 会吃掉路径里的反斜杠")
        for shell in ("bash", "dash"):
            if shutil.which(shell) is None:
                continue
            with self.subTest(shell=shell):
                out = self._eval_three_times(shell)
                qt = f"{self.root}/toolchain/qt/6.8.3/gcc_64"
                self.assertIn(f"CMAKE={qt}", out)
                self.assertEqual(out.count(f"CMAKE={qt}:{qt}"), 0)
                self.assertEqual(out.count(f"{self.root}/bin"), 1)


if __name__ == "__main__":
    unittest.main()
