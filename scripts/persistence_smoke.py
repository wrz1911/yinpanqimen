#!/usr/bin/env python3
"""本地存盘 / 历史 / 恢复 / 导出冒烟。

通过真实 LAP socket 操作：
1. 切到刻盘并保存第一条；
2. 切回时盘并保存第二条；
3. 打开历史、恢复刻盘条目；
4. 再次打开历史、删除时盘条目；
5. 触发导出并断言 PNG 落盘。

用临时 --state-dir，不碰用户真实状态目录。
"""

from __future__ import annotations

import argparse
import json
import os
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class Client:
    def __init__(self, sock: socket.socket) -> None:
        self.sock = sock
        self.stream = sock.makefile("r", encoding="utf-8", newline="\n")
        self.next_id = 1

    def call(self, method: str, params: dict | None = None) -> dict:
        request_id = self.next_id
        self.next_id += 1
        request = {"jsonrpc": "2.0", "id": request_id, "method": method}
        if params is not None:
            request["params"] = params
        self.sock.sendall(
            (json.dumps(request, ensure_ascii=False) + "\n").encode("utf-8")
        )
        while True:
            line = self.stream.readline()
            if not line:
                raise RuntimeError("LAP socket closed")
            message = json.loads(line)
            if message.get("id") != request_id:
                continue
            if "error" in message:
                raise RuntimeError(str(message["error"]))
            return message.get("result", {})

    def snapshot(self) -> dict[str, dict]:
        result = self.call("observe.snapshot")
        return {node["id"]: node for node in result.get("nodes", [])}

    def act(self, node: str) -> None:
        self.call("act", {"node": node, "action": "invoke", "args": {}})


def wait_for(client: Client, predicate, what: str, timeout: float = 8.0):
    deadline = time.monotonic() + timeout
    last: dict[str, dict] = {}
    while time.monotonic() < deadline:
        last = client.snapshot()
        if predicate(last):
            return last
        time.sleep(0.1)
    raise RuntimeError(f"timeout waiting for {what}; have {len(last)} nodes")


def connect_with_retry(path: str, process: subprocess.Popen[str],
                       timeout: float) -> socket.socket:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        try:
            sock.connect(path)
            return sock
        except OSError:
            sock.close()
            if process.poll() is not None:
                break
            time.sleep(0.1)
    raise RuntimeError("LAP socket did not open")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary",
                        default=str(ROOT / "build" / "yinpanqimen"))
    args = parser.parse_args(argv)

    uid = os.getuid()
    runtime = Path(os.environ.get("XDG_RUNTIME_DIR", f"/run/user/{uid}"))
    env = os.environ.copy()
    if not env.get("XDG_RUNTIME_DIR"):
        env["XDG_RUNTIME_DIR"] = str(runtime)
    if not env.get("WAYLAND_DISPLAY"):
        displays = sorted(d for d in runtime.glob("wayland-*")
                          if not d.name.endswith("-lock"))
        if displays:
            env["WAYLAND_DISPLAY"] = displays[0].name
    if not env.get("DBUS_SESSION_BUS_ADDRESS"):
        bus = runtime / "bus"
        if bus.exists():
            env["DBUS_SESSION_BUS_ADDRESS"] = f"unix:path={bus}"
    for key in ("XDG_RUNTIME_DIR", "WAYLAND_DISPLAY",
                "DBUS_SESSION_BUS_ADDRESS"):
        if env.get(key):
            os.environ[key] = env[key]

    tmpdir = Path(tempfile.mkdtemp(prefix="ypq-persist-"))
    socket_path = tmpdir / "agency.sock"
    state_dir = tmpdir / "state"
    export_dir = tmpdir / "exports-custom"
    process = subprocess.Popen(
        [args.binary, "--agency", str(socket_path),
         "--state-dir", str(state_dir),
         "--export-dir", str(export_dir),
         "--quit-after-ms", "20000"],
        env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
    )
    client: Client | None = None
    try:
        sock = connect_with_retry(str(socket_path), process, 8.0)
        sock.settimeout(2.0)
        client = Client(sock)
        client.call(
            "session.hello",
            {"protocol": "libliui-agency/0.1", "profile": "agent"},
        )
        wait_for(client,
                 lambda nodes: "nav.pan.ke" in nodes and
                 "ctl.action.save" in nodes,
                 "initial nodes")

        client.act("nav.pan.ke")
        wait_for(client,
                 lambda nodes: nodes.get("nav.pan.ke", {}).get(
                     "state", {}).get("selected") is True,
                 "select ke")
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
            print("first save did not create a history file",
                  file=sys.stderr)
            return 1
        id_a = first.stem
        snapshot_a = json.loads(first.read_text(encoding="utf-8"))
        if (snapshot_a.get("version") != 1 or
                not snapshot_a.get("theme_text") or
                snapshot_a.get("request", {}).get("pan_type") != 2):
            print("first snapshot lacks expected fields", file=sys.stderr)
            return 1

        client.act("nav.pan.shi")
        wait_for(client,
                 lambda nodes: nodes.get("nav.pan.shi", {}).get(
                     "state", {}).get("selected") is True,
                 "select shi")
        client.act("ctl.action.save")
        wait_for(client, lambda nodes: "ctl.history.save.confirm" in nodes,
                 "save dialog")
        client.act("ctl.history.save.confirm")
        second = None
        for _ in range(50):
            files = sorted(history_dir.glob("*.json"))
            if len(files) >= 2:
                second = next(path for path in files if path.stem != id_a)
                break
            time.sleep(0.1)
        if second is None:
            print("second save did not create a history file",
                  file=sys.stderr)
            return 1
        id_b = second.stem

        client.act("ctl.action.history")
        nodes = wait_for(
            client,
            lambda nodes: f"ctl.history.item.{id_a}" in nodes and
            f"ctl.history.item.{id_b}" in nodes,
            "history popup",
        )
        client.act(f"ctl.history.item.{id_a}")
        wait_for(
            client,
            lambda nodes: nodes.get("nav.pan.ke", {}).get(
                "state", {}).get("selected") is True and
            "ctl.history.close" not in nodes,
            "restore ke",
        )

        client.act("ctl.action.history")
        wait_for(client,
                 lambda nodes: f"ctl.history.delete.{id_b}" in nodes,
                 "history popup again")
        client.act(f"ctl.history.delete.{id_b}")
        wait_for(client,
                 lambda nodes: f"ctl.history.delete.{id_b}" not in nodes and
                 not second.exists(),
                 "delete second history entry")
        client.act("ctl.history.close")
        wait_for(client,
                 lambda nodes: "ctl.history.close" not in nodes,
                 "close history")
        if not first.exists():
            print("restored entry disappeared after deleting the other",
                  file=sys.stderr)
            return 1

        client.act("ctl.action.export")
        png = None
        for _ in range(100):
            files = sorted(export_dir.glob("*.png"))
            if files:
                png = files[0]
                break
            time.sleep(0.1)
        if png is None:
            print("export did not create a PNG", file=sys.stderr)
            return 1
        if png.read_bytes()[:8] != b"\x89PNG\r\n\x1a\n":
            print("exported file is not a PNG", file=sys.stderr)
            return 1
        print("persistence smoke passed")
        return 0
    finally:
        if client is not None:
            try:
                client.call("session.close")
            except Exception:
                pass
        process.terminate()
        try:
            process.wait(timeout=2)
        except subprocess.TimeoutExpired:
            process.kill()


if __name__ == "__main__":
    raise SystemExit(main())
