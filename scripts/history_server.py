#!/usr/bin/env python3
"""yinpanqimen 历史参考服务：HTTP JSON + SQLite。

协议（v1）：
  GET    /v1/history          -> {"entries": [{id,title,saved_at}, ...]}
  POST   /v1/history          -> 请求 {"snapshot": {...}}；返回 {"entry": {...}}
  GET    /v1/history/<id>     -> {"entry": {...}, "snapshot": {...}}
  DELETE /v1/history/<id>     -> 204；不存在 404
  GET    /health              -> {"status": "ok"}

语义：服务端是权威存储；条目不可变，保存总是新建一条；删除是硬删除，
没有离线队列或合并。客户端动作即时写穿，列表刷新即可看到其他客户端的变更。
"""

from __future__ import annotations

import argparse
import json
import secrets
import sqlite3
import sys
import time
from datetime import datetime, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import unquote, urlparse

SCHEMA = """
CREATE TABLE IF NOT EXISTS history (
    id TEXT PRIMARY KEY,
    title TEXT NOT NULL,
    saved_at TEXT NOT NULL,
    snapshot TEXT NOT NULL
)
"""


def utc_now() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def make_id() -> str:
    return (time.strftime("%Y%m%d-%H%M%S", time.gmtime()) + "-" +
            secrets.token_hex(3))


def valid_id(value: str) -> bool:
    return bool(value) and all(
        c.isascii() and (c.isalnum() or c in "-_.") for c in value
    )


class HistoryHandler(BaseHTTPRequestHandler):
    server_version = "yinpanqimen-history/1"
    db_path: str = "history.sqlite3"
    delay_ms: int = 0

    def _delay(self) -> None:
        if self.delay_ms > 0:
            time.sleep(self.delay_ms / 1000.0)

    def log_message(self, fmt: str, *args) -> None:
        print(f"[history] {self.address_string()} {fmt % args}", file=sys.stderr)

    def _send(self, status: int, payload: dict | None = None) -> None:
        body = b""
        if payload is not None:
            body = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        if payload is not None:
            self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        if body:
            self.wfile.write(body)

    def _read_json(self) -> dict | None:
        try:
            length = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            self._send(400, {"error": "invalid content length"})
            return None
        if length <= 0 or length > 4 * 1024 * 1024:
            self._send(400, {"error": "invalid body size"})
            return None
        try:
            value = json.loads(self.rfile.read(length))
        except (ValueError, UnicodeDecodeError):
            self._send(400, {"error": "invalid JSON"})
            return None
        if not isinstance(value, dict):
            self._send(400, {"error": "JSON object required"})
            return None
        return value

    def _connect(self) -> sqlite3.Connection:
        connection = sqlite3.connect(self.db_path)
        connection.execute(SCHEMA)
        return connection

    def do_GET(self) -> None:
        path = urlparse(self.path).path
        if path == "/health":
            self._send(200, {"status": "ok"})
            return
        self._delay()
        if path == "/v1/history":
            with self._connect() as connection:
                rows = connection.execute(
                    "SELECT id, title, saved_at FROM history "
                    "ORDER BY saved_at DESC, id DESC"
                ).fetchall()
            self._send(200, {
                "entries": [
                    {"id": row[0], "title": row[1], "saved_at": row[2]}
                    for row in rows
                ]
            })
            return
        prefix = "/v1/history/"
        if path.startswith(prefix):
            entry_id = unquote(path[len(prefix):])
            if not valid_id(entry_id):
                self._send(404, {"error": "not found"})
                return
            with self._connect() as connection:
                row = connection.execute(
                    "SELECT id, title, saved_at, snapshot FROM history "
                    "WHERE id = ?", (entry_id,)
                ).fetchone()
            if row is None:
                self._send(404, {"error": "not found"})
                return
            self._send(200, {
                "entry": {"id": row[0], "title": row[1],
                          "saved_at": row[2]},
                "snapshot": json.loads(row[3]),
            })
            return
        self._send(404, {"error": "not found"})

    def do_POST(self) -> None:
        path = urlparse(self.path).path
        self._delay()
        if path != "/v1/history":
            self._send(404, {"error": "not found"})
            return
        payload = self._read_json()
        if payload is None:
            return
        snapshot = payload.get("snapshot")
        if not isinstance(snapshot, dict):
            self._send(400, {"error": "snapshot object required"})
            return
        title = snapshot.get("title")
        if not isinstance(title, str) or not title:
            title = "存盘"
        saved_at = utc_now()
        entry_id = make_id()
        snapshot = dict(snapshot)
        snapshot["title"] = title
        snapshot["saved_at"] = saved_at
        try:
            with self._connect() as connection:
                connection.execute(
                    "INSERT INTO history (id, title, saved_at, snapshot) "
                    "VALUES (?, ?, ?, ?)",
                    (entry_id, title, saved_at,
                     json.dumps(snapshot, ensure_ascii=False)),
                )
        except sqlite3.Error as error:
            self._send(500, {"error": f"database error: {error}"})
            return
        self._send(201, {
            "entry": {"id": entry_id, "title": title, "saved_at": saved_at}
        })

    def do_DELETE(self) -> None:
        path = urlparse(self.path).path
        self._delay()
        prefix = "/v1/history/"
        if not path.startswith(prefix):
            self._send(404, {"error": "not found"})
            return
        entry_id = unquote(path[len(prefix):])
        if not valid_id(entry_id):
            self._send(404, {"error": "not found"})
            return
        with self._connect() as connection:
            cursor = connection.execute(
                "DELETE FROM history WHERE id = ?", (entry_id,)
            )
            deleted = cursor.rowcount
        if deleted == 0:
            self._send(404, {"error": "not found"})
            return
        self._send(204)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8787)
    parser.add_argument("--db", default="history.sqlite3")
    parser.add_argument("--delay-ms", type=int, default=0)
    args = parser.parse_args(argv)

    db_path = Path(args.db).resolve()
    db_path.parent.mkdir(parents=True, exist_ok=True)
    with sqlite3.connect(db_path) as connection:
        connection.execute(SCHEMA)
    HistoryHandler.db_path = str(db_path)
    HistoryHandler.delay_ms = max(0, args.delay_ms)

    server = ThreadingHTTPServer((args.host, args.port), HistoryHandler)
    print(f"history server listening on http://{args.host}:{args.port} "
          f"db={db_path}", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
