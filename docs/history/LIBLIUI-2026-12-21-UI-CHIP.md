# libliui UI chip 自动测量采用记录（B-732）

> 日期：2026-12-21。libliui 提交：`e0135a0`（
> `feat(ui): UI chip 通过文本上下文自动测量`）。前置：
> [`LIBLIUI-2026-12-21-UI-MEASURE.md`](LIBLIUI-2026-12-21-UI-MEASURE.md)。

## 1. 缺口与结论

B-729 只让 `ui="button"` 自动测量；常见 chip 仍需显式宽度。B-732 用同一
条文本上下文画布桥接，在 `Kind::ui` 的 `ui="chip"` 上调用
`ui::measure_chip`，未定轴吸收测量值。其他 UI 控件仍需显式尺寸。

## 2. 应用侧改动

`register_leaves` 增加 `"chip"` UI 回调（`ui::draw_chip`）；工具栏存盘按钮
改为：

```cpp
Node save = make_node("ctl.action.save", Kind::ui);
save.ui = "chip";
save.text = "存盘";
save.layout.width = SizeSpec::hug();
save.layout.height = SizeSpec::fixed(Length::px(28.0f));
```

按钮 id、命中与 selftest 路径不变。UI chip 的 hover/pressed 仍从
`ViewState` 读取。

## 3. 验证

- 应用重建通过；默认 `--selftest` PASS（70 帧，0 diagnostics）；
- `scripts/lap_smoke.py` 30 项 PASS；
- 截图确认存盘按钮与工具栏其他 chip 对齐；
- libliui `core.xun`、ABI/API 测试通过。

## 4. 边界

- 自动测量仍只覆盖 button / chip；
- `SolvedNode` 未暴露 `State::selected`，应用 chip 的 selected 暂为 false；
- 多套命名主题未做。

## 5. 相关记录

- [`LIBLIUI-2026-12-21-UI-MEASURE.md`](LIBLIUI-2026-12-21-UI-MEASURE.md)：B-729；
- [`DEVLOG.md`](../DEVLOG.md)：第 41 轮。
