# 术语弹层改用 layout_exempt 单 Scene 记录

> 日期：2026-12-21。本轮无 libliui 代码改动；前置
> [`LIBLIUI-2026-12-21-ADOPTION.md`](LIBLIUI-2026-12-21-ADOPTION.md)。
> 依赖：B-708 `Node::layout_exempt`（libliui `53d2ec8`）。

## 1. 改动

之前术语弹层是独立的 Scene：

- `popup_scene` 单独 `solve`、单独的 `LayoutCache`、单独的 `Plan`；
- 绘制时主 Plan 之后再次 `draw_plan`；
- 命中时先查 `popup_plan` 再查主 Plan；
- LAP World 投影额外接收 `popup` Plan。

现在：

- `build_scene` 把 `build_term_scene(view).root` 作为主 Scene 根的最后一个
  `layout_exempt` 子节点追加；
- 只有主 `scene` / `plan` / `layout_cache`；
- 弹层随主 Plan 一起 solve、一起绘制、一起命中；
- LAP `AgencyRuntime::sync` 仍能在主 Plan 中找到 `popup.card` /
  `popup.card.close` / `popup.scrim`，因此保留 dialog 与按钮投影。

`build_term_scene` 仍保留为构造弹层根节点的辅助函数。

## 2. 边界与视觉

- 普通窗口（无 `--sheet`）：弹层截图与改动前完全一致（同一 PNG hash）。
- `--sheet`：根节点带内衬 padding；`layout_exempt` 子节点按父内容盒放置，
  所以弹层现在位于衬页内，不再覆盖整窗。截图检查正常，弹层仍居中。
- 弹层仍保留独立树内的滚动状态 `view.term->scroll`；滚动输入继续由宿主更新。

## 3. 验证

- 应用重建通过；`--selftest` PASS（70 帧，含 show_term / dismiss_term）；
- `scripts/lap_smoke.py` 30 项 PASS；
- 普通弹层截图与 `--sheet --term` 截图检查通过；
- libliui B-723 版本重新跑 Debug 8 项相关测试通过；本轮未修改 libliui。

## 4. 仍未完成

- X-05 grid.fill 画到 padding；
- X-14 自动动画值通道；
- 每节点字体 face、LAP 宿主侧项等。

## 5. 相关记录

- [`LIBLIUI-2026-12-21-ADOPTION.md`](LIBLIUI-2026-12-21-ADOPTION.md)：B-723；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：X-12；
- [`DEVLOG.md`](../DEVLOG.md)：第 31 轮。
