#!/usr/bin/env python3
"""HTTP 历史异步化冒烟：慢服务不阻塞 UI、加载状态、服务中途关闭恢复。

- 参考服务 --delay-ms 1500；act 调用应在 1s 内返回，LAP 快照仍可读；
- 打开历史先看到 loading 弹层，再等到条目；
- 服务在慢列表请求中途被终止：弹层出现重试，应用仍存活；
- 服务离线时保存也快速返回并报错，应用继续可用。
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
from urllib.error import HTTPError, URLError
from urllib.request import Request, urlopen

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


def free_port() -> int:
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def server_entries(base_url: str) -> list[dict]:
    with urlopen(base_url + "/v1/history", timeout=3) as response:
        payload = json.loads(response.read())
    return payload["entries"]


def wait_server_entries(base_url: str, count: int, timeout: float = 8.0):
    deadline = time.monotonic() + timeout
    last = []
    while time.monotonic() < deadline:
        try:
            last = server_entries(base_url)
            if len(last) == count:
                return last
        except (URLError, TimeoutError):
            pass
        time.sleep(0.1)
    raise RuntimeError(f"timeout waiting for {count} server entries: {last}")


def timed(fn):
    start = time.monotonic()
    result = fn()
    return result, time.monotonic() - start


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary",
                        default=str(ROOT / "build" / "yinpanqimen"))
    args = parser.parse_args(argv)
    prepare_environment()

    port = free_port()
    base_url = f"http://127.0.0.1:{port}"
    tmpdir = Path(tempfile.mkdtemp(prefix="ypq-async-history-"))
    server = subprocess.Popen(
        [sys.executable, str(ROOT / "scripts" / "history_server.py"),
         "--port", str(port), "--db", str(tmpdir / "history.sqlite3"),
         "--delay-ms", "1500"],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
    )
    app = None
    client: Client | None = None
    try:
        deadline = time.monotonic() + 5.0
        while time.monotonic() < deadline:
            try:
                with urlopen(base_url + "/health", timeout=1) as response:
                    if response.status == 200:
                        break
            except (URLError, TimeoutError):
                time.sleep(0.1)
        else:
            raise RuntimeError("history server did not start")

        app = subprocess.Popen(
            [args.binary, "--agency", str(tmpdir / "agency.sock"),
             "--state-dir", str(tmpdir / "state"),
             "--history-url", base_url,
             "--quit-after-ms", "30000"],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
        )
        sock = connect_with_retry(str(tmpdir / "agency.sock"), app, 8.0)
        sock.settimeout(2.0)
        client = Client(sock)
        client.call("session.hello",
                    {"protocol": "libliui-agency/0.1", "profile": "agent"})
        wait_for(client, lambda nodes: "nav.pan.ke" in nodes, "initial nodes")

        # 1. 慢保存：act 与 LAP 快照都必须快速返回。
        _, save_latency = timed(lambda: client.act("ctl.action.save"))
        if save_latency > 1.0:
            raise RuntimeError(f"save blocked UI for {save_latency:.2f}s")
        _, snapshot_latency = timed(client.snapshot)
        if snapshot_latency > 0.5:
            raise RuntimeError(f"snapshot blocked for {snapshot_latency:.2f}s")
        wait_for(client, lambda nodes: "ctl.history.save.confirm" in nodes,
                 "save dialog")
        client.act("ctl.history.save.confirm")
        entries = wait_server_entries(base_url, 1)
        id_a = entries[0]["id"]
        wait_for(client,
                 lambda nodes: nodes.get("ctl.action.save", {}).get("name") ==
                 "存盘",
                 "first async save completes")

        # 2. 慢列表：弹层先出现，条目稍后到达。
        _, open_latency = timed(lambda: client.act("ctl.action.history"))
        if open_latency > 1.0:
            raise RuntimeError(f"open history blocked UI for {open_latency:.2f}s")
        nodes = wait_for(client,
                         lambda nodes: "ctl.history.close" in nodes,
                         "loading history popup")
        if f"ctl.history.item.{id_a}" in nodes:
            raise RuntimeError("history item appeared before slow list finished")
        wait_for(client,
                 lambda nodes: f"ctl.history.item.{id_a}" in nodes,
                 "history item after slow list")
        client.act("ctl.history.close")
        wait_for(client, lambda nodes: "ctl.history.close" not in nodes,
                 "close history")

        # 3. 慢列表请求进行中终止服务：错误状态 + 重试按钮，应用不崩溃。
        client.act("ctl.action.history")
        wait_for(client, lambda nodes: "ctl.history.close" in nodes,
                 "second loading popup")
        server.terminate()
        server.wait(timeout=2)
        wait_for(client,
                 lambda nodes: "ctl.history.retry" in nodes,
                 "retry after server stopped")
        if app.poll() is not None:
            raise RuntimeError("app exited after server stopped")
        client.act("ctl.history.retry")
        time.sleep(1.0)
        wait_for(client, lambda nodes: "ctl.history.retry" in nodes,
                 "retry remains offline")
        if app.poll() is not None:
            raise RuntimeError("app exited after offline retry")
        client.act("ctl.history.close")
        wait_for(client, lambda nodes: "ctl.history.close" not in nodes,
                 "close failed history")

        # 4. 离线保存同样不阻塞；最终仍能打开历史并看到重试。
        _, offline_save_latency = timed(lambda: client.act("ctl.action.save"))
        if offline_save_latency > 1.0:
            raise RuntimeError(
                f"offline save blocked UI for {offline_save_latency:.2f}s")
        wait_for(client, lambda nodes: "ctl.history.save.confirm" in nodes,
                 "offline save dialog")
        client.act("ctl.history.save.confirm")
        time.sleep(1.0)
        if app.poll() is not None:
            raise RuntimeError("app exited after offline save")
        client.act("ctl.action.history")
        wait_for(client, lambda nodes: "ctl.history.retry" in nodes,
                 "offline history error")

        client.call("session.close")
        app.terminate()
        try:
            app.wait(timeout=2)
        except subprocess.TimeoutExpired:
            app.kill()
        log = app.stderr.read() if app.stderr else ""
        if "save failed" not in log or "history list failed" not in log:
            raise RuntimeError(
                "missing failure logs:\n" + log[-2000:])
        print("async history smoke passed")
        return 0
    finally:
        if client is not None:
            try:
                client.call("session.close")
            except Exception:
                pass
        if app is not None and app.poll() is None:
            app.terminate()
            try:
                app.wait(timeout=2)
            except subprocess.TimeoutExpired:
                app.kill()
        if server.poll() is None:
            server.terminate()
            try:
                server.wait(timeout=2)
            except subprocess.TimeoutExpired:
                server.kill()


if __name__ == "__main__":
    raise SystemExit(main())
