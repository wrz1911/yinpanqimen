# 跨启动恢复 last.json（第 55 轮）

> 日期：2026-12-21。前置：
> [`LIBLIUI-2026-12-21-ASYNC-SETTINGS.md`](LIBLIUI-2026-12-21-ASYNC-SETTINGS.md)、
> [`LIBLIUI-2026-12-21-FONT-LIST.md`](LIBLIUI-2026-12-21-FONT-LIST.md)。

## 1. 落盘

- 新文件：`<state-dir>/last.json`，与历史目录分离；
- 复用 `ViewSnapshot`（version 1）：
  - `ViewState::request` 全字段；
  - `jinkou_difen`、`rotation`、`ring_mode`、三个显示开关；
  - `selected_palace`、`side_scroll`；
  - `theme_name`、`dark`、`theme_text`；
  - 五族 `font_*`；
- `save_snapshot_file` / `load_snapshot_file` 复用 `snapshot_to_json` /
  `snapshot_from_json_text`；先写 `.tmp` 再 rename。

## 2. 启动流程

1. 解析参数后计算 `state_dir`；
2. 若未传任何**显式状态参数**（`--pan`、`--time`、`--select`、`--ring`、
   `--theme`、`--theme-file`、`--accent`、`--brand`、`--font-*`），读取
   `last.json` 并校验 `ring_mode` / `selected_palace` / `theme_name`；
3. 用快照的主题、`theme_text`、五族字体创建 Application / Theme / Engine；
4. 用快照初始化 `ViewState`，随后按正常流程排盘、重建 Scene；
5. 字体不可用时回退默认字体（记录日志），其余状态仍可恢复；
6. 坏 JSON / 字段非法直接忽略，不阻塞启动。

## 3. 退出保存

- 正常结束（窗口关闭、`--quit-after-ms`）在 `Application::run` 返回后写
  `last.json`；
- `--selftest` / `--screenshot` 不自动恢复也不自动保存；
- 显式状态参数的启动跳过恢复，但退出仍会把当前状态写回 `last.json`；
- 自动保存没有额外弹层或提示，只写本地文件。

## 4. 测试与边界

- `scripts/last_state_smoke.py`：
  - 第一次启动改盘型 / 选中宫 / 主题 / 中文字体，退出后检查 `last.json`；
  - 第二次启动断言盘型、选中宫、主题键与字体键在历史快照中恢复；
  - 第三次启动带 `--pan 1 --time ...`，断言不恢复旧盘型。
- `lap_smoke.py`、`atspi_smoke.py`、`lap_events.py` 改用临时 `--state-dir`，
  避免测试污染真实状态。
- 边界：不做自动保存防抖，只在正常退出写一次；崩溃不会保存；没有多实例锁；
  不存在跨设备同步（仍由 `HistorySource` / 服务端负责）。
