# 本地存盘 / 历史 / 导出（第 47–48 轮）

> 日期：2026-12-21。应用侧本地后端的最小实现；前置：
> [`LIBLIUI-2026-12-21-LAP-HOST-ONLY.md`](LIBLIUI-2026-12-21-LAP-HOST-ONLY.md)。

## 1. 落盘格式与目录

`src/history.hpp` / `src/history.cpp` 新增 `HistoryStore`：

- 目录：`--state-dir PATH/history`；未传时用
  `XDG_STATE_HOME/yinpanqimen` 或 `~/.local/state/yinpanqimen`；
- 一条记录一个 `<UTC 时间戳>.json`；
- 版本 `version = 1`；
- 内容：排盘请求全字段、`jinkou_difen`、`rotation`、`ring_mode`、三个显示开关、
  `selected_palace`、`side_scroll`、`theme_name`、`dark`、`theme_text`；
- 主题保存完整 `theme_to_text`，恢复时不依赖原主题文件路径；
- `HistoryStore::list` 按 `saved_at` 倒序；坏文件 / 未知版本跳过；
- 保存先写 `.json.tmp` 再 rename；删除 / 读取前校验 id 只含安全字符。

## 2. 接入

- `ctl.action.save`：写入当前快照（标题为日期的盘型，如“2026-09-23 14:00:00 刻盘”）；
- `ctl.action.history`：打开历史弹层，列出标题与保存时间；点击标题恢复、点击“删除”移除；
- `ctl.action.export`：在下一帧通过 `Window::capture_next` 写出
  `<state-dir>/exports/yinpanqimen-<时间>.png`；
- 恢复会更新 `ViewState`、主题覆盖和 `options`，关闭弹层并重新取盘；
- 新增 `scripts/persistence_smoke.py`，完整走保存两条 → 恢复一条 → 删除另一条 → 导出 PNG。

## 3. 验证

- `python3 scripts/persistence_smoke.py`：`persistence smoke passed`；
- 默认 `--selftest`：36 行 ok，PASS；
- `scripts/lap_smoke.py`：30 项 PASS；
- 手工检查保存 JSON：`version = 1`、`theme_text` 非空、刻盘快照
  `request.pan_type = 2`。

## 4. 第 48 轮补充

- `HistorySource` 抽象 `save` / `list` / `load` / `remove`；`HistoryStore` 是本地
  文件实现，`main` 通过接口引用调用，服务端后端可替换。
- `--export-dir PATH` 分离导出目录；默认使用 `<state-dir>/exports`；
  persistence smoke 使用独立目录。

## 5. 边界

- 这是本地演示后端，不是完整业务服务；没有跨设备同步、撤销栈或导出内容选项；
- 字体设置从第 49 轮起进入快照；恢复走运行时字体切换，见
  [`LIBLIUI-2026-12-21-LIVE-FONTS.md`](LIBLIUI-2026-12-21-LIVE-FONTS.md)；
- 历史弹层没有排序/搜索，坏文件会静默跳过；
- 历史目录与导出目录已分离（`--state-dir` / `--export-dir`）；
- 第 50 轮增加 HTTP + SQLite 服务端实现，见
  [`LIBLIUI-2026-12-21-HTTP-HISTORY.md`](LIBLIUI-2026-12-21-HTTP-HISTORY.md)。
