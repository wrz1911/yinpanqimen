# libliui xun custom leaf → ui::Canvas 桥接采用记录（B-721）

> 日期：2026-12-21。libliui 提交：`3b7235e`（`feat(core): 增加
> Canvas::from_native 帧内桥接`）。前置：
> [`LIBLIUI-2026-12-21-THEME-TOKENS.md`](LIBLIUI-2026-12-21-THEME-TOKENS.md)。

## 1. 缺口与结论

USAGE-NOTES L-03 / FRAMEWORK-NOTES 记录：巽为风的 custom leaf 只拿原始
`libliui_core_canvas*`，`ui::*` 控件需要 C++ `core::Canvas` / `ui::Canvas`
包装，二者无法直接互通。

B-721 增加 `core::Canvas::from_native(libliui_core_canvas*)`：

- 返回帧内非拥有的 `core::Canvas` 视图；
- 可在 custom leaf 回调里构造 `ui::Canvas`，然后调用 `ui::*` 控件绘制；
- 不改变 C ABI，不把 ui 控件树塞进 xun Scene 节点模型；
- 仍需调用方在帧内保证原始画布和图例/主题的生命周期。

这解决的是"leaf 内能否调用 ui::* 绘制"；仍然没有 ui 控件的 Scene 节点、
测量/命中接入或自动控件树。

## 2. 应用侧改动

`src/leaves.cpp` 的 `draw_hairline` 过去直接读 `theme.line` 并调用
`libliui_core_canvas_draw_hairline`；现在：

```cpp
core::Canvas base = core::Canvas::from_native(canvas);
const ui::Canvas view{base, theme};
const auto result = view.draw_separator(rect);
```

这是 `ypq.hairline` 叶子的实际路径；工具栏分隔线等现在走 `ui::Canvas`。

## 3. 验证

```sh
cmake --build build -j 4
./build/yinpanqimen --selftest --quit-after-ms 25000
python3 scripts/lap_smoke.py
```

- 应用重建通过；`--selftest` PASS（70 帧）；`scripts/lap_smoke.py` 30 项
  PASS；
- libliui `core.xun_draw` 覆盖原始句柄往返；Debug 8 项与文档检查通过；
- 不改变 C ABI，不新增运行时或协议。

## 4. 仍未完成

- ui 控件仍未成为 Scene 节点，测量/命中/World 投影仍不经过 ui 控件；
- 字体族公开入口、Scene 自动动画值通道、LAP `time.control` 等仍未做。

## 5. 相关记录

- [`LIBLIUI-2026-12-21-THEME-TOKENS.md`](LIBLIUI-2026-12-21-THEME-TOKENS.md)：B-720；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：L-03；
- [`DEVLOG.md`](../DEVLOG.md)：第 28 轮。
