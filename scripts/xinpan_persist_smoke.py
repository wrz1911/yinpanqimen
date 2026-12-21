#!/usr/bin/env python3
"""心盘 overlay 跨启动冒烟。

启动一：切心盘、选巽4、改九星、应用到盘面；
启动二：不传盘型参数，断言心盘修改仍在。
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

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


def stop(process: subprocess.Popen[str], timeout: float = 12.0) -> None:
    try:
        process.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        process.terminate()
        try:
            process.wait(timeout=2)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=2)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary",
                        default=str(ROOT / "build" / "yinpanqimen"))
    args = parser.parse_args(argv)
    prepare_environment()
    tmpdir = Path(tempfile.mkdtemp(prefix="ypq-xinpan-persist-"))
    state_dir = tmpdir / "state"
    socket1 = tmpdir / "a.sock"
    socket2 = tmpdir / "b.sock"

    app1 = subprocess.Popen(
        [args.binary, "--agency", str(socket1),
         "--state-dir", str(state_dir), "--quit-after-ms", "5000"],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    client1 = None
    try:
        sock = connect_with_retry(str(socket1), app1, 8.0)
        sock.settimeout(2.0)
        client1 = Client(sock)
        client1.call("session.hello",
                     {"protocol": "libliui-agency/0.1", "profile": "agent"})
        wait_for(client1, lambda n: "nav.pan.xin" in n, "initial nodes")
        client1.act("nav.pan.xin")
        wait_for(client1,
                 lambda n: n.get("nav.pan.xin", {}).get("state", {}).get(
                     "selected") is True, "select xin pan")
        client1.act("board.palace.4")
        wait_for(client1, lambda n: "ctl.xinpan.star.next" in n,
                 "xinpan editor")
        before = client1.snapshot()["board.palace.4"]["name"]
        client1.act("ctl.xinpan.star.next")
        client1.act("ctl.xinpan.apply")
        nodes = wait_for(
            client1,
            lambda n: n.get("board.palace.4", {}).get("name") != before,
            "applied xinpan star")
        applied = nodes["board.palace.4"]["name"]
        client1.call("session.close")
        sock.close()
        stop(app1)
    finally:
        if client1 is not None:
            try:
                client1.call("session.close")
            except Exception:
                pass
        if app1.poll() is None:
            stop(app1)

    last_path = state_dir / "last.json"
    if not last_path.exists():
        raise RuntimeError("last state was not written on exit")
    saved = json.loads(last_path.read_text(encoding="utf-8"))
    overlay = saved.get("xinpan")
    if (not overlay or not overlay.get("operations") or
            not overlay.get("request_key")):
        raise RuntimeError(f"last state lacks xinpan overlay: {saved}")

    app2 = subprocess.Popen(
        [args.binary, "--agency", str(socket2),
         "--state-dir", str(state_dir), "--quit-after-ms", "5000"],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    client2 = None
    try:
        sock = connect_with_retry(str(socket2), app2, 8.0)
        sock.settimeout(2.0)
        client2 = Client(sock)
        client2.call("session.hello",
                     {"protocol": "libliui-agency/0.1", "profile": "agent"})
        wait_for(
            client2,
            lambda n: n.get("board.palace.4", {}).get("name") == applied,
            "restored xinpan overlay",
        )
        client2.call("session.close")
        sock.close()
        stop(app2)
    finally:
        if client2 is not None:
            try:
                client2.call("session.close")
            except Exception:
                pass
        if app2.poll() is None:
            stop(app2)
    print("xinpan persist smoke passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
