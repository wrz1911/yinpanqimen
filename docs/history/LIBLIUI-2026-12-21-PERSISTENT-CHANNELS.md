# Scene 动画通道持久化与选中宫位 ID 修正采用记录

> 日期：2026-12-21。libliui 基线：B-731 `a2b5cf6`
> （`AnimatedValue` 默认响应与 `Scene::advance`）。前置：
> [`LIBLIUI-2026-12-21-MOTION-DEFAULTS.md`](LIBLIUI-2026-12-21-MOTION-DEFAULTS.md)。

## 1. Scene 通道持久化

之前 `build_scene` 每次重建都把 `nav.select.*` 从 `ViewState` snap 进
`Scene::animations`，应用没有真正使用 `Scene::advance`。

现在：

- `rebuild()` 在重新构建 Scene 前保存旧 `scene.animations`，构建后把旧通道
  合并回来，因此导航通道跨重建保留；
- `build_scene` 不再 snap `nav.select.*`，只保留节点上的
  `ColorMix::amount_channel` 引用；
- 每帧在设置所有导航目标后调用一次 `scene.advance(dt)`；
- 推进后把 `nav.select.*` 写回 `view.nav_anim[index].select`，供仍读
  `ViewState` 的导航指示条/背景 leaf 使用；
- `board.fade` 仍由 `build_scene` 按宿主时间曲线 snap，不改成弹簧。

结果：导航标签的 ColorMix 与指示条/背景共享同一份 Scene 通道值，重建不再
重置动画速度。

## 2. 选中宫位重复节点 ID 修正

选中宫位时，关系角标 holder 使用 `board.palace.N.row1.r`，与
`palace_line` 右侧槽的 `board.palace.N.row1.r` 冲突，求解出现 duplicate id。
holder 改为 `board.palace.N.row1.extra`，子行改为
`board.palace.N.row1.extra.row`。视觉不变；`--pan 1 --select 4` 现为
0 diagnostics。

## 3. 验证

- 应用重建通过；
- 默认 `--selftest` PASS（70 帧，xun 0 diagnostics）；
- `--pan 1 --select 4` 截图成功，xun 0 diagnostics（此前 3 个 duplicate id）；
- `scripts/lap_smoke.py` 30 项 PASS；
- 截图确认选中宫的“本/先/后”角标与选中边框仍显示。

## 4. 边界

- 只有 `nav.select.*` 使用持久 Scene 通道；`board.fade` 仍是宿主时间曲线；
- Scene 仍由宿主按帧重建，没有求解器自动时钟；
- 宿主导航 hover/按下仍来自 `ViewState`，没有迁移到 Scene。

## 5. 相关记录

- [`LIBLIUI-2026-12-21-SCENE-CHANNEL.md`](LIBLIUI-2026-12-21-SCENE-CHANNEL.md)：B-730；
- [`DEVLOG.md`](../DEVLOG.md)：第 40 轮。
