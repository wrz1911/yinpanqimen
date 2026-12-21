#!/usr/bin/env python3
"""AT-SPI 冒烟：验证 host-only 静态信息通过 host 投影到无障碍树。

只验证应用级 host-only 语义节点（顶部信息与四柱）是否带 description；
Agent 侧快照过滤 host-only 由 LAP smoke / host 行为覆盖。

用法：python3 scripts/atspi_smoke.py [--binary build/yinpanqimen]

需要 Wayland、会话总线和无障碍总线；缺依赖时 SKIP。
"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def skip(reason: str) -> int:
    print(f"SKIP: {reason}")
    return 0


def descendants(node):
    result = []
    try:
        for index in range(node.get_child_count()):
            child = node.get_child_at_index(index)
            if child is not None:
                result.append(child)
                result.extend(descendants(child))
    except Exception:
        pass
    return result


def wait_for(app, predicate, timeout=8.0):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        for node in descendants(app):
            if predicate(node):
                return node
        time.sleep(0.05)
    return None


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary",
                        default=str(ROOT / "build" / "yinpanqimen"))
    args = parser.parse_args(argv)

    if not os.environ.get("WAYLAND_DISPLAY"):
        return skip("no Wayland session")
    uid = os.getuid()
    runtime = Path(os.environ.get("XDG_RUNTIME_DIR", f"/run/user/{uid}"))
    session_bus = os.environ.get("DBUS_SESSION_BUS_ADDRESS")
    if not session_bus:
        bus_socket = runtime / "bus"
        if not bus_socket.exists():
            return skip("no session bus")
        session_bus = f"unix:path={bus_socket}"
    if not (runtime / "at-spi" / "bus_0").exists():
        return skip("no accessibility bus")
    env = os.environ.copy()
    env["XDG_RUNTIME_DIR"] = str(runtime)
    env["DBUS_SESSION_BUS_ADDRESS"] = session_bus
    os.environ["XDG_RUNTIME_DIR"] = str(runtime)
    os.environ["DBUS_SESSION_BUS_ADDRESS"] = session_bus

    try:
        import gi

        gi.require_version("Atspi", "2.0")
        from gi.repository import Atspi
    except Exception as error:
        return skip(f"Atspi/GI unavailable: {error}")

    tmpdir = tempfile.mkdtemp(prefix="ypq-atspi-")
    socket_path = os.path.join(tmpdir, "agency.sock")
    process = subprocess.Popen(
        [args.binary, "--agency", socket_path,
         "--state-dir", os.path.join(tmpdir, "state"),
         "--quit-after-ms", "12000"],
        env=env,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    try:
        Atspi.init()
        desktop = Atspi.get_desktop(0)
        app = None
        deadline = time.monotonic() + 8.0
        while time.monotonic() < deadline:
            for index in range(desktop.get_child_count()):
                child = desktop.get_child_at_index(index)
                if child is not None and (
                        child.get_name() or "") == "yinpanqimen":
                    app = child
                    break
            if app is not None:
                break
            if process.poll() is not None:
                print("application exited before AT-SPI registration",
                      file=sys.stderr)
                return 1
            time.sleep(0.05)
        if app is None:
            print("AT-SPI application 'yinpanqimen' was not registered",
                  file=sys.stderr)
            return 1

        checks = [
            ("公历 ", "顶部信息"),
            ("农历 ", "顶部信息"),
            ("节气 ", "顶部信息"),
            ("局数 ", "顶部信息"),
            ("月将 ", "顶部信息"),
            ("旬首 ", "顶部信息"),
            ("值符 ", "顶部信息"),
            ("值使 ", "顶部信息"),
            ("马星 ", "顶部信息"),
            ("空亡 ", "顶部信息"),
            ("年柱 ", "四柱"),
            ("月柱 ", "四柱"),
            ("日柱 ", "四柱"),
            ("时柱 ", "四柱"),
        ]
        for prefix, description in checks:
            node = wait_for(
                app,
                lambda n, prefix=prefix, description=description: (
                    (n.get_name() or "").startswith(prefix) and
                    (n.get_role_name() or "") == "label" and
                    (n.get_description() or "") == description),
            )
            if node is None:
                print(f"missing AT-SPI host-only label: {prefix.strip()}",
                      file=sys.stderr)
                return 1
        print("AT-SPI host-only smoke passed")
        return 0
    finally:
        process.terminate()
        try:
            process.wait(timeout=2)
        except subprocess.TimeoutExpired:
            process.kill()


if __name__ == "__main__":
    raise SystemExit(main())
