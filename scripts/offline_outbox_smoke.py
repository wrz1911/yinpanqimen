#!/usr/bin/env python3
"""离线 outbox 冒烟。

服务在线保存一条 → 停服 → 再保存（应写 outbox 并报错）→ 重启服务 →
打开历史触发 flush，服务端应出现第二条。
"""

from __future__ import annotations

import argparse
import os
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from urllib.error import URLError
from urllib.request import urlopen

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
        import json
        return json.loads(response.read())["entries"]


def start_server(port: int, db: Path) -> subprocess.Popen[str]:
    return subprocess.Popen(
        [sys.executable, str(ROOT / "scripts" / "history_server.py"),
         "--port", str(port), "--db", str(db)],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)


def wait_server(base_url: str, timeout: float = 5.0) -> None:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        try:
            with urlopen(base_url + "/health", timeout=1) as response:
                if response.status == 200:
                    return
        except (URLError, TimeoutError):
            pass
        time.sleep(0.1)
    raise RuntimeError("history server did not start")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary",
                        default=str(ROOT / "build" / "yinpanqimen"))
    args = parser.parse_args(argv)
    prepare_environment()
    port = free_port()
    base_url = f"http://127.0.0.1:{port}"
    tmpdir = Path(tempfile.mkdtemp(prefix="ypq-outbox-"))
    db = tmpdir / "history.sqlite3"
    state_dir = tmpdir / "state"
    agency = tmpdir / "agency.sock"
    server = start_server(port, db)
    app = None
    client: Client | None = None
    try:
        wait_server(base_url)
        app = subprocess.Popen(
            [args.binary, "--agency", str(agency),
             "--state-dir", str(state_dir), "--history-url", base_url,
             "--quit-after-ms", "30000"],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        sock = connect_with_retry(str(agency), app, 8.0)
        sock.settimeout(2.0)
        client = Client(sock)
        client.call("session.hello",
                    {"protocol": "libliui-agency/0.1", "profile": "agent"})
        wait_for(client,
                 lambda n: "ctl.action.save" in n and "nav.pan.ke" in n,
                 "initial nodes")

        def save() -> None:
            client.act("ctl.action.save")
            wait_for(client, lambda n: "ctl.history.save.confirm" in n,
                     "save dialog")
            client.act("ctl.history.save.confirm")

        client.act("nav.pan.ke")
        wait_for(client,
                 lambda n: n.get("nav.pan.ke", {}).get("state", {}).get(
                     "selected") is True, "select ke")
        save()
        deadline = time.monotonic() + 8.0
        while time.monotonic() < deadline:
            if len(server_entries(base_url)) == 1:
                break
            time.sleep(0.1)
        else:
            raise RuntimeError("online save not visible")
        wait_for(client,
                 lambda n: n.get("ctl.action.save", {}).get("name") == "存盘",
                 "first save completes")

        server.terminate()
        server.wait(timeout=2)

        client.act("nav.pan.shi")
        wait_for(client,
                 lambda n: n.get("nav.pan.shi", {}).get("state", {}).get(
                     "selected") is True, "select shi")
        save()
        outbox = state_dir / "history-outbox.json"
        deadline = time.monotonic() + 5.0
        while time.monotonic() < deadline:
            if outbox.exists() and outbox.stat().st_size > 2:
                break
            time.sleep(0.1)
        else:
            raise RuntimeError("offline save did not write outbox")

        server = start_server(port, db)
        wait_server(base_url)
        # 不触发任何历史请求：等待后台定时重试（5s 周期）自己 flush。
        deadline = time.monotonic() + 8.0
        while time.monotonic() < deadline:
            try:
                if len(server_entries(base_url)) == 2:
                    break
            except (URLError, TimeoutError):
                pass
            time.sleep(0.1)
        else:
            raise RuntimeError("outbox was not flushed by background retry")
        client.act("ctl.action.history")
        wait_for(client, lambda n: "ctl.history.close" in n,
                 "history popup after background flush")
        client.act("ctl.history.close")
        client.call("session.close")
        sock.close()
        print("offline outbox smoke passed")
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
