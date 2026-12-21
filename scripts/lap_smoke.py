#!/usr/bin/env python3
"""LAP 冒烟测试：启动应用，经 LAP 走一遍关键交互并断言结果。

用法：
    python3 scripts/lap_smoke.py [--binary build/yinpanqimen] [--lap ~/jing/libliui/scripts/lap]

覆盖：World 节点、移星换斗、宫位选中、术语弹层、穿壬参数、命理步进、姓名编辑、
窗口最大化 / 还原 / 关闭。每项打印 PASS / FAIL，全部通过时退出码为 0。

界面是异步的（弹层有淡出、窗口状态由合成器回报），所以断言都带轮询：
"等到条件成立"，而不是"做完动作立刻成立"。

图形会话变量（WAYLAND_DISPLAY / XDG_RUNTIME_DIR）没继承时会自动探测。
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def detect_session(env: dict[str, str]) -> None:
    """shell 里通常没有图形会话变量；按 /run/user/<uid>/wayland-* 探测。"""
    runtime = Path(f"/run/user/{os.getuid()}")
    if not env.get("XDG_RUNTIME_DIR"):
        env["XDG_RUNTIME_DIR"] = str(runtime)
    if not env.get("WAYLAND_DISPLAY"):
        displays = sorted(d for d in runtime.glob("wayland-*")
                          if not d.name.endswith("-lock"))
        if displays:
            env["WAYLAND_DISPLAY"] = displays[0].name


class Lap:
    """一步一个 LAP 会话；返回解析后的那一行结果。"""

    def __init__(self, lap: Path, socket: Path, env: dict[str, str],
                 workdir: Path) -> None:
        self.lap, self.socket, self.env = lap, socket, env
        self.script = workdir / "step.jsonl"

    def step(self, step: dict) -> dict:
        self.script.write_text(json.dumps(step, ensure_ascii=False) + "\n",
                               encoding="utf-8")
        run = subprocess.run(
            [sys.executable, str(self.lap), "session", "--socket", str(self.socket),
             "--script", str(self.script)],
            env=self.env, capture_output=True, text=True, timeout=30)
        lines = [l for l in run.stdout.splitlines() if l.strip()]
        if not lines:
            raise RuntimeError(f"LAP 无输出：{run.stderr[-300:]}")
        return json.loads(lines[0])

    def snapshot(self) -> dict[str, dict]:
        return {n["id"]: n for n in self.step({"method": "observe.snapshot"})["result"]["nodes"]}

    def act(self, node: str) -> bool:
        r = self.step({"method": "act",
                       "params": {"node": node, "action": "invoke", "args": {}}})
        return "result" in r and "error" not in r

    def command(self, name: str, **args) -> bool:
        r = self.step({"method": "command", "params": {"name": name, "args": args}})
        inner = r.get("result", {})
        inner = inner.get("result", inner)
        return bool(inner.get("ok"))

    def inject(self, event: dict) -> bool:
        r = self.step({"method": "input.inject", "params": {"event": event}})
        return bool(r.get("result", {}).get("accepted"))

    def capture(self, path: Path) -> tuple[int, int]:
        cap = self.step({"capture": str(path)})["capture"]
        return int(cap["width"]), int(cap["height"])

    def wait(self, predicate, timeout: float = 4.0, interval: float = 0.1):
        """轮询快照直到 predicate(nodes) 为真；返回 (是否成立, 最后一次快照)。"""
        deadline = time.monotonic() + timeout
        nodes: dict[str, dict] = {}
        while True:
            nodes = self.snapshot()
            if predicate(nodes):
                return True, nodes
            if time.monotonic() >= deadline:
                return False, nodes
            time.sleep(interval)


def selected(node: dict | None) -> bool:
    return bool((node or {}).get("state", {}).get("selected"))


def main() -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--binary", type=Path, default=ROOT / "build" / "yinpanqimen")
    parser.add_argument("--lap", type=Path,
                        default=Path.home() / "jing" / "libliui" / "scripts" / "lap")
    args = parser.parse_args()

    if not args.binary.exists():
        print(f"找不到可执行文件 {args.binary}；先 cmake --build build", file=sys.stderr)
        return 2
    if not args.lap.exists():
        print(f"找不到 LAP 脚本 {args.lap}；用 --lap 指定", file=sys.stderr)
        return 2

    env = dict(os.environ)
    detect_session(env)
    if not env.get("WAYLAND_DISPLAY"):
        print("没有 Wayland 会话（WAYLAND_DISPLAY 未设置且探测不到）", file=sys.stderr)
        return 2

    failures: list[str] = []

    def check(name: str, ok: bool, detail: str = "") -> None:
        print(f"  {'PASS' if ok else 'FAIL'}  {name}" + (f"  [{detail}]" if detail else ""))
        if not ok:
            failures.append(name)

    with tempfile.TemporaryDirectory(prefix="ypq-smoke-") as tmp:
        tmpdir = Path(tmp)
        socket = tmpdir / "agency.sock"
        log = tmpdir / "app.log"
        shots = tmpdir / "shot.png"
        with open(log, "w", encoding="utf-8") as sink:
            app = subprocess.Popen(
                [str(args.binary), "--agency", str(socket), "--state-dir",
                 str(tmpdir / "state"), "--quit-after-ms", "90000"],
                cwd=ROOT, env=env, stdout=sink, stderr=subprocess.STDOUT)
        try:
            lap = Lap(args.lap, socket, env, tmpdir)
            deadline = time.monotonic() + 20.0
            ready = False
            while time.monotonic() < deadline and app.poll() is None:
                if socket.exists():
                    try:
                        lap.snapshot()
                        ready = True
                        break
                    except (RuntimeError, subprocess.TimeoutExpired):
                        pass
                time.sleep(0.2)
            if not ready:
                print("应用没有就绪；日志尾部：", file=sys.stderr)
                print("".join(log.read_text(encoding="utf-8").splitlines(True)[-15:]),
                      file=sys.stderr)
                return 2

            print("LAP 冒烟测试")

            n0 = lap.snapshot()
            required = (["win.min", "win.max", "win.close", "ctl.tool.tianmen",
                         "ctl.side.tab.detail", "ctl.side.tab.rotation"]
                        + [f"board.palace.{i}" for i in range(1, 10)])
            missing = [i for i in required if i not in n0]
            check("World 节点齐全", not missing,
                  f"缺 {missing}" if missing else f"{len(n0)} 个节点")

            # 右栏页签：移星换斗页才绘制 7 张缩略盘。
            check("act ctl.side.tab.rotation", lap.act("ctl.side.tab.rotation"))
            ok, n = lap.wait(lambda n: all(f"ctl.rot.{i}" in n
                                           for i in range(1, 8)))
            check("移星换斗页签 → 缩略盘", ok)
            check("act ctl.rot.3", lap.act("ctl.rot.3"))
            ok, n = lap.wait(lambda n: selected(n.get("ctl.rot.3")))
            check("移星换斗选中 ctl.rot.3", ok)
            check("act ctl.side.tab.detail", lap.act("ctl.side.tab.detail"))
            ok, n = lap.wait(
                lambda n: "ctl.side.collapse.side.detail" in n)
            check("回到详情页签", ok)

            # 卡片折叠：点标题箭头折叠宫位详情，再展开。
            check("act ctl.side.collapse.side.legend",
                  lap.act("ctl.side.collapse.side.legend"))
            ok, n = lap.wait(lambda n: n.get(
                "ctl.side.collapse.side.legend", {}).get("name") == "▶")
            check("图例卡片折叠", ok)
            check("act ctl.side.collapse.side.legend（展开）",
                  lap.act("ctl.side.collapse.side.legend"))
            ok, n = lap.wait(lambda n: n.get(
                "ctl.side.collapse.side.legend", {}).get("name") == "▼")
            check("图例卡片展开", ok)

            check("command palace.select 4", lap.command("palace.select", palace=4))
            ok, n = lap.wait(lambda n: selected(n.get("board.palace.4")))
            check("巽4 选中", ok)

            check("command term.show", lap.command("term.show", key="xing:任"))
            ok, n = lap.wait(lambda n: "popup.card" in n)
            check("术语弹层出现", ok)
            check("act popup.card.close", lap.act("popup.card.close"))
            ok, n = lap.wait(lambda n: "popup.card" not in n)
            check("术语弹层关闭（淡出后）", ok)

            check("command pan.switch 5", lap.command("pan.switch", pan=5))
            ok, n = lap.wait(lambda n: "ctl.cr.ziju" in n)
            check("穿壬参数出现", ok)
            before = n.get("ctl.cr.ziju", {}).get("name")
            check("act ctl.cr.ziju", lap.act("ctl.cr.ziju"))
            ok, n = lap.wait(lambda n: n.get("ctl.cr.ziju", {}).get("name") != before)
            check("穿壬自选局改变", ok, f"{before} → {n.get('ctl.cr.ziju', {}).get('name')}")

            check("command pan.switch 6", lap.command("pan.switch", pan=6))
            ok, n = lap.wait(
                lambda n: "ctl.name" in n and len([
                    i for i in n if i.startswith("ctl.mingli.")
                    and "drill.pick" not in i
                    and not i.startswith(("ctl.mingli.shi_shen.",
                                          "ctl.mingli.na_yin.",
                                          "ctl.mingli.shensha.",
                                          "ctl.mingli.panel."))]) == 27)
            check("命理步进器齐全（15 个出生 + 4 个下钻组 + 8 个下钻按钮）与姓名按钮", ok)
            # B3：命理「大运 · 流年」列式表（MingLiTable）——大运列与流年可点。
            ok, n = lap.wait(
                lambda n: "ctl.mingli.drill.pick.dayun.0" in n and
                any(i.startswith("ctl.mingli.drill.pick.year.") for i in n))
            check("命理面板（大运列 + 流年）出现", ok)

            year_before = n.get("ctl.mingli.year", {}).get("name")
            check("act ctl.mingli.year.next", lap.act("ctl.mingli.year.next"))
            ok, n = lap.wait(lambda n: n.get("ctl.mingli.year", {}).get("name") != year_before)
            check("出生年份改变", ok,
                  f"{year_before} → {n.get('ctl.mingli.year', {}).get('name')}")

            check("act ctl.name", lap.act("ctl.name"))
            ok, n = lap.wait(lambda n: n.get("ctl.name", {}).get("name") == "▏")
            check("姓名进入编辑", ok, repr(n.get("ctl.name", {}).get("name")))
            check("注入文本", lap.inject({"type": "text", "text": "张三"}))
            ok, n = lap.wait(lambda n: n.get("ctl.name", {}).get("name") == "张三▏")
            check("文本进入输入框", ok, repr(n.get("ctl.name", {}).get("name")))
            check("注入 Return", lap.inject({"type": "key", "phase": "press", "key": "Return"}))
            ok, n = lap.wait(lambda n: n.get("ctl.name", {}).get("name") == "姓名 张三")
            check("姓名提交", ok, repr(n.get("ctl.name", {}).get("name")))

            # 命理下钻：大运 / 流年选择存在且步进生效（World 节点名带当前值）。
            drill_before = n.get("ctl.mingli.drill.year", {}).get("name")
            check("act ctl.mingli.drill.year.next",
                  lap.act("ctl.mingli.drill.year.next"))
            ok, n = lap.wait(
                lambda n: n.get("ctl.mingli.drill.year", {}).get("name") != drill_before)
            check("命理下钻流年改变", ok,
                  f"{drill_before} → {n.get('ctl.mingli.drill.year', {}).get('name')}")

            # 点选直跳：点流月列表里的 6 月 → 选择生效且流日列表出现。
            month_before = n.get("ctl.mingli.drill.month", {}).get("name")
            check("act ctl.mingli.drill.pick.month.6",
                  lap.act("ctl.mingli.drill.pick.month.6"))
            ok, n = lap.wait(
                lambda n: n.get("ctl.mingli.drill.month", {}).get("name") != month_before
                and "ctl.mingli.drill.pick.day.15" in n)
            check("命理下钻流月点选 → 流日列表出现", ok,
                  f"{month_before} → {n.get('ctl.mingli.drill.month', {}).get('name')}")
            day_before = n.get("ctl.mingli.drill.day", {}).get("name")
            check("act ctl.mingli.drill.pick.day.15",
                  lap.act("ctl.mingli.drill.pick.day.15"))
            ok, n = lap.wait(
                lambda n: n.get("ctl.mingli.drill.day", {}).get("name") != day_before)
            check("命理下钻流日点选", ok,
                  f"{day_before} → {n.get('ctl.mingli.drill.day', {}).get('name')}")

            # A10：命理十神 / 纳音 / 神煞 → 术语弹层（TermSource 键已留好）。
            check("act ctl.mingli.shi_shen.0",
                  lap.act("ctl.mingli.shi_shen.0"))
            ok, n = lap.wait(lambda n: "popup.card" in n)
            check("命理十神 → 术语弹层", ok)
            check("act popup.card.close", lap.act("popup.card.close"))
            ok, n = lap.wait(lambda n: "popup.card" not in n)
            check("关闭十神术语弹层", ok)

            # A14：设置 → 关于 → 关闭（弹层叠在设置上面）。
            check("act ctl.action.settings", lap.act("ctl.action.settings"))
            ok, n = lap.wait(lambda n: "ctl.settings.about" in n)
            check("设置弹层含「关于」", ok)
            check("act ctl.settings.about", lap.act("ctl.settings.about"))
            ok, n = lap.wait(lambda n: "ctl.about.close" in n)
            check("关于弹层出现", ok)
            check("act ctl.about.close", lap.act("ctl.about.close"))
            ok, n = lap.wait(lambda n: "ctl.about.close" not in n)
            check("关闭关于弹层", ok)
            check("act ctl.settings.close", lap.act("ctl.settings.close"))
            ok, n = lap.wait(lambda n: "ctl.settings.close" not in n)
            check("关闭设置弹层", ok)

            # C2：历史日期范围过滤（HistoryListQuery.from/to）。
            check("act ctl.action.history", lap.act("ctl.action.history"))
            ok, n = lap.wait(lambda n: "ctl.history.date.from" in n)
            check("历史弹层含日期范围", ok)
            check("act ctl.history.date.from", lap.act("ctl.history.date.from"))
            ok, n = lap.wait(
                lambda n: n.get("ctl.history.date.from", {}).get("name") == "▏")
            check("日期进入编辑", ok)
            check("注入日期", lap.inject({"type": "text", "text": "2026-12-21"}))
            ok, n = lap.wait(
                lambda n: n.get("ctl.history.date.from", {}).get("name") ==
                "2026-12-21▏")
            check("日期进入输入框", ok)
            check("注入 Return", lap.inject({"type": "key", "phase": "press",
                                             "key": "Return"}))
            ok, n = lap.wait(
                lambda n: n.get("ctl.history.date.from", {}).get("name") ==
                "2026-12-21")
            check("日期过滤提交", ok)
            check("act ctl.history.date.clear", lap.act("ctl.history.date.clear"))
            ok, n = lap.wait(
                lambda n: n.get("ctl.history.date.from", {}).get("name") ==
                "YYYY-MM-DD")
            check("清除日期过滤", ok)
            check("act ctl.history.close", lap.act("ctl.history.close"))
            ok, n = lap.wait(lambda n: "ctl.history.close" not in n)
            check("关闭历史弹层（日期）", ok)

            # Mini：左右栏从 World 消失 / 回来（窗口尺寸由应用自己改）。
            full_bounds = n.get("board.palace.5", {}).get("bounds")
            check("act ctl.mini", lap.act("ctl.mini"))
            ok, n = lap.wait(
                lambda n: not any(i.startswith("nav.") or i.startswith("side.")
                                  for i in n))
            check("Mini 隐藏左栏与右栏", ok)
            check("act ctl.mini（还原）", lap.act("ctl.mini"))
            ok, n = lap.wait(
                lambda n: any(i.startswith("nav.pan.") for i in n) and
                full_bounds is not None and
                all(abs(a - b) < 1.0 for a, b in zip(
                    n.get("board.palace.5", {}).get("bounds", [0] * 4),
                    full_bounds)))
            check("Mini 还原左右栏", ok)

            # 双击中宫切换 Mini（注入真实路径的 double_click）。
            def center(nodes: dict, node: str):
                x, y, w, h = nodes[node]["bounds"]
                return float(x) + float(w) * 0.5, float(y) + float(h) * 0.5

            cx, cy = center(n, "board.palace.5")
            check("注入双击中宫", lap.inject({
                "type": "pointer", "phase": "press", "button": "left",
                "x": cx, "y": cy, "double_click": True}))
            ok, n = lap.wait(
                lambda n: not any(i.startswith("nav.") or i.startswith("side.")
                                  for i in n))
            check("双击中宫 → Mini", ok)
            cx, cy = center(n, "board.palace.5")
            check("注入双击中宫（还原）", lap.inject({
                "type": "pointer", "phase": "press", "button": "left",
                "x": cx, "y": cy, "double_click": True}))
            ok, n = lap.wait(lambda n: any(i.startswith("nav.pan.") for i in n))
            check("双击中宫 → 还原", ok)

            # 窗口状态用快照判断：LAP 截图在客户端做 PNG 编码要 3–4 秒，轮询截图
            # 看不到中间状态；快照 0.2 秒一次，够用。
            def right_edge(n: dict) -> float:
                b = n["win.close"]["bounds"]
                return float(b[0]) + float(b[2])

            float_right = right_edge(n)
            check("act win.max", lap.act("win.max"))
            ok, n = lap.wait(lambda n: n.get("win.max", {}).get("name") == "❐"
                             and right_edge(n) > float_right + 100)
            check("最大化（图标 □→❐，按钮右移）", ok,
                  f"右缘 {float_right:.0f} → {right_edge(n):.0f}")
            check("act win.max（还原）", lap.act("win.max"))
            ok, n = lap.wait(lambda n: n.get("win.max", {}).get("name") == "□"
                             and abs(right_edge(n) - float_right) < 1.0)
            check("还原（图标 ❐→□，按钮回到原位）", ok,
                  f"右缘 {right_edge(n):.0f}")

            width, height = lap.capture(shots)
            check("render.snapshot 出图", width > 0 and height > 0 and shots.exists(),
                  f"{width}x{height}")

            check("act win.close", lap.act("win.close"))
            try:
                code = app.wait(timeout=8)
                check("关闭窗口后进程退出", True, f"exit {code}")
            except subprocess.TimeoutExpired:
                tail = "".join(
                    log.read_text(encoding="utf-8").splitlines(True)[-12:])
                check("关闭窗口后进程退出", False,
                      "8 秒内仍在运行；app.log 尾部：" + tail.replace("\n", " | "))
        finally:
            if app.poll() is None:
                app.terminate()
                try:
                    app.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    app.kill()

    if failures:
        print(f"\n{len(failures)} 项失败：{failures}")
        return 1
    print("\n全部通过")
    return 0


if __name__ == "__main__":
    sys.exit(main())
