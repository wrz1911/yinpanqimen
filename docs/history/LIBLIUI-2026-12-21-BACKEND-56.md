# 后端能力交接（第 56 轮）

> 日期：2026-12-21。面向 HANDOVER §19 的六项后端缺口；UI 留前端。真太阳时按用户决定不做。

## 1. 命理流月/流日下钻

- 新增 `src/backend.hpp`：`MingLiQuery` / `MingLiSource` / `QimenMingLiSource`；
  宿主通过 `qimen::analysis::build_mingli_view` 返回大运/流年/流月/流日/流时数据。
- 前端不直接 include analysis 头；后端只传选择值、`current_year` 由应用显式给。
- 验证：`yinpanqimen_probe mingli` 输出 dayun/years/months/days/hours 数量。

## 2. 心盘 / 命理写回

- 新增 `ChartSession`（`ChartSource` 装饰器）：`remember()` / `forget()` /
  `modified_count()`，按完整 `chart_request_key` 缓存修改后的盘；
  `fetch` 命中时返回缓存，切时间/盘型再回来仍在。
- `main` 接 `ChartSession`：应用/推算心盘后 remember，清空时 forget，
  `ctl.tool.clear` 也 forget；`request_key` 改用后端统一指纹。
- 命理写回：`ViewState::request` 已随 `last.json` 跨启动恢复（第 55 轮）。
- 验证：`yinpanqimen_probe xinpan` 覆盖写回、离开再回来、forget 恢复新盘。
- 边界：心盘 overlay 仅会话级缓存，未跨进程持久化；跨启动需要另行序列化 overlay。

## 3. 释义补全

- libqimen `gong_full()` 补中宫 `"5"`（原 8 宫表缺 5）。
- `zhang_sheng_tips()` 补 14 个长生组合/缩略别名：
  `临`、`旺`、`沐`、`生`、`临冠`、`养生`、`养长`、`冠临`、`墓绝`、
  `旺衰`、`死墓`、`沐冠`、`胎养`、`衰病`；前端 `stage` 键不再落到“暂无释义”。
- 测试：libqimen `qimen_unit_tests` 检查宫数 9 与 `衰病` 别名；probe `terms` 可查。
- 边界：玄女说明仍来自 `assets/help/xuannv.txt` 的 Qt 原文，尚未重写。

## 4. 历史服务生产化（增量）

- `scripts/history_server.py`：
  - `--token`：`/v1/*` 要求 `Authorization: Bearer <token>`，401 + WWW-Authenticate；
  - `--tls-cert/--tls-key`：标准库 TLS；
  - 列表支持 `limit` / `offset` / `q` 标题搜索，返回 `total`；
  - 保留 `--delay-ms` 供异步测试。
- `HttpHistorySource`（libcurl）：
  - 构造可带 token，所有请求加 Bearer；
  - `list()` 按 200 条分页拉全量；`--history-token` / `YINPANQIMEN_HISTORY_TOKEN`。
- 验证：`auth_history_smoke.py` 覆盖 401、分页、搜索、客户端带 token 保存；
  `remote_history_smoke.py` 仍通过。
- 边界：仍无多用户隔离、离线队列、冲突合并、增量同步；TLS 仅服务端支持，未做证书测试。

## 5. Mini 模式后端契约

- 新增 `src/mini_mode.hpp`：`MiniModeSection`、`MiniModeContract`、
  `mini_mode_contract(bool)`；定义可见区域、尺寸、双击中宫切换、默认不写入
  `last.json`。
- 文档：`docs/MINI-MODE.md`。
- 边界：窗口/Scene 实现由前端做。

## 6. 设置面板的其余后端设置

- `ViewSnapshot` 增加 `export_dir` / `history_url`（可选字段，旧快照按空处理）；
  `last.json` 正常退出保存，启动在未显式传 `--export-dir` / `--history-url` 时恢复；
  仍由 CLI 参数覆盖。
- `--history-token` 不写入快照（避免明文持久化）；可用环境变量
  `YINPANQIMEN_HISTORY_TOKEN`。
- 边界：设置面板 UI 尚未画这两个入口；其余设置项仍需产品定义。
