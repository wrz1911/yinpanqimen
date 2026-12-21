#!/usr/bin/env python3
"""运行时字体切换 + 历史字体恢复冒烟。

第一段用 --font-cjk 启动并保存；第二段以默认字体启动，恢复该条目。
断言应用仍存活，且日志出现 live fonts 行和对应字体族。
"""

from __future__ import annotations

import argparse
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
         "--state-dir", str(state_dir), "--quit-after-ms", "20000", *extra],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
    )


def close_process(process: subprocess.Popen[str]) -> str:
    process.terminate()
    try:
        process.wait(timeout=2)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait(timeout=2)
    return process.stderr.read() if process.stderr else ""


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary",
                        default=str(ROOT / "build" / "yinpanqimen"))
    parser.add_argument("--font", default="Noto Serif CJK SC")
    args = parser.parse_args(argv)
    prepare_environment()

    tmpdir = Path(tempfile.mkdtemp(prefix="ypq-font-history-"))
    state_dir = tmpdir / "state"
    socket_path = tmpdir / "agency.sock"

    first = launch(args.binary, state_dir, socket_path,
                   ["--font-cjk", args.font])
    client = None
    try:
        sock = connect_with_retry(str(socket_path), first, 8.0)
        sock.settimeout(2.0)
        client = Client(sock)
        client.call("session.hello",
                    {"protocol": "libliui-agency/0.1", "profile": "agent"})
        wait_for(client, lambda nodes: "ctl.action.save" in nodes,
                 "initial nodes")
        client.act("ctl.action.save")
        wait_for(client, lambda nodes: "ctl.history.save.confirm" in nodes,
                 "save dialog")
        client.act("ctl.history.save.confirm")
        history_dir = state_dir / "history"
        saved = None
        for _ in range(50):
            files = sorted(history_dir.glob("*.json"))
            if files:
                saved = files[0]
                break
            time.sleep(0.1)
        if saved is None:
            print("first app did not save", file=sys.stderr)
            return 1
        client.call("session.close")
    finally:
        if client is not None:
            try:
                client.call("session.close")
            except Exception:
                pass
        close_process(first)

    if socket_path.exists():
        socket_path.unlink()
    second = launch(args.binary, state_dir, socket_path, [])
    client = None
    try:
        sock = connect_with_retry(str(socket_path), second, 8.0)
        sock.settimeout(2.0)
        client = Client(sock)
        client.call("session.hello",
                    {"protocol": "libliui-agency/0.1", "profile": "agent"})
        wait_for(client, lambda nodes: "ctl.action.history" in nodes,
                 "second app nodes")
        client.act("ctl.action.history")
        item_id = saved.stem
        wait_for(client, lambda nodes: f"ctl.history.item.{item_id}" in nodes,
                 "history item")
        client.act(f"ctl.history.item.{item_id}")
        wait_for(client,
                 lambda nodes: "ctl.history.close" not in nodes,
                 "restored history closes")
        time.sleep(0.3)
        if second.poll() is not None:
            print("second app exited during live font switch",
                  file=sys.stderr)
            return 1
        client.call("session.close")
    finally:
        if client is not None:
            try:
                client.call("session.close")
            except Exception:
                pass
        log = close_process(second)

    expected = f"fonts: latin='' cjk='{args.font}'"
    if expected not in log:
        print("log does not show live font switch", file=sys.stderr)
        print(log[-1500:], file=sys.stderr)
        return 1
    print("font history smoke passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
