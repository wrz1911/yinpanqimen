# grid style.fill 内容盒修正记录（B-724）

> 日期：2026-12-21。libliui 提交：`cb98864`（`fix(xun): grid 填充使用内容盒`）。
> 前置：[`LIBLIUI-2026-12-21-POPUP.md`](LIBLIUI-2026-12-21-POPUP.md)。

## 1. 缺口与结论

X-05 记录：`Kind::grid` 的 `Style::fill` 画到 padding，盘面外带只能由
`ypq.board.marks` 再盖回底色。

B-724 修改 libliui 的绘制语义：

- `Kind::grid` 的 `Style::fill` 只覆盖 `SolvedNode.content`（去掉 padding）；
- `column` / `overlay` / card 等其他容器继续覆盖整个 box；
- border、radius、文本绘制不变；
- 不改变布局、JSON 或 ABI。

## 2. 应用侧

应用不需要改 Scene 结构：`board.grid` 仍设置 `Style::fill = line` 和
padding band，`ypq.board.marks` 仍负责画盘外带和暗干/驿马。区别只是：

- 之前 grid fill 先铺满整块，marks 再把 band 盖回背景混色；
- 现在 grid fill 只铺内容盒，band 由 marks 直接画。

验证截图检查：盘面、九宫线、外带仍正常；截图 hash 因 band 绘制来源变化
而改变（同尺寸、视觉正常）。`--selftest` 与 `lap_smoke.py` 均通过。

## 3. 验证

- libliui：`core.xun_draw` 新增断言，200×120 + padding 10 的 grid fill
  prim rect 为 `(10,10,180,100)`；Debug 8 项相关测试通过；
- yinpanqimen：重建通过；`--selftest` PASS（70 帧）；`scripts/lap_smoke.py`
  30 项 PASS；普通截图检查正常。

## 4. 仍未完成

- X-14 自动动画值通道；
- 每节点字体 face、Theme 新增 token/主题文件、LAP 宿主侧项。

## 5. 相关记录

- [`LIBLIUI-2026-12-21-POPUP.md`](LIBLIUI-2026-12-21-POPUP.md)：上一轮；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：X-05；
- [`DEVLOG.md`](../DEVLOG.md)：第 32 轮。
