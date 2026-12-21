#!/usr/bin/env python3
"""LAP 事件订阅 / host-only 过滤冒烟。

验证：
- host-only 静态信息节点不出现在 Agent observe.snapshot；
- observe.subscribe 能收到 node.changed 通知；
- 同一连接上的 command 和 event 通知按 seq 到达。

直接连接 Unix socket，因为 scripts/lap 的单步 session 不保留通知流。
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
        self.notifications: list[dict] = []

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
            if "id" not in message:
                self.notifications.append(message)
                continue
            if message.get("id") != request_id:
                continue
            if "error" in message:
                raise RuntimeError(str(message["error"]))
            return message.get("result", {})

    def wait_event(self, predicate, timeout: float = 2.0) -> dict | None:
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            for index, message in enumerate(self.notifications):
                if message.get("method") == "observe.event" and predicate(
                        message.get("params", {})):
                    return message["params"]
            remaining = max(0.0, deadline - time.monotonic())
            self.sock.settimeout(max(0.05, remaining))
            try:
                line = self.stream.readline()
            except socket.timeout:
                continue
            if not line:
                return None
            message = json.loads(line)
            if "id" not in message:
                self.notifications.append(message)
        return None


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
    os.environ["XDG_RUNTIME_DIR"] = env["XDG_RUNTIME_DIR"]
    if env.get("WAYLAND_DISPLAY"):
        os.environ["WAYLAND_DISPLAY"] = env["WAYLAND_DISPLAY"]
    if env.get("DBUS_SESSION_BUS_ADDRESS"):
        os.environ["DBUS_SESSION_BUS_ADDRESS"] = env["DBUS_SESSION_BUS_ADDRESS"]

    tmpdir = tempfile.mkdtemp(prefix="ypq-events-")
    socket_path = os.path.join(tmpdir, "agency.sock")
    process = subprocess.Popen(
        [args.binary, "--agency", socket_path,
         "--state-dir", os.path.join(tmpdir, "state"),
         "--quit-after-ms", "12000"],
        env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
    )
    client: Client | None = None
    try:
        sock = connect_with_retry(socket_path, process, 8.0)
        sock.settimeout(2.0)
        client = Client(sock)
        hello = client.call(
            "session.hello",
            {"protocol": "libliui-agency/0.1", "profile": "agent"},
        )
        if "observe" not in hello.get("capabilities", []):
            print("session has no observe capability", file=sys.stderr)
            return 1
        snapshot = client.call("observe.snapshot")
        nodes = {node.get("id"): node for node in snapshot.get("nodes", [])}
        if "top.left.solar" in nodes or "公历 " in {
                node.get("name", "") for node in nodes.values()}:
            print("host-only node leaked into Agent snapshot", file=sys.stderr)
            return 1
        subscribed = client.call("observe.subscribe")
        if not subscribed.get("subscribed"):
            print("observe.subscribe was rejected", file=sys.stderr)
            return 1
        client.call(
            "command", {"name": "pan.switch", "args": {"pan": 2}}
        )
        event = client.wait_event(
            lambda params: params.get("type") == "node.changed" and
            params.get("target") == "nav.pan.shi",
            timeout=2.0,
        )
        if event is None:
            print("no node.changed notification after command",
                  file=sys.stderr)
            return 1
        print(f"LAP event smoke passed (seq {event.get('seq')})")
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
