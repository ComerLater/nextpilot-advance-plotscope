"""setup.winterm：Windows Terminal 挂载目标（fragment + 默认终端）。

它是"挂载目标"而不是工具链组件：不安装任何东西、不参与体检、stage 为空，
只在 mount() 里把自己的入口写进 Windows Terminal 的官方挂载点。
Linux 无对应物，直接不适用（$PROFILE 已覆盖）。
"""

from __future__ import annotations

import json
import os
import re
import shutil
import sys
from pathlib import Path

# tools/ 进 sys.path：脚本方式直跑与 psc 按包名加载都能 import 底座。
if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from runtime import log  # noqa: E402
from runtime.env import PLATFORM, REPO, find_command  # noqa: E402
from runtime.toolchain import ToolBase  # noqa: E402
from runtime.utilities import userconfig  # noqa: E402

#: fragment 里这份 profile 的固定 guid：默认终端靠它指过来，改了就换了一份配置。
GUID = "{3a6f2d4c-9b1e-5c7a-8d2f-0e4b6c8a1d3f}"
PROFILE_NAME = "PlotScope Dev"


def get_settings_paths() -> list[Path]:
    """Windows Terminal 的 settings.json：Store 版与 unpackaged 版都可能存在。

    不能只看 Microsoft\\Windows Terminal 目录是否存在，否则 Store 版会被误判成"未安装"。
    """
    base = Path(os.environ.get("LOCALAPPDATA", ""))
    return [
        p
        for p in (
            base / "Packages" / "Microsoft.WindowsTerminal_8wekyb3d8bbwe" / "LocalState" / "settings.json",
            base / "Microsoft" / "Windows Terminal" / "settings.json",
        )
        if p.is_file()
    ]


def _validate_settings(text: str) -> None:
    """WT settings.json 是 JSONC（带注释），不能 json.loads：
    只检查括号配平与新键在位，够挡住"插错位置把文件写坏"。"""
    if text.count("{") != text.count("}"):
        raise ValueError("花括号不配平")
    if f'"defaultProfile": "{GUID}"' not in text.replace("\n", " "):
        raise ValueError("defaultProfile 未写入")


class WintermMount(ToolBase):
    """Windows Terminal：写 fragment、把默认终端指过来。"""

    name = "winterm"
    visible = False  # 挂载目标不出现在 install / doctor 的组件清单里

    def is_applicable(self) -> bool:
        return PLATFORM.is_windows

    @staticmethod
    def fragment_dir() -> Path | None:
        """fragment 落点；非 Windows 返回 None（没有这个入口）。"""
        if not PLATFORM.is_windows:
            return None
        return Path(os.environ.get("LOCALAPPDATA", "")) / "Microsoft" / "Windows Terminal" / "Fragments" / "PlotScope"

    def mount(self) -> None:
        """挂载点：fragment（不改用户 settings.json）+ 默认终端。"""
        frag = self.write_fragment()
        if frag:
            self.mount_default()

    def write_fragment(self) -> str | None:
        """官方挂载点 Microsoft\\Windows Terminal\\Fragments\\PlotScope；未装 WT 静默降级。

        profile 的 commandline 直接加载 env.ps1，不依赖用户是否启用了 PowerShell profile。
        """
        base = self.fragment_dir()
        if base is None:
            return None
        if not get_settings_paths() and find_command("wt.exe") is None:
            log.info("未检测到 Windows Terminal，跳过 fragment（$PROFILE 已覆盖 WT 标签页）")
            return None
        base.mkdir(parents=True, exist_ok=True)
        frag = base / "fragment.json"
        profile = {
            "guid": GUID,
            "name": PROFILE_NAME,
            "commandline": (
                f'powershell.exe -NoLogo -NoExit -Command ". {userconfig.quote_ps(str(self.root / "env.ps1"))}"'
            ),
            "startingDirectory": str(REPO.root),
        }
        logo = REPO.logo
        if logo.is_file():  # 无图标资源就不写该键，别留 icon:null
            profile["icon"] = str(logo)
        frag.write_text(json.dumps({"profiles": [profile]}, ensure_ascii=False, indent=2), encoding="utf-8")
        log.info(f"Windows Terminal fragment：{frag}")
        return str(frag)

    def mount_default(self) -> None:
        """把 defaultProfile 指到 PlotScope Dev，新开窗口直接进已备好环境的终端。

        只改这一个键，保留用户其它配置；解析失败就跳过，不覆盖整个 settings.json。
        """
        for f in get_settings_paths():
            try:
                text = f.read_text(encoding="utf-8")
            except OSError as e:
                log.info(f"读 {f} 失败（{e}），跳过 WT 默认终端")
                continue
            m = re.search(r'"defaultProfile"\s*:\s*"([^"]+)"', text)
            if m:
                current = m.group(1)
                if current.lower() == GUID.lower():
                    log.info(f"WT 默认终端已是 {PROFILE_NAME}：{f}")
                else:
                    log.info(f"WT 已有默认终端（{current}），保留用户选择；可在设置里手动选 {PROFILE_NAME}")
                continue
            new, n = re.subn(r"\{", '{\n    "defaultProfile": "' + GUID + '",', text, count=1)
            if n != 1:
                log.info(f"{f} 未找到可替换的 defaultProfile，跳过")
                continue
            try:
                userconfig.write(f, new, validate=_validate_settings)
            except (OSError, RuntimeError) as e:
                log.info(f"写 {f} 失败（{e}），跳过 WT 默认终端，可在设置里手动选 {PROFILE_NAME}")
                continue
            log.info(f"WT 新窗口默认进入 {PROFILE_NAME}：{f}")

    def unmount(self) -> None:
        """删掉自己的 fragment 目录；用户 settings.json 里的默认终端选择不动。

        那个键可能已经被用户改成别的 profile，硬改回去等于覆盖用户选择；
        所以只在"仍指向我们"时提示需要手动改，不擅自改写。
        """
        frag = self.fragment_dir()
        if frag is None or not frag.is_dir():
            return
        shutil.rmtree(frag, ignore_errors=True)
        log.info(f"已摘掉 Windows Terminal fragment：{frag}（默认终端若仍指向本 profile，请在设置里改回）")

    def mount_status(self) -> str:
        frag = self.fragment_dir()
        if frag is None:
            return "未检测到 Windows Terminal"
        return f"{frag / 'fragment.json'}：{'已挂' if (frag / 'fragment.json').is_file() else '未挂'}"
