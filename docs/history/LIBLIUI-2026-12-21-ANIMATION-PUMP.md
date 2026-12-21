# 动画帧泵与诊断不变量（P0/P1）采用记录

> 日期：2026-12-21。libliui 基线：B-734 `2f21423`（scroll 动画通道）。
> 前置：
> [`LIBLIUI-2026-12-21-PERSISTENT-CHANNELS.md`](LIBLIUI-2026-12-21-PERSISTENT-CHANNELS.md)。

## P0：Scene 动画帧泵

### 改了什么

- `fx_hover` / `fx_press` / 选中边框改用 `opacity_channel`；
- 关闭按钮文字改用 `text_mix.amount_channel`，不再按 `hover_of > 0.5` 重建；
- 术语弹层渐隐节点统一引用 `popup.fade`；
- 导航指示条引用 `nav.select.*`；
- 侧栏滚动引用 B-734 的 `Layout::scroll_y_channel`（`side.scroll`）；
- `seed_scene_channels` 为缺少现值的通道补字面量，重建不覆盖已有通道；
- 主循环把“需要重建”和“需要下一帧”分开：
  - 动画帧默认只推进通道并重新 solve；
  - 仅导航指示条出现/消失、弹层移除、窗口宽度变化等结构变化设置
    `needs_rebuild`。
- `--stats` 增加 `rebuilds A/B needs` 计数。

### 验证

- 无交互启动（只有盘面淡入动画）：
  - 12 帧，`rebuilds 1/0 needs`；
  - 说明纯动画帧没有触发重建。
- `--selftest --stats`：
  - 70 帧，`rebuilds 65/7 needs`；
  - 65 次总重建中只有 7 次来自 `needs_rebuild`，其余是 selftest 注入的
    点击/键盘/滚动等显式状态变更。
- 默认 `--selftest` PASS，xun 0 diagnostics；
- `--pan 1 --select 4` 截图 0 diagnostics；
- `scripts/lap_smoke.py` 30 项 PASS。

### 边界

- 宿主仍推进弹簧/时间曲线；没有求解器自动时钟；
- 导航指示条存在性仍依赖 `select` 阈值，跨阈值时会重建一次；
- 弹层移除和窗口尺寸变化仍重建。

## P1：应用诊断不变量

`--selftest` 启动时增加一个纯 Scene 诊断矩阵：

- 选中宫 0..9（含默认）；
- 术语弹层；
- 每个状态都构造 `build_scene`、补通道、`engine->solve`，要求
  `diagnostics.empty()`。

这组检查会直接抓住选中宫重复 ID、缺失动画通道等应用层问题。验证结果：
11 项“场景诊断”全部通过；默认 selftest 仍 PASS（70 帧）。

## 相关提交

- libliui `2f21423 feat(xun): scroll 偏移支持 Scene 动画通道`；
- yinpanqimen 本次提交包含 P0/P1 与文档。

## 相关记录

- [`LIBLIUI-2026-12-21-PERSISTENT-CHANNELS.md`](LIBLIUI-2026-12-21-PERSISTENT-CHANNELS.md)；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：X-14；
- [`DEVLOG.md`](../DEVLOG.md)：第 43 轮。
