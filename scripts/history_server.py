#!/usr/bin/env python3
"""yinpanqimen 历史参考服务：HTTP JSON + SQLite。

协议（v1）：
  GET    /v1/history          -> {"entries": [...], "total", "limit", "offset"}
                               支持 ?limit=&offset=&q=；标题搜索
  POST   /v1/history          -> 请求 {"snapshot": {...}}；返回 {"entry": {...}}
  GET    /v1/history/<id>     -> {"entry": {...}, "snapshot": {...}}
  DELETE /v1/history/<id>     -> 204；不存在 404
  GET    /health              -> {"status": "ok"}

语义：服务端是权威存储；条目不可变，保存总是新建一条；删除是硬删除，
没有离线队列或合并。客户端动作即时写穿，列表刷新即可看到其他客户端的变更。
可选 --token 对所有 /v1/* 请求要求 Authorization: Bearer <token>；
可选 --tls-cert/--tls-key 由本进程直接提供 TLS。
"""

from __future__ import annotations

import argparse
import json
import secrets
import sqlite3
import ssl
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
    token: str = ""

    def _delay(self) -> None:
        if self.delay_ms > 0:
            time.sleep(self.delay_ms / 1000.0)

    def _authorized(self) -> bool:
        if not self.token:
            return True
        header = self.headers.get("Authorization", "")
        return secrets.compare_digest(header, f"Bearer {self.token}")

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
        parsed_url = urlparse(self.path)
        path = parsed_url.path
        if path == "/health":
            self._send(200, {"status": "ok"})
            return
        if not self._authorized():
            self.send_response(401)
            self.send_header("WWW-Authenticate", "Bearer")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        self._delay()
        if path == "/v1/history":
            from urllib.parse import parse_qs
            params = parse_qs(parsed_url.query)
            try:
                limit = int(params.get("limit", ["100"])[0])
                offset = int(params.get("offset", ["0"])[0])
            except ValueError:
                self._send(400, {"error": "limit/offset must be integers"})
                return
            limit = max(1, min(limit, 500))
            offset = max(0, offset)
            search = params.get("q", [""])[0][:200]
            where = ""
            args: list[object] = []
            if search:
                where = " WHERE title LIKE ?"
                args.append(f"%{search}%")
            with self._connect() as connection:
                total = connection.execute(
                    "SELECT COUNT(*) FROM history" + where, args
                ).fetchone()[0]
                rows = connection.execute(
                    "SELECT id, title, saved_at FROM history" + where +
                    " ORDER BY saved_at DESC, id DESC LIMIT ? OFFSET ?",
                    (*args, limit, offset),
                ).fetchall()
            self._send(200, {
                "entries": [
                    {"id": row[0], "title": row[1], "saved_at": row[2]}
                    for row in rows
                ],
                "total": total,
                "limit": limit,
                "offset": offset,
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
        if not self._authorized():
            self.send_response(401)
            self.send_header("WWW-Authenticate", "Bearer")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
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
        if not self._authorized():
            self.send_response(401)
            self.send_header("WWW-Authenticate", "Bearer")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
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
    parser.add_argument("--token", default="",
                        help="require Authorization: Bearer TOKEN")
    parser.add_argument("--tls-cert", default="",
                        help="PEM certificate path; enables TLS")
    parser.add_argument("--tls-key", default="",
                        help="PEM private key path; requires --tls-cert")
    args = parser.parse_args(argv)

    db_path = Path(args.db).resolve()
    db_path.parent.mkdir(parents=True, exist_ok=True)
    with sqlite3.connect(db_path) as connection:
        connection.execute(SCHEMA)
    HistoryHandler.db_path = str(db_path)
    HistoryHandler.delay_ms = max(0, args.delay_ms)
    HistoryHandler.token = args.token

    server = ThreadingHTTPServer((args.host, args.port), HistoryHandler)
    scheme = "http"
    if args.tls_cert or args.tls_key:
        if not (args.tls_cert and args.tls_key):
            parser.error("--tls-cert and --tls-key must be used together")
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(args.tls_cert, args.tls_key)
        server.socket = context.wrap_socket(server.socket, server_side=True)
        scheme = "https"
    print(f"history server listening on {scheme}://{args.host}:{args.port} "
          f"db={db_path} auth={'on' if args.token else 'off'}", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
