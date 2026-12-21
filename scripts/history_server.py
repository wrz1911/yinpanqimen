#!/usr/bin/env python3
"""yinpanqimen 历史参考服务：HTTP JSON + SQLite。

协议（v1）：
  GET    /v1/history          -> {"entries": [...], "total", "limit", "offset",
                                  "removed": [...]}
                               支持 ?limit=&offset=&q=&pan_type=&from=&to=&since=；
                               标题搜索、盘型、日期与 since 增量；since 响应含删除 id
  POST   /v1/history          -> 请求 {"snapshot": {...}}；返回 {"entry": {...}}
  GET    /v1/history/<id>     -> {"entry": {...}, "snapshot": {...}}
  PATCH  /v1/history/<id>     -> 修改 title / note / favorite
  DELETE /v1/history/<id>     -> 204；不存在 404
  DELETE /v1/history          -> 204；可选 ?pan_type= 清空某一盘型
  GET    /health              -> {"status": "ok"}

语义：服务端是权威存储；普通保存新建一条，`unique=1` 按签名事务替换并合并
favorite / 空 note；删除写 tombstone，供 since 增量返回 removed。客户端 outbox、
后台重试与读取缓存回退在 HttpHistorySource 侧。
可选 --token 对所有 /v1/* 请求要求 Authorization: Bearer <token>；
可选 --tls-cert/--tls-key 由本进程直接提供 TLS（smoke 见 tls_history_smoke.py）。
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
from urllib.parse import parse_qs, unquote, urlparse

SCHEMA = """
CREATE TABLE IF NOT EXISTS history (
    id TEXT PRIMARY KEY,
    title TEXT NOT NULL,
    saved_at TEXT NOT NULL,
    snapshot TEXT NOT NULL,
    note TEXT NOT NULL DEFAULT '',
    favorite INTEGER NOT NULL DEFAULT 0,
    pan_type INTEGER NOT NULL DEFAULT 0,
    updated_at TEXT NOT NULL DEFAULT '',
    signature TEXT NOT NULL DEFAULT ''
)
"""
REMOVED_SCHEMA = """
CREATE TABLE IF NOT EXISTS deleted_history (
    id TEXT PRIMARY KEY,
    deleted_at TEXT NOT NULL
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


def record_removed(connection: sqlite3.Connection, ids: list[str],
                   stamp: str | None = None) -> None:
    if not ids:
        return
    deleted_at = stamp or utc_now()
    connection.executemany(
        "INSERT INTO deleted_history (id, deleted_at) VALUES (?, ?) "
        "ON CONFLICT(id) DO UPDATE SET deleted_at = excluded.deleted_at",
        [(entry_id, deleted_at) for entry_id in ids],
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
        connection.execute(REMOVED_SCHEMA)
        columns = {row[1] for row in connection.execute(
            "PRAGMA table_info(history)")}
        for name, declaration in (
            ("note", "TEXT NOT NULL DEFAULT ''"),
            ("favorite", "INTEGER NOT NULL DEFAULT 0"),
            ("pan_type", "INTEGER NOT NULL DEFAULT 0"),
            ("updated_at", "TEXT NOT NULL DEFAULT ''"),
            ("signature", "TEXT NOT NULL DEFAULT ''"),
        ):
            if name not in columns:
                connection.execute(
                    f"ALTER TABLE history ADD COLUMN {name} {declaration}")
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
                pan_type = params.get("pan_type", [None])[0]
                pan_type = int(pan_type) if pan_type is not None else None
            except ValueError:
                self._send(400, {"error": "limit/offset/pan_type must be integers"})
                return
            limit = max(1, min(limit, 500))
            offset = max(0, offset)
            search = params.get("q", [""])[0][:200]
            date_from = params.get("from", [""])[0][:10]
            date_to = params.get("to", [""])[0][:10]
            since = params.get("since", [""])[0][:40]
            clauses = []
            args: list[object] = []
            if search:
                clauses.append("title LIKE ?")
                args.append(f"%{search}%")
            if pan_type is not None:
                clauses.append("pan_type = ?")
                args.append(pan_type)
            if date_from:
                clauses.append("substr(saved_at, 1, 10) >= ?")
                args.append(date_from)
            if date_to:
                clauses.append("substr(saved_at, 1, 10) <= ?")
                args.append(date_to)
            if since:
                clauses.append("updated_at > ?")
                args.append(since)
            where = (" WHERE " + " AND ".join(clauses)) if clauses else ""
            with self._connect() as connection:
                total = connection.execute(
                    "SELECT COUNT(*) FROM history" + where, args
                ).fetchone()[0]
                removed = []
                if since:
                    removed = [row[0] for row in connection.execute(
                        "SELECT id FROM deleted_history WHERE deleted_at > ? "
                        "ORDER BY deleted_at DESC, id DESC", (since,))]
                rows = connection.execute(
                    "SELECT id, title, saved_at, note, favorite, pan_type, "
                    "updated_at FROM history" + where +
                    " ORDER BY saved_at DESC, id DESC LIMIT ? OFFSET ?",
                    (*args, limit, offset),
                ).fetchall()
            self._send(200, {
                "entries": [
                    {"id": row[0], "title": row[1], "saved_at": row[2],
                     "note": row[3], "favorite": bool(row[4]),
                     "pan_type": row[5], "updated_at": row[6] or row[2]}
                    for row in rows
                ],
                "total": total,
                "limit": limit,
                "offset": offset,
                "removed": removed,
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
                    "SELECT id, title, saved_at, snapshot, note, favorite, "
                    "pan_type, updated_at FROM history WHERE id = ?",
                    (entry_id,)
                ).fetchone()
            if row is None:
                self._send(404, {"error": "not found"})
                return
            self._send(200, {
                "entry": {"id": row[0], "title": row[1],
                          "saved_at": row[2], "note": row[4],
                          "favorite": bool(row[5]), "pan_type": row[6],
                          "updated_at": row[7] or row[2]},
                "snapshot": json.loads(row[3]),
            })
            return
        self._send(404, {"error": "not found"})

    def do_POST(self) -> None:
        parsed_url = urlparse(self.path)
        path = parsed_url.path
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
        note = snapshot.get("note") if isinstance(snapshot.get("note"), str) else ""
        favorite = bool(snapshot.get("favorite", False))
        request = snapshot.get("request")
        pan_type = 0
        if isinstance(request, dict) and isinstance(request.get("pan_type"), int):
            pan_type = request["pan_type"]
        signature = payload.get("signature", "")
        if not isinstance(signature, str):
            signature = ""
        unique = parse_qs(parsed_url.query).get("unique", ["0"])[0] == "1"
        saved_at = utc_now()
        entry_id = make_id()
        snapshot = dict(snapshot)
        snapshot["title"] = title
        snapshot["saved_at"] = saved_at
        snapshot["updated_at"] = saved_at
        snapshot["note"] = note
        snapshot["favorite"] = favorite
        try:
            with self._connect() as connection:
                if unique and signature:
                    existing = connection.execute(
                        "SELECT id, note, favorite FROM history "
                        "WHERE signature = ?", (signature,)
                    ).fetchall()
                    if existing:
                        if not note:
                            note = next((row[1] for row in existing if row[1]),
                                        note)
                        favorite = favorite or any(row[2] for row in existing)
                        record_removed(connection,
                                       [row[0] for row in existing])
                        connection.execute(
                            "DELETE FROM history WHERE signature = ?",
                            (signature,))
                        snapshot["note"] = note
                        snapshot["favorite"] = favorite
                connection.execute(
                    "INSERT INTO history (id, title, saved_at, snapshot, note, "
                    "favorite, pan_type, updated_at, signature) "
                    "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)",
                    (entry_id, title, saved_at,
                     json.dumps(snapshot, ensure_ascii=False), note,
                     int(favorite), pan_type, saved_at, signature),
                )
                if unique:
                    stale = [row[0] for row in connection.execute(
                        "SELECT id FROM history WHERE id NOT IN "
                        "(SELECT id FROM history ORDER BY saved_at DESC, id DESC "
                        "LIMIT 50)")]
                    record_removed(connection, stale)
                    connection.execute(
                        "DELETE FROM history WHERE id NOT IN "
                        "(SELECT id FROM history ORDER BY saved_at DESC, id DESC "
                        "LIMIT 50)")
        except sqlite3.Error as error:
            self._send(500, {"error": f"database error: {error}"})
            return
        self._send(201, {
            "entry": {"id": entry_id, "title": title, "saved_at": saved_at,
                      "updated_at": saved_at, "note": note,
                      "favorite": favorite, "pan_type": pan_type}
        })

    def do_PATCH(self) -> None:
        parsed_url = urlparse(self.path)
        path = parsed_url.path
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
        payload = self._read_json()
        if payload is None:
            return
        try:
            with self._connect() as connection:
                row = connection.execute(
                    "SELECT snapshot FROM history WHERE id = ?", (entry_id,)
                ).fetchone()
                if row is None:
                    self._send(404, {"error": "not found"})
                    return
                snapshot = json.loads(row[0])
                title = payload.get("title", snapshot.get("title", ""))
                note = payload.get("note", snapshot.get("note", ""))
                favorite = bool(payload.get(
                    "favorite", snapshot.get("favorite", False)))
                if not isinstance(title, str):
                    title = str(title)
                if not isinstance(note, str):
                    note = str(note)
                snapshot["title"] = title or "存盘"
                snapshot["note"] = note
                snapshot["favorite"] = favorite
                updated_at = utc_now()
                snapshot["updated_at"] = updated_at
                connection.execute(
                    "UPDATE history SET title = ?, note = ?, favorite = ?, "
                    "snapshot = ?, updated_at = ? WHERE id = ?",
                    (snapshot["title"], note, int(favorite),
                     json.dumps(snapshot, ensure_ascii=False), updated_at,
                     entry_id),
                )
        except (sqlite3.Error, ValueError) as error:
            self._send(500, {"error": f"database error: {error}"})
            return
        self._send(200, {
            "entry": {"id": entry_id, "title": snapshot["title"],
                      "saved_at": snapshot.get("saved_at", ""),
                      "updated_at": updated_at, "note": note,
                      "favorite": favorite,
                      "pan_type": snapshot.get("request", {}).get(
                          "pan_type", 0)}
        })

    def do_DELETE(self) -> None:
        parsed_url = urlparse(self.path)
        path = parsed_url.path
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
            pan_type = params.get("pan_type", [None])[0]
            try:
                pan_type = int(pan_type) if pan_type is not None else None
            except ValueError:
                self._send(400, {"error": "pan_type must be an integer"})
                return
            with self._connect() as connection:
                if pan_type is None:
                    ids = [row[0] for row in connection.execute(
                        "SELECT id FROM history")]
                    connection.execute("DELETE FROM history")
                else:
                    ids = [row[0] for row in connection.execute(
                        "SELECT id FROM history WHERE pan_type = ?",
                        (pan_type,))]
                    connection.execute(
                        "DELETE FROM history WHERE pan_type = ?", (pan_type,))
                record_removed(connection, ids)
            self._send(204)
            return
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
            if deleted:
                record_removed(connection, [entry_id])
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
        connection.execute(REMOVED_SCHEMA)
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
