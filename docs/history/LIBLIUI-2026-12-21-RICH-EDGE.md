# libliui rich runs 省略号 / shrink_text 记录（B-718）

> 日期：2026-12-21。libliui 提交：`693b234`（`feat(xun): rich runs 覆盖
> 省略号与 shrink_text`）。前置：
> [`LIBLIUI-2026-12-21-RICH.md`](LIBLIUI-2026-12-21-RICH.md)。

## 1. 缺口与结论

B-717 让 `TextSpan` 可以带 `text_role`，但留下两个明确边界：

- 省略号显示回退基础样式，逐 span 颜色 / role 丢失；
- `shrink_text` 与 rich runs 不能同时生效。

B-718 补齐：

- 省略号候选按 span 前缀构造 runs，保存 `text_display_spans`；绘制、hit、
  caret、selection 使用显示 span；
- `shrink_text` 对每个候选比例复制并缩放所有 span 的解析样式，保留 role
  和颜色；
- 移除 `rich_runs_ellipsis_or_shrink_fallback`，catalog limitations 恢复为
  2 条。

仍然没有：字体族选择、Scene 自动动画值通道、ui 控件互通、LAP 宿主项。

## 2. 应用侧

本轮应用侧没有新的代码改动。顶部四柱的 rich-runs 方案（B-717）继续使用；
新能力是框架层的完整边界，应用可以在后续需要长文本截断或自动字号时直接
使用。

## 3. 验证

```sh
cmake --build build -j 4
./build/yinpanqimen --selftest --quit-after-ms 25000
python3 scripts/lap_smoke.py
```

- libliui：`core.xun`、`core.xun_draw`、`core.xun_json`、ABI 与 API 索引
  测试通过；`core.xun` 覆盖 rich 省略号显示 span 和 shrink 后 caption span
  缩到 0.25，`core.xun_json` 覆盖 `text_display_spans`；
- 应用重建通过；`--selftest` PASS（70 帧）；`scripts/lap_smoke.py` 30 项
  PASS。

## 4. 相关记录

- [`LIBLIUI-2026-12-21-RICH.md`](LIBLIUI-2026-12-21-RICH.md)：B-717 rich runs；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：X-04；
- [`DEVLOG.md`](../DEVLOG.md)：第 25 轮。
