#!/usr/bin/env python3
"""跨启动恢复 last.json 冒烟。

启动一：改变盘型、选中宫、主题、中文字体，正常退出后写 last.json；
启动二：不带状态参数，断言盘型/选中宫恢复，再保存一份历史核对主题/字体；
启动三：显式 --pan/--time 时跳过自动恢复。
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


def launch(binary: str, state_dir: Path, socket_path: Path,
           extra: list[str]) -> subprocess.Popen[str]:
    return subprocess.Popen(
        [binary, "--agency", str(socket_path),
         "--state-dir", str(state_dir), *extra],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
    )


def connect(process: subprocess.Popen[str],
            socket_path: Path) -> tuple[Client, object]:
    sock = connect_with_retry(str(socket_path), process, 8.0)
    sock.settimeout(2.0)
    client = Client(sock)
    client.call("session.hello",
                {"protocol": "libliui-agency/0.1", "profile": "agent"})
    return client, sock


def stop(process: subprocess.Popen[str], timeout: float = 9.0) -> None:
    try:
        process.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        process.terminate()
        try:
            process.wait(timeout=2)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=2)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary",
                        default=str(ROOT / "build" / "yinpanqimen"))
    args = parser.parse_args(argv)
    prepare_environment()

    tmpdir = Path(tempfile.mkdtemp(prefix="ypq-last-state-"))
    state_dir = tmpdir / "state"
    socket1 = tmpdir / "a.sock"

    export_dir = tmpdir / "exports"
    app1 = launch(args.binary, state_dir, socket1,
                  ["--export-dir", str(export_dir),
                   "--quit-after-ms", "6000"])
    client1 = None
    try:
        client1, sock = connect(app1, socket1)
        wait_for(client1, lambda n: "nav.pan.ke" in n, "initial nodes")
        client1.act("nav.pan.ke")
        wait_for(client1,
                 lambda n: n.get("nav.pan.ke", {}).get("state", {}).get(
                     "selected") is True, "select ke")
        client1.act("board.palace.4")
        wait_for(client1,
                 lambda n: n.get("board.palace.4", {}).get("state", {}).get(
                     "selected") is True, "select palace")
        client1.act("ctl.action.settings")
        wait_for(client1, lambda n: "ctl.settings.close" in n,
                 "settings popup")
        client1.act("ctl.settings.theme")
        client1.act("ctl.settings.font.cjk.next")
        time.sleep(0.4)
        client1.act("ctl.settings.close")
        wait_for(client1, lambda n: "ctl.settings.close" not in n,
                 "close settings")
        client1.call("session.close")
        sock.close()
        stop(app1)
    finally:
        if client1 is not None:
            try:
                client1.call("session.close")
            except Exception:
                pass
        if app1.poll() is None:
            stop(app1)
    last_path = state_dir / "last.json"
    if not last_path.exists():
        raise RuntimeError("last state was not written on exit")
    saved = json.loads(last_path.read_text(encoding="utf-8"))
    if (saved.get("selected_palace") != 4 or
            saved.get("request", {}).get("pan_type") != 2 or
            saved.get("theme_name") != "dark" or
            saved.get("export_dir") != str(export_dir) or
            not saved.get("font_cjk")):
        raise RuntimeError(f"last state lacks changed fields: {saved}")

    # 第二次启动：默认应恢复 last.json。
    if socket1.exists():
        socket1.unlink()
    socket2 = tmpdir / "b.sock"
    app2 = launch(args.binary, state_dir, socket2, ["--quit-after-ms", "6000"])
    client2 = None
    try:
        client2, sock = connect(app2, socket2)
        wait_for(
            client2,
            lambda n: n.get("nav.pan.ke", {}).get("state", {}).get(
                "selected") is True and
            n.get("board.palace.4", {}).get("state", {}).get(
                "selected") is True,
            "restored pan/palace",
        )
        client2.act("ctl.action.save")
        wait_for(client2, lambda nodes: "ctl.history.save.confirm" in nodes,
                 "save dialog")
        client2.act("ctl.history.save.confirm")
        history_dir = state_dir / "history"
        history_file = None
        for _ in range(50):
            files = sorted(history_dir.glob("*.json"))
            if files:
                history_file = files[0]
                break
            time.sleep(0.1)
        if history_file is None:
            raise RuntimeError("history save after restore failed")
        history_snapshot = json.loads(history_file.read_text(encoding="utf-8"))
        if (history_snapshot.get("theme_name") != "dark" or
                not history_snapshot.get("font_cjk") or
                history_snapshot.get("selected_palace") != 4):
            raise RuntimeError(
                f"restored preferences missing: {history_snapshot}")
        client2.call("session.close")
        sock.close()
        stop(app2)
    finally:
        if client2 is not None:
            try:
                client2.call("session.close")
            except Exception:
                pass
        if app2.poll() is None:
            stop(app2)
    restored = json.loads(last_path.read_text(encoding="utf-8"))
    if restored.get("export_dir") != str(export_dir):
        raise RuntimeError("export_dir setting was not restored")

    # 显式状态参数会跳过自动恢复。
    socket3 = tmpdir / "c.sock"
    app3 = launch(args.binary, state_dir, socket3,
                  ["--pan", "1", "--time", "2026-01-02 03:04",
                   "--quit-after-ms", "4000"])
    client3 = None
    try:
        client3, sock = connect(app3, socket3)
        wait_for(client3,
                 lambda n: n.get("nav.pan.shi", {}).get("state", {}).get(
                     "selected") is True,
                 "explicit CLI state wins")
        client3.call("session.close")
        sock.close()
        stop(app3)
    finally:
        if client3 is not None:
            try:
                client3.call("session.close")
            except Exception:
                pass
        if app3.poll() is None:
            stop(app3)

    print("last state smoke passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
