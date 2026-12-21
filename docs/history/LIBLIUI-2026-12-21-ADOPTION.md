# libliui 已修能力的应用采用记录（B-723）

> 日期：2026-12-21。libliui 提交：`5da6c31`（`fix(xun): 指明 custom leaf
> 未定界轴`）。前置：
> [`LIBLIUI-2026-12-21-FONTS.md`](LIBLIUI-2026-12-21-FONTS.md)。

## 1. 本轮采用

### X-03 `Style::text_align`

- `make_tool_button` 的标签改为 Fill 宽 + `text_align = center`，不再依赖
  外层 overlay 的 `align_x` 居中；
- `make_window_button` 的字形标签同样改为 Fill 宽 + 居中；
- 视觉不变，命中 id 与布局尺寸不变。

### X-06 `Layout::aspect`

- 术语弹层 `popup.card` 改为固定宽 560、Hug 高、`aspect = 1.4`，由宽度推导
  出 400 高；不再写死 400。

### X-08 custom 诊断

- libliui B-723 修正 `custom_leaf_needs_size`：消息指明明宽 / 高 / 两轴未
  定界，数值改用未定界轴；本轮应用无需改动，X-08 标记已修。

### X-09 头注释漂移

- 已复核 `xun.hpp` 文件头：当前范围已列出 image、LayoutCache、rich runs、
  layout_exempt、custom leaf、image registry 等；未见剩余漂移，X-09 标记
  已复核。

## 2. 验证

- 应用重建通过；`--selftest` PASS（70 帧）；`scripts/lap_smoke.py` 30 项
  PASS；
- 默认截图与 `--term "xing:任"` 截图检查通过：工具栏/窗口按钮文字仍居中，
  弹层卡片仍为 560×400；普通页面截图与改动前一致；
- libliui Debug 8 项相关测试通过；文档链接检查通过。

## 3. 仍未完成

- X-05 grid.fill 画到 padding；
- X-12 弹层仍用独立 Scene（`layout_exempt` 未采用）；
- X-14 自动动画值通道仍未实现（B-715 数学原语 + B-719 ColorMix 已有）；
- X-10 / L-03 / L-04 和 LAP 宿主侧项。

## 4. 相关记录

- [`LIBLIUI-2026-12-21-FONTS.md`](LIBLIUI-2026-12-21-FONTS.md)：B-722；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：X-03 / X-06 / X-08 / X-09；
- [`DEVLOG.md`](../DEVLOG.md)：第 30 轮。
