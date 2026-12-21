"""psc 顶层 CLI 的单测：标准 argparse 子命令 + help 一处生成 + 参数透传保序。

不跑真实命令（handler 会装环境/编译），只测门面层：parser 结构、help 等价、
参数切片、未知命令拒绝。用 unittest.mock 替换 Command.handler 避免副作用。
"""

from __future__ import annotations

import contextlib
import dataclasses
import io
import sys
import unittest
from pathlib import Path
from unittest.mock import patch

TOOLS = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(TOOLS))

from psc import cli, registry  # noqa: E402
from runtime.command import Command  # noqa: E402


class SubcommandParserTest(unittest.TestCase):
    def test_uses_real_subparsers(self):
        # 命令识别走标准 argparse subparsers，不是扁平位置参数。
        sub_actions = [
            a
            for a in cli.build_parser()._actions  # noqa: SLF001 - 单测需探 parser 结构
            if type(a).__name__ == "_SubParsersAction"
        ]
        self.assertEqual(len(sub_actions), 1)
        choices = sub_actions[0].choices
        for name in ("help", "setup", "check", "build", "gen", "pack"):
            self.assertIn(name, choices)
        # 两级：装/卸/体检是 setup 的动词，不再占一级名额（用户敲 `psc setup install`）。
        for verb in ("install", "uninstall", "doctor", "repair", "update"):
            self.assertNotIn(verb, choices)

    def test_help_command_is_registered(self):
        sub_actions = [
            a
            for a in cli.build_parser()._actions  # noqa: SLF001
            if type(a).__name__ == "_SubParsersAction"
        ]
        self.assertIn("help", sub_actions[0].choices)

    def test_unknown_command_rejected(self):
        err = io.StringIO()
        with contextlib.redirect_stderr(err):
            with self.assertRaises(SystemExit) as ctx:
                cli.build_parser().parse_known_args(["bogus"])
        self.assertEqual(ctx.exception.code, 2)
        self.assertIn("invalid choice", err.getvalue())


class HelpIdentityTest(unittest.TestCase):
    def _run_cli(self, argv: list[str]) -> tuple[str, str, int]:
        out, err = io.StringIO(), io.StringIO()
        with (
            patch.dict("os.environ", {"CI": "true"}, clear=True),
            contextlib.redirect_stdout(out),
            contextlib.redirect_stderr(err),
        ):
            rc = cli.main(argv)
        return out.getvalue(), err.getvalue(), rc

    def test_cmd_dash_h_equals_help_cmd(self):
        h1, _, r1 = self._run_cli(["build", "-h"])
        h2, _, r2 = self._run_cli(["help", "build"])
        self.assertEqual(r1, 0)
        self.assertEqual(r2, 0)
        self.assertEqual(h1, h2)

    def test_domain_help_lists_its_verbs(self):
        out, _, rc = self._run_cli(["setup", "-h"])
        self.assertEqual(rc, 0)
        for verb in ("install", "uninstall", "update", "repair", "doctor"):
            self.assertIn(verb, out)
        self.assertNotIn("prepare", out)  # 内部接口，不进 help

    def test_domain_verb_dash_h_equals_help_domain_verb(self):
        # 两级命令与两级 help 必须同一份正文：`psc setup install -h` == `psc help setup install`。
        h1, _, r1 = self._run_cli(["setup", "install", "-h"])
        h2, _, r2 = self._run_cli(["help", "setup", "install"])
        self.assertEqual((r1, r2), (0, 0))
        self.assertEqual(h1, h2)
        self.assertIn("psc setup install", h1)

    def test_legacy_name_prints_migration_hint(self):
        # B 方案：旧名直接切断，但必须告诉用户该敲什么（不能让 argparse 报 invalid choice）。
        # log 直接写自己的流（不经 sys.stderr），这里拦 log.error 看实际说了什么。
        said: list[str] = []
        with (
            patch.dict("os.environ", {"CI": "true"}, clear=True),
            patch.object(cli.log, "error", side_effect=said.append),
        ):
            rc = cli.main(["install", "--root", "/tmp/x"])
        self.assertEqual(rc, 2)
        self.assertTrue(any("psc setup install" in line for line in said), said)

    def test_no_command_prints_help(self):
        out, _, rc = self._run_cli([])
        self.assertEqual(rc, 0)
        self.assertIn("psc", out)
        self.assertIn("一级命令", out)


class PassthroughTest(unittest.TestCase):
    def _run_with_fake(self, name: str, fake, argv: list[str], domain: str = "") -> tuple[dict, int]:
        seen: dict[str, object] = {}

        # 探针类不声明 name —— 不进注册表，只替这个测试收分发到的参数。
        class Probe(Command):
            def run(self, rest: list[str], repo_root: Path) -> int:
                seen["argv"] = rest
                return fake(rest, repo_root)

        table = registry.DOMAIN_COMMANDS[domain] if domain else registry.COMMANDS
        patched = dataclasses.replace(table[name], cls=Probe)
        with (
            patch.dict(table, {name: patched}),
            patch.dict("os.environ", {"CI": "true"}, clear=True),
            contextlib.redirect_stdout(io.StringIO()),
            contextlib.redirect_stderr(io.StringIO()),
        ):
            rc = cli.main(argv)
        return seen, rc

    def test_flags_passthrough_in_order(self):
        # 下游以 - 开头的 flag 必须原样透传、顺序不变（REMAINDER 会截断，故靠 argv 切片）。
        captured, rc = self._run_with_fake(
            "doctor", lambda argv, root: 0, ["setup", "doctor", "--json", "--root", "/tmp/x"], domain="setup"
        )
        self.assertEqual(rc, 0)
        self.assertEqual(captured["argv"], ["--json", "--root", "/tmp/x"])

    def test_domain_default_action_runs_itself(self):
        # 域自己也是命令：`psc setup --skip-install` 分发到编排类，参数原样到达。
        captured, rc = self._run_with_fake("setup", lambda argv, root: 0, ["setup", "--skip-install"])
        self.assertEqual(rc, 0)
        self.assertEqual(captured["argv"], ["--skip-install"])

    def test_passthrough_with_equals_flag(self):
        captured, rc = self._run_with_fake("check", lambda argv, root: 0, ["check", "--stage=push", "--scope=all"])
        self.assertEqual(rc, 0)
        self.assertEqual(captured["argv"], ["--stage=push", "--scope=all"])


if __name__ == "__main__":
    unittest.main()
