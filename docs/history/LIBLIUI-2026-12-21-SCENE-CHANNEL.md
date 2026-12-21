# libliui Scene 动画值通道采用记录（B-730）

> 日期：2026-12-21。libliui 提交：`3252d67`（`feat(xun): 增加 Scene 动画值通道`）。
> 前置：[`LIBLIUI-2026-12-21-UI-MEASURE.md`](LIBLIUI-2026-12-21-UI-MEASURE.md)。

## 1. 缺口与结论

X-14 之前只有宿主拥有的 `ui::AnimatedValue` 与 `ColorMix` 字面量；节点
Style 不能按名字读取 Scene 级动画通道。

B-730 增加：

- `Scene::animations`：`unordered_map<string, ui::AnimatedValue>`；
- `Style::opacity_channel`：按名读取 opacity；
- `ColorMix::amount_channel`：按名读取混合比例，覆盖字面量 `amount`；
- 通道缺失发 `animation_channel_missing`（diagnostics 34）并回退；
- JSON/schema/cache/merge 同步；feature 增 `scene_animation_channel`（60）。

通道由宿主推进；Scene 仍由宿主构造/重建。这不是自动时钟。

## 2. 应用侧改动

`build_scene` 在返回前把当前值 snap 进 `scene.animations`：

```cpp
scene.animations["board.fade"].snap(1.0f - view.board_fade);
for (...)
    scene.animations["nav.select." + mode].snap(
        view.nav_anim[index].select.value());
```

节点侧改为引用：

- 盘面淡入层：`Style::opacity_channel = "board.fade"`；
- 主导航文字混合：`ColorMix::amount_channel = "nav.select.<mode>"`。

字面量 opacity/amount 仍保留为回退值。求解仍为 0 diagnostics。

## 3. 验证

- 应用重建通过；默认 `--selftest` PASS（70 帧，xun 0 diagnostics）；
- `scripts/lap_smoke.py` 30 项 PASS；
- 截图正常；
- libliui `core.xun`/`core.xun_json` 覆盖通道驱动、解析与缺失诊断；
  ABI/API 测试通过。

## 4. 边界

- 通道值由宿主推进，Scene 仍每帧重建；没有求解器自带时钟；
- 只有 opacity 与 ColorMix amount 有通道引用，其他数值属性未接；
- 通道名不参与 JSON 序列化，`Scene::animations` 只在 C++ 值上传递。

## 5. 相关记录

- [`LIBLIUI-2026-12-21-UI-MEASURE.md`](LIBLIUI-2026-12-21-UI-MEASURE.md)：B-729；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：X-14；
- [`DEVLOG.md`](../DEVLOG.md)：第 38 轮。
