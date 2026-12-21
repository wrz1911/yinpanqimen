#!/usr/bin/env python3
"""单实例 / 桌面激活冒烟。

启动一：主实例注册 state-dir/instance.sock 并提供 LAP；
启动二：同一 state-dir 启动，应立即退出，主实例日志出现激活请求。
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


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary",
                        default=str(ROOT / "build" / "yinpanqimen"))
    args = parser.parse_args(argv)
    prepare_environment()
    tmpdir = Path(tempfile.mkdtemp(prefix="ypq-instance-"))
    state_dir = tmpdir / "state"
    agency = tmpdir / "agency.sock"
    log_path = tmpdir / "app.log"
    with open(log_path, "w", encoding="utf-8") as log:
        app1 = subprocess.Popen(
            [args.binary, "--agency", str(agency),
             "--state-dir", str(state_dir), "--quit-after-ms", "15000"],
            stdout=log, stderr=subprocess.STDOUT, text=True)
        try:
            deadline = time.monotonic() + 10.0
            while time.monotonic() < deadline:
                if (state_dir / "instance.sock").exists() and agency.exists():
                    break
                if app1.poll() is not None:
                    break
                time.sleep(0.1)
            else:
                raise RuntimeError("main instance did not start")
            if app1.poll() is not None:
                raise RuntimeError("main instance exited too early")

            started = time.monotonic()
            second = subprocess.run(
                [args.binary, "--state-dir", str(state_dir)],
                capture_output=True, text=True, timeout=5)
            elapsed = time.monotonic() - started
            if second.returncode != 0:
                raise RuntimeError(
                    f"second instance failed: {second.returncode} "
                    f"{second.stderr[-200:]}")
            if elapsed > 3.0:
                raise RuntimeError(f"second instance took {elapsed:.2f}s")
            if app1.poll() is not None:
                raise RuntimeError("main instance exited after activation")

            deadline = time.monotonic() + 3.0
            while time.monotonic() < deadline:
                text = log_path.read_text(encoding="utf-8", errors="replace")
                if "instance: activation requested" in text:
                    break
                time.sleep(0.1)
            else:
                raise RuntimeError("main instance did not receive activation")

            app1.terminate()
            try:
                app1.wait(timeout=3)
            except subprocess.TimeoutExpired:
                app1.kill()
                app1.wait(timeout=2)
        finally:
            if app1.poll() is None:
                app1.terminate()
                try:
                    app1.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    app1.kill()
    print("single instance smoke passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
