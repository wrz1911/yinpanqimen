#!/usr/bin/env python3
"""HTTP + SQLite 历史服务冒烟。

启动 scripts/history_server.py，让应用走 --history-url；通过真实 LAP 操作
保存两条、恢复一条、删除另一条，并直接查询服务端列表确认写穿。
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
from urllib.error import URLError, HTTPError
from urllib.request import Request, urlopen

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))

from persistence_smoke import Client, connect_with_retry, wait_for  # noqa: E402


def free_port() -> int:
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def request_json(url: str, method: str = "GET",
                 payload: dict | None = None) -> tuple[int, dict | None]:
    data = None
    headers = {}
    if payload is not None:
        data = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        headers["Content-Type"] = "application/json"
    request = Request(url, data=data, headers=headers, method=method)
    try:
        with urlopen(request, timeout=3) as response:
            body = response.read()
            return response.status, json.loads(body) if body else None
    except HTTPError as error:
        body = error.read()
        return error.code, json.loads(body) if body else None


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
    if not env.get("DBUS_SESSION_BUS_ADDRESS") and (runtime / "bus").exists():
        env["DBUS_SESSION_BUS_ADDRESS"] = f"unix:path={runtime / 'bus'}"
    for key in ("XDG_RUNTIME_DIR", "WAYLAND_DISPLAY",
                "DBUS_SESSION_BUS_ADDRESS"):
        if env.get(key):
            os.environ[key] = env[key]

    port = free_port()
    base_url = f"http://127.0.0.1:{port}"
    tmpdir = Path(tempfile.mkdtemp(prefix="ypq-http-history-"))
    db_path = tmpdir / "history.sqlite3"
    server = subprocess.Popen(
        [sys.executable, str(ROOT / "scripts" / "history_server.py"),
         "--port", str(port), "--db", str(db_path)],
        env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
    )
    app = None
    client: Client | None = None

    def server_entries() -> list[dict]:
        status, payload = request_json(base_url + "/v1/history")
        if status != 200 or not isinstance(payload, dict):
            raise RuntimeError(f"server list failed: {status} {payload}")
        return payload["entries"]

    def wait_server(predicate, what: str, timeout: float = 8.0):
        deadline = time.monotonic() + timeout
        last = []
        while time.monotonic() < deadline:
            try:
                last = server_entries()
                if predicate(last):
                    return last
            except (URLError, RuntimeError, TimeoutError):
                pass
            time.sleep(0.1)
        raise RuntimeError(f"timeout waiting for server {what}: {last}")

    try:
        wait_server(lambda entries: entries == [], "health", timeout=5.0)
        app = subprocess.Popen(
            [args.binary, "--agency", str(tmpdir / "agency.sock"),
             "--state-dir", str(tmpdir / "state"),
             "--history-url", base_url,
             "--quit-after-ms", "20000"],
            env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
        )
        sock = connect_with_retry(str(tmpdir / "agency.sock"), app, 8.0)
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
        entries_a = wait_server(lambda entries: len(entries) == 1,
                                "first save")
        id_a = entries_a[0]["id"]
        wait_for(client,
                 lambda nodes: nodes.get("ctl.action.save", {}).get("name") ==
                 "存盘",
                 "first async save completes")

        client.act("nav.pan.shi")
        wait_for(client,
                 lambda nodes: nodes.get("nav.pan.shi", {}).get(
                     "state", {}).get("selected") is True,
                 "select shi")
        client.act("ctl.action.save")
        wait_for(client, lambda nodes: "ctl.history.save.confirm" in nodes,
                 "save dialog")
        client.act("ctl.history.save.confirm")
        entries_b = wait_server(lambda entries: len(entries) == 2,
                                "second save")
        id_b = next(entry["id"] for entry in entries_b if entry["id"] != id_a)
        wait_for(client,
                 lambda nodes: nodes.get("ctl.action.save", {}).get("name") ==
                 "存盘",
                 "second async save completes")

        client.act("ctl.action.history")
        wait_for(
            client,
            lambda nodes: f"ctl.history.item.{id_a}" in nodes and
            f"ctl.history.item.{id_b}" in nodes,
            "remote history popup",
        )
        client.act(f"ctl.history.item.{id_a}")
        wait_for(
            client,
            lambda nodes: nodes.get("nav.pan.ke", {}).get(
                "state", {}).get("selected") is True and
            "ctl.history.close" not in nodes,
            "restore remote entry",
        )

        # 第二个客户端直接向服务端写入；应用下次打开历史应看到它。
        status, payload = request_json(
            base_url + f"/v1/history/{id_a}")
        if status != 200 or not isinstance(payload, dict):
            raise RuntimeError(f"snapshot fetch failed: {status} {payload}")
        external = dict(payload["snapshot"])
        external["title"] = "external client"
        status, payload = request_json(
            base_url + "/v1/history", "POST", {"snapshot": external})
        if status != 201 or not isinstance(payload, dict):
            raise RuntimeError(f"external save failed: {status} {payload}")
        id_c = payload["entry"]["id"]
        wait_server(lambda entries: len(entries) == 3,
                    "external save visible")

        client.act("ctl.action.history")
        wait_for(client,
                 lambda nodes: f"ctl.history.delete.{id_b}" in nodes and
                 f"ctl.history.delete.{id_c}" in nodes,
                 "remote history popup again")
        client.act(f"ctl.history.delete.{id_b}")
        wait_server(lambda entries: len(entries) == 2 and
                    all(entry["id"] != id_b for entry in entries),
                    "remote delete")
        wait_for(client,
                 lambda nodes: f"ctl.history.delete.{id_b}" not in nodes,
                 "remote delete reflected")
        client.act(f"ctl.history.delete.{id_c}")
        wait_server(lambda entries: len(entries) == 1 and
                    entries[0]["id"] == id_a, "external delete")
        wait_for(client,
                 lambda nodes: f"ctl.history.delete.{id_c}" not in nodes,
                 "external delete reflected")
        client.act("ctl.history.close")
        wait_for(client, lambda nodes: "ctl.history.close" not in nodes,
                 "close remote history")

        print("remote history smoke passed")
        return 0
    finally:
        if client is not None:
            try:
                client.call("session.close")
            except Exception:
                pass
        if app is not None:
            app.terminate()
            try:
                app.wait(timeout=2)
            except subprocess.TimeoutExpired:
                app.kill()
        server.terminate()
        try:
            server.wait(timeout=2)
        except subprocess.TimeoutExpired:
            server.kill()


if __name__ == "__main__":
    raise SystemExit(main())
