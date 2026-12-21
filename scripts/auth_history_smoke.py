#!/usr/bin/env python3
"""历史服务认证 / 分页 / 搜索 / 客户端 token 冒烟。

- 无 token 的 /v1/history 返回 401；
- 带 token 可分页、按标题搜索、按盘型过滤；
- 历史元数据 note/favorite、PATCH 更新与集合 DELETE 清空；
- 应用以 --history-token 启动后可保存并读回列表。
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


def request_json(url: str, method: str = "GET", payload: dict | None = None,
                 token: str | None = None) -> tuple[int, dict | None]:
    data = None
    headers = {}
    if payload is not None:
        data = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        headers["Content-Type"] = "application/json"
    if token:
        headers["Authorization"] = f"Bearer {token}"
    request = Request(url, data=data, headers=headers, method=method)
    try:
        with urlopen(request, timeout=3) as response:
            body = response.read()
            return response.status, json.loads(body) if body else None
    except HTTPError as error:
        body = error.read()
        return error.code, json.loads(body) if body else None


def free_port() -> int:
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary",
                        default=str(ROOT / "build" / "yinpanqimen"))
    args = parser.parse_args(argv)
    prepare_environment()
    port = free_port()
    base_url = f"http://127.0.0.1:{port}"
    token = "secret-token"
    tmpdir = Path(tempfile.mkdtemp(prefix="ypq-history-auth-"))
    server = subprocess.Popen(
        [sys.executable, str(ROOT / "scripts" / "history_server.py"),
         "--port", str(port), "--db", str(tmpdir / "history.sqlite3"),
         "--token", token],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
    )
    app = None
    client: Client | None = None
    try:
        deadline = time.monotonic() + 5.0
        while time.monotonic() < deadline:
            try:
                status, _ = request_json(base_url + "/health")
                if status == 200:
                    break
            except (URLError, TimeoutError):
                time.sleep(0.1)
        else:
            raise RuntimeError("history server did not start")

        status, _ = request_json(base_url + "/health")
        if status != 200:
            raise RuntimeError("health should be open")
        status, _ = request_json(base_url + "/v1/history")
        if status != 401:
            raise RuntimeError(f"expected 401 without token, got {status}")
        status, payload = request_json(base_url + "/v1/history", token=token)
        if status != 200 or payload.get("total") != 0:
            raise RuntimeError(f"empty authorized list failed: {status} {payload}")

        for title in ("alpha", "beta", "gamma"):
            snapshot = {"title": title, "request": {}}
            if title == "alpha":
                snapshot = {"title": title, "request": {"pan_type": 2},
                            "note": "seed note", "favorite": True}
            status, payload = request_json(
                base_url + "/v1/history", "POST",
                {"snapshot": snapshot}, token=token)
            if status != 201:
                raise RuntimeError(f"seed failed: {status} {payload}")

        status, page = request_json(
            base_url + "/v1/history?limit=2&offset=0", token=token)
        if status != 200 or page.get("total") != 3 or len(page["entries"]) != 2:
            raise RuntimeError(f"pagination failed: {status} {page}")
        status, page = request_json(
            base_url + "/v1/history?limit=2&offset=2", token=token)
        if status != 200 or len(page["entries"]) != 1:
            raise RuntimeError(f"offset page failed: {status} {page}")
        status, found = request_json(
            base_url + "/v1/history?q=beta", token=token)
        if status != 200 or found.get("total") != 1:
            raise RuntimeError(f"search failed: {status} {found}")

        socket_path = tmpdir / "agency.sock"
        app = subprocess.Popen(
            [args.binary, "--agency", str(socket_path),
             "--state-dir", str(tmpdir / "state"),
             "--history-url", base_url, "--history-token", token,
             "--quit-after-ms", "20000"],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
        )
        sock = connect_with_retry(str(socket_path), app, 8.0)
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
        wait_for(client,
                 lambda nodes: nodes.get("ctl.action.save", {}).get("name") ==
                 "存盘",
                 "authenticated async save")
        status, payload = request_json(base_url + "/v1/history", token=token)
        if status != 200 or payload.get("total") != 4:
            raise RuntimeError(f"app save not visible: {status} {payload}")
        alpha = next(entry for entry in payload["entries"]
                     if entry["title"] == "alpha")
        if alpha.get("note") != "seed note" or not alpha.get("favorite"):
            raise RuntimeError(f"metadata not stored: {alpha}")
        status, filtered = request_json(
            base_url + "/v1/history?pan_type=2", token=token)
        if status != 200 or filtered.get("total") != 1:
            raise RuntimeError(f"pan filter failed: {status} {filtered}")
        status, empty_range = request_json(
            base_url + "/v1/history?from=2099-01-01", token=token)
        if status != 200 or empty_range.get("total") != 0:
            raise RuntimeError(f"date range filter failed: {status} {empty_range}")
        status, patched = request_json(
            base_url + f"/v1/history/{alpha['id']}", "PATCH",
            {"title": "patched", "note": "updated", "favorite": False},
            token=token)
        if status != 200 or patched["entry"].get("note") != "updated":
            raise RuntimeError(f"patch failed: {status} {patched}")
        status, _ = request_json(
            base_url + "/v1/history?pan_type=2", "DELETE", token=token)
        if status != 204:
            raise RuntimeError(f"clear pan_type failed: {status}")
        status, payload = request_json(base_url + "/v1/history", token=token)
        if status != 200 or payload.get("total") != 3:
            raise RuntimeError(f"clear not visible: {status} {payload}")
        unique_snapshot = {
            "title": "unique one", "request": {"pan_type": 2},
            "note": "unique note", "favorite": True}
        for title in ("unique one", "unique two"):
            unique_snapshot["title"] = title
            status, payload = request_json(
                base_url + "/v1/history?unique=1", "POST",
                {"snapshot": unique_snapshot, "signature": "probe-unique"},
                token=token)
            if status != 201:
                raise RuntimeError(f"unique save failed: {status} {payload}")
        status, payload = request_json(base_url + "/v1/history", token=token)
        if status != 200 or payload.get("total") != 4:
            raise RuntimeError(f"unique dedupe failed: {status} {payload}")
        unique = next(entry for entry in payload["entries"]
                      if entry["title"] == "unique two")
        if not unique.get("favorite") or unique.get("note") != "unique note":
            raise RuntimeError(f"unique merge lost metadata: {unique}")
        status, since_page = request_json(
            base_url + "/v1/history?since=2099-01-01T00:00:00Z", token=token)
        if status != 200 or since_page.get("total") != 0:
            raise RuntimeError(f"since filter failed: {status} {since_page}")
        status, _ = request_json(
            base_url + f"/v1/history/{unique['id']}", "DELETE", token=token)
        if status != 204:
            raise RuntimeError(f"delete unique failed: {status}")
        status, tombstone_page = request_json(
            base_url + "/v1/history?since=2000-01-01T00:00:00Z", token=token)
        if (status != 200 or unique["id"] not in
                tombstone_page.get("removed", [])):
            raise RuntimeError(f"delete tombstone missing: {status} "
                               f"{tombstone_page}")
        print("auth history smoke passed")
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
