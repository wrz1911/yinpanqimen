# libliui rich runs（按 span 指定 TextRole）采用记录（B-717）

> 日期：2026-12-21。libliui 提交：`8e7fe0b`（`feat(xun): 支持按 span
> 指定 TextRole 的富文本 runs`）。承接
> [`LIBLIUI-2026-12-21.md`](LIBLIUI-2026-12-21.md)。

## 1. 缺口与结论

USAGE-NOTES 的 X-04 记录：`Node` 只有一个文本样式，盘面逐字五行色只能拆成
多个 text 节点，九宫因此约 300 节点。B-709 先给了只改颜色的 span；B-717
把 span 扩展为真正的 run：

- `TextSpan`：`text` + 可选 `text_color` + 可选 `text_role`；
- 每个 span 解析成独立 `core::TextStyle`；
- `SolvedNode::text_spans` 输出文本、颜色、`text_role` 和解析后的 `style`；
- 测量、行盒、绘制、hit、caret、selection 都使用同一组 runs；
- 基础 `text_scale` 仍按比例作用于各 span；
- 省略号显示和 `shrink_text` 仍回退基础样式；catalog 记录
  `rich_runs_ellipsis_or_shrink_fallback`（B-717 的限制，不是隐式变化）。

## 2. 应用侧改动

`src/scene.cpp` 的 `pillar()`（顶部四柱）从"row + 每个字一个 text 节点"
改成一个 rich-runs text 节点：

- 每个汉字仍是独立的 `TextSpan`，保留各自五行色；
- 字与字之间用空格 span 近似原来的 3px 间距；
- 原来的 `top.pillar.N.chars.<i>` 子节点不再存在，`top.pillar.N.chars`
  仍保留稳定 id；
- 其余文本节点不变；盘面宫内的天盘干 / 地盘干仍按字拆节点，因为它们的
  `board.palace.N.heaven.chars.<i>` / `earth.chars.<i>` 是术语命中的稳定
  入口，不能用单个 span 覆盖。

这是应用第一次实际使用完整 rich runs（颜色 + span 几何）；同时仍保留
`spans` 只改颜色的兼容用法。

## 3. 验证

```sh
cmake --build build -j 4
./build/yinpanqimen --selftest --quit-after-ms 25000
python3 scripts/lap_smoke.py
```

- 应用重建通过；
- `--selftest`：`selftest PASS`，渲染 70 帧；
- `lap_smoke.py`：30 项 PASS，含 2244×1434 截图；
- 截图检查：顶部四柱的五行色和间距保持正常；
- libliui 侧：`core.xun`、`core.xun_draw`、`core.xun_json`、ABI 与 API 索引测试
  通过；`core.xun` 覆盖 caption/display 两种 span 的字号差与 caret，JSON 覆盖
  `text_role` 解析和 `style` 输出。

## 4. 仍未完成

- 省略号模式不保留逐 span 样式；长文本截断仍按基础样式显示。
- `shrink_text` 与 rich runs 不能同时生效；文本自动缩小仍按基础样式。
- 盘面天盘干 / 地盘干仍保留逐字节点，因为术语命中依赖 `.chars.<i>` id；
  如果以后引入点击 span 的字符索引，可以再合并。
- 字体族、ui 控件互通、Scene 自动动画值通道、LAP 宿主项仍未做。

## 5. 相关记录

- [`LIBLIUI-2026-12-21.md`](LIBLIUI-2026-12-21.md)：总复验表；
- [`LIBLIUI-2026-12-21-THEME.md`](LIBLIUI-2026-12-21-THEME.md)：B-716；
- [`USAGE-NOTES.md`](USAGE-NOTES.md)：X-04 历史与当前状态；
- [`DEVLOG.md`](DEVLOG.md)：第 24 轮。
