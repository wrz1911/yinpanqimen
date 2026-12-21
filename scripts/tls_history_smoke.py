#!/usr/bin/env python3
"""TLS 历史服务冒烟：CA 签发证书 → 客户端校验 → LAP 存盘 → HTTPS 读回。"""

from __future__ import annotations

import argparse
import json
import os
import socket
import ssl
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from urllib.error import URLError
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


def run(cmd: list[str], cwd: Path) -> None:
    result = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(f"command failed: {' '.join(cmd)}\n{result.stderr}")


def make_certificates(directory: Path) -> tuple[Path, Path, Path]:
    ca_key = directory / "ca.key"
    ca_pem = directory / "ca.pem"
    server_key = directory / "server.key"
    server_csr = directory / "server.csr"
    server_pem = directory / "server.pem"
    extensions = directory / "server.ext"
    extensions.write_text(
        "subjectAltName=IP:127.0.0.1,DNS:localhost\n"
        "basicConstraints=CA:FALSE\n"
        "keyUsage=digitalSignature,keyEncipherment\n"
        "extendedKeyUsage=serverAuth\n"
        "subjectKeyIdentifier=hash\n"
        "authorityKeyIdentifier=keyid,issuer\n", encoding="utf-8")
    run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes",
         "-keyout", str(ca_key), "-out", str(ca_pem), "-days", "1",
         "-subj", "/CN=yinpanqimen-test-ca",
         "-addext", "basicConstraints=critical,CA:TRUE",
         "-addext", "keyUsage=critical,keyCertSign,cRLSign",
         "-addext", "subjectKeyIdentifier=hash"], directory)
    run(["openssl", "req", "-newkey", "rsa:2048", "-nodes",
         "-keyout", str(server_key), "-out", str(server_csr),
         "-subj", "/CN=localhost"], directory)
    run(["openssl", "x509", "-req", "-in", str(server_csr),
         "-CA", str(ca_pem), "-CAkey", str(ca_key), "-CAcreateserial",
         "-out", str(server_pem), "-days", "1",
         "-extfile", str(extensions)], directory)
    return ca_pem, server_pem, server_key


def https_json(url: str, context: ssl.SSLContext,
               token: str | None = None) -> dict:
    headers = {}
    if token:
        headers["Authorization"] = f"Bearer {token}"
    request = Request(url, headers=headers)
    with urlopen(request, timeout=3, context=context) as response:
        return json.loads(response.read())


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary",
                        default=str(ROOT / "build" / "yinpanqimen"))
    args = parser.parse_args(argv)
    prepare_environment()
    tmpdir = Path(tempfile.mkdtemp(prefix="ypq-tls-"))
    ca_pem, server_pem, server_key = make_certificates(tmpdir)
    wrong_ca = tmpdir / "wrong-ca.pem"
    run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes",
         "-keyout", str(tmpdir / "wrong-ca.key"), "-out", str(wrong_ca),
         "-days", "1", "-subj", "/CN=wrong-ca",
         "-addext", "basicConstraints=critical,CA:TRUE"], tmpdir)
    port = free_port()
    base_url = f"https://127.0.0.1:{port}"
    token = "tls-token"
    context = ssl.create_default_context(cafile=str(ca_pem))
    server = subprocess.Popen(
        [sys.executable, str(ROOT / "scripts" / "history_server.py"),
         "--port", str(port), "--db", str(tmpdir / "history.sqlite3"),
         "--token", token, "--tls-cert", str(server_pem),
         "--tls-key", str(server_key)],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    app = None
    client: Client | None = None
    try:
        deadline = time.monotonic() + 5.0
        while time.monotonic() < deadline:
            try:
                https_json(base_url + "/health", context)
                break
            except (URLError, TimeoutError, ssl.SSLError):
                time.sleep(0.1)
        else:
            raise RuntimeError("TLS history server did not start")
        wrong_context = ssl.create_default_context(cafile=str(wrong_ca))
        try:
            https_json(base_url + "/health", wrong_context)
        except (ssl.SSLError, URLError):
            pass
        else:
            raise RuntimeError("wrong CA unexpectedly validated TLS")
        env = dict(os.environ)
        env["CURL_CA_BUNDLE"] = str(ca_pem)
        env["SSL_CERT_FILE"] = str(ca_pem)
        app_log = tmpdir / "app.log"
        log_stream = open(app_log, "w", encoding="utf-8")
        app = subprocess.Popen(
            [args.binary, "--agency", str(tmpdir / "agency.sock"),
             "--state-dir", str(tmpdir / "state"),
             "--history-url", base_url, "--history-token", token,
             "--quit-after-ms", "20000"],
            stdout=log_stream, stderr=subprocess.STDOUT, text=True,
            env=env)
        sock = connect_with_retry(str(tmpdir / "agency.sock"), app, 8.0)
        sock.settimeout(2.0)
        client = Client(sock)
        client.call("session.hello",
                    {"protocol": "libliui-agency/0.1", "profile": "agent"})
        wait_for(client, lambda n: "ctl.action.save" in n,
                 "initial nodes")
        client.act("ctl.action.save")
        wait_for(client, lambda n: "ctl.history.save.confirm" in n,
                 "save dialog")
        client.act("ctl.history.save.confirm")
        deadline = time.monotonic() + 8.0
        while time.monotonic() < deadline:
            payload = https_json(base_url + "/v1/history", context, token)
            if payload.get("total") == 1:
                break
            time.sleep(0.1)
        else:
            raise RuntimeError("TLS save not visible:\n" +
                               app_log.read_text(errors="replace")[-1500:])
        print("tls history smoke passed")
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
        if "log_stream" in locals():
            log_stream.close()
        if server.poll() is None:
            server.terminate()
            try:
                server.wait(timeout=2)
            except subprocess.TimeoutExpired:
                server.kill()


if __name__ == "__main__":
    raise SystemExit(main())
