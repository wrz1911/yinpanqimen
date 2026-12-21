#!/usr/bin/env python3
"""设置面板 + 运行时字体选择器冒烟。

在 1024x680 打开设置，检查控件仍在窗口内；切换主题、中文字体并保存，
断言历史 JSON 记录 theme_name/font_cjk；再恢复默认字体并验证保存。
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))

from persistence_smoke import Client, connect_with_retry, wait_for  # noqa: E402


def prepare_environment() -> None:
    uid = os.getuid()
    runtime = Path(os.environ.get("XDG_RUNTIME_DIR", f"/run/user/{uid}"))
    if not os.environ.get("XDG_RUNTIME_DIR"):
        os.environ["XDG_RUNTIME_DIR"] = str(runtime)
    if not os.environ.get("WAYLAND_DISPLAY"):
        displays = sorted(d for d in runtime.glob("wayland-*")
                          if not d.name.endswith("-lock"))
        if displays:
            os.environ["WAYLAND_DISPLAY"] = displays[0].name
    if (not os.environ.get("DBUS_SESSION_BUS_ADDRESS") and
            (runtime / "bus").exists()):
        os.environ["DBUS_SESSION_BUS_ADDRESS"] = f"unix:path={runtime / 'bus'}"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary",
                        default=str(ROOT / "build" / "yinpanqimen"))
    args = parser.parse_args(argv)
    prepare_environment()
    tmpdir = Path(tempfile.mkdtemp(prefix="ypq-settings-"))
    state_dir = tmpdir / "state"
    app = subprocess.Popen(
        [args.binary, "--agency", str(tmpdir / "agency.sock"),
         "--state-dir", str(state_dir), "--size", "1024x680",
         "--quit-after-ms", "20000"],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
    )
    client: Client | None = None
    try:
        sock = connect_with_retry(str(tmpdir / "agency.sock"), app, 8.0)
        sock.settimeout(2.0)
        client = Client(sock)
        client.call("session.hello",
                    {"protocol": "libliui-agency/0.1", "profile": "agent"})
        wait_for(client, lambda nodes: "ctl.action.settings" in nodes,
                 "settings button")
        client.act("ctl.action.settings")
        nodes = wait_for(client,
                         lambda nodes: "ctl.settings.close" in nodes,
                         "settings popup")
        for node_id, node in nodes.items():
            if not node_id.startswith("ctl.settings."):
                continue
            x, y, w, h = node["bounds"]
            if x < -1 or y < -1 or x + w > 1025 or y + h > 681:
                raise RuntimeError(
                    f"settings control outside 1024x680: {node_id} {node['bounds']}")

        client.act("ctl.settings.theme")
        client.act("ctl.settings.font.cjk.next")
        time.sleep(0.3)
        client.act("ctl.settings.close")
        wait_for(client, lambda nodes: "ctl.settings.close" not in nodes,
                 "close settings")
        client.act("ctl.action.save")
        wait_for(client, lambda nodes: "ctl.history.save.confirm" in nodes,
                 "save dialog")
        client.act("ctl.history.save.confirm")
        history_dir = state_dir / "history"
        first = None
        for _ in range(50):
            files = sorted(history_dir.glob("*.json"))
            if files:
                first = files[0]
                break
            time.sleep(0.1)
        if first is None:
            raise RuntimeError("settings save did not create history")
        saved = json.loads(first.read_text(encoding="utf-8"))
        if saved.get("theme_name") != "dark":
            raise RuntimeError(f"theme not saved: {saved.get('theme_name')}")
        chosen = saved.get("font_cjk")
        if not chosen:
            raise RuntimeError("font_cjk not saved")

        client.act("ctl.action.settings")
        wait_for(client, lambda nodes: "ctl.settings.close" in nodes,
                 "settings popup again")
        client.act("ctl.settings.reset")
        client.act("ctl.settings.close")
        wait_for(client, lambda nodes: "ctl.settings.close" not in nodes,
                 "close settings again")
        client.act("ctl.action.save")
        wait_for(client, lambda nodes: "ctl.history.save.confirm" in nodes,
                 "save dialog")
        client.act("ctl.history.save.confirm")
        # 同一请求签名（请求 + 心盘 overlay）再次保存会替换旧条目（去重），
        # 所以这里等的是内容更新后的那一条，而不是第二个文件。
        second = None
        for _ in range(50):
            for path in sorted(history_dir.glob("*.json")):
                try:
                    data = json.loads(path.read_text(encoding="utf-8"))
                except ValueError:
                    continue
                if (data.get("theme_name") == "dark" and
                        data.get("font_cjk") == ""):
                    second = path
                    break
            if second is not None:
                break
            time.sleep(0.1)
        if second is None:
            raise RuntimeError("second settings save missing")
        saved2 = json.loads(second.read_text(encoding="utf-8"))
        if saved2.get("font_cjk") != "":
            raise RuntimeError("reset fonts did not save defaults")
        if len(list(history_dir.glob("*.json"))) != 1:
            raise RuntimeError("same signature save should replace old entry")
        if app.poll() is not None:
            raise RuntimeError("app exited during settings smoke")
        client.call("session.close")
        app.terminate()
        try:
            app.wait(timeout=2)
        except subprocess.TimeoutExpired:
            app.kill()
        log = app.stderr.read() if app.stderr else ""
        if "fonts:" not in log:
            raise RuntimeError("no live font switch log:\n" + log[-1500:])
        print("settings smoke passed")
        return 0
    finally:
        if client is not None:
            try:
                client.call("session.close")
            except Exception:
                pass
        if app.poll() is None:
            app.terminate()
            try:
                app.wait(timeout=2)
            except subprocess.TimeoutExpired:
                app.kill()


if __name__ == "__main__":
    raise SystemExit(main())
