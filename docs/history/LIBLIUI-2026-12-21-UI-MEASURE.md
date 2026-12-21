# libliui UI button 自动测量采用记录（B-729）

> 日期：2026-12-21。libliui 提交：`16c90c9`（`feat(ui): UI button 通过
> 文本上下文自动测量`）。前置：
> [`LIBLIUI-2026-12-21-UI-NODE.md`](LIBLIUI-2026-12-21-UI-NODE.md)。

## 1. 缺口与结论

B-728 的 `Kind::ui` 只能显式尺寸，不能使用 `ui::measure_button` 的 hug
尺寸。B-729 增加：

- 公开 `libliui_core_text_context_canvas`，返回文本上下文内的测量画布；
- xun `Kind::ui` 的 `ui="button"` 用该画布与当前 Theme 构造临时
  `ui::Canvas`，调用 `ui::measure_button`；
- 宽或高未定时用测量值补齐；其他 UI 控件仍要求显式尺寸；
- 仍不持有全局状态，测量在 `solve` 内完成。

## 2. 应用侧改动

历史按钮从固定 48 宽改为 Hug 宽：

```cpp
history.ui = "button";
history.text = "历史";
history.layout.width = SizeSpec::hug();
history.layout.height = SizeSpec::fixed(Length::px(28.0f));
```

`ui::measure_button` 以高度 28 测出按钮宽，工具栏布局自动使用该宽度；
draw 仍由 `register_leaves` 的 `"button"` 回调调用 `ui::draw_button`。

## 3. 验证

- 应用重建通过；默认 `--selftest` PASS（70 帧，历史按钮点击通过）；
- `scripts/lap_smoke.py` 30 项 PASS；
- 截图确认历史按钮与其他 chip 对齐，宽度由 UI 测量得出；
- libliui `core.xun`、`core.xun_json`、ABI/API 测试通过。

## 4. 边界

- 只有 `ui="button"` 自动测量；chip/card/其他控件仍需显式尺寸；
- UI 节点仍没有自动从 ui 控件生成 Scene 子结构；
- Scene 自动动画时钟未做。

## 5. 相关记录

- [`LIBLIUI-2026-12-21-UI-NODE.md`](LIBLIUI-2026-12-21-UI-NODE.md)：B-728；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：L-03；
- [`DEVLOG.md`](../DEVLOG.md)：第 37 轮。
