# LAP host-only 静态信息与事件订阅（第 46 轮）

> 日期：2026-12-21。应用侧改动，无新 libliui ABI；前置：
> [`LIBLIUI-2026-12-21-NODE-SCALE.md`](LIBLIUI-2026-12-21-NODE-SCALE.md)。
> 本记录归档在 history，因为这两项已接入。

## 1. 做了什么

### host-only 静态信息

`AgencyRuntime::sync` 新增只给宿主 / AT-SPI 的 `label` 节点，带
`LIBLIUI_AGENCY_NODE_HOST_ONLY`：

- 顶部左侧：公历、农历、节气、局数、月将；
- 顶部右侧：旬首、值符、值使、马星、空亡；
- 四柱：年柱 / 月柱 / 日柱 / 时柱；
- 无障碍名称包含值（如“公历 2026-09-23 14:00:00”），description 标
  “顶部信息” / “四柱”。

Agent 的 `observe.snapshot`、describe、act 与事件投影过滤这些节点；AT-SPI
由 host 自动投影。布局 box 取自对应 SolvedNode，节点状态随 sync 更新。

### 事件订阅验证

新增 `scripts/lap_events.py`，直接连 Unix socket 保留通知流：

1. `session.hello`；
2. `observe.snapshot` 断言 host-only 节点不进入 Agent 快照；
3. `observe.subscribe`；
4. `command pan.switch` 后等待 `node.changed` 通知。

新增 `scripts/atspi_smoke.py`：用 GI Atspi 查找
“公历 / 农历 / 节气 / 局数 / 月将 / 旬首 / 值符 / 值使 / 马星 / 空亡 /
年柱 / 月柱 / 日柱 / 时柱”的 label 与 description。

## 2. 验证

- `cmake --build build -j 4` 通过；
- `python3 scripts/lap_events.py`：`LAP event smoke passed (seq 76)`；
- `python3 scripts/atspi_smoke.py`：`AT-SPI host-only smoke passed`；
- 默认 `--selftest`：36 行 ok，PASS；
- `scripts/lap_smoke.py`：30 项 PASS。

## 3. 边界

- host-only 目前只覆盖顶部信息与四柱；右栏卡片 / 术语正文仍是 Agent 可见节点；
- 事件订阅的验证依赖直接 socket 脚本，`scripts/lap` 单步 session 不保留通知流；
- 没有用真实读屏软件逐条朗读，只验证了 AT-SPI 树上的名称 / 角色 / description。
