# libliui AnimatedValue 默认响应与推进采用记录（B-731）

> 日期：2026-12-21。libliui 提交：`a2b5cf6`（`feat(motion): AnimatedValue
> 自带响应并支持 Scene 统一推进`）。前置：
> [`LIBLIUI-2026-12-21-SCENE-CHANNEL.md`](LIBLIUI-2026-12-21-SCENE-CHANNEL.md)。

## 1. 缺口与结论

`ui::AnimatedValue` 过去只保存 Spring/target，每次推进都要显式传
response/bounce；Scene 也没有统一推进入口。

B-731 增加：

- `AnimatedValue::response` / `bounce` 字段（默认 0.22 / 0）；
- 单参 `AnimatedValue::advance(dt)`，使用自带参数；
- `Scene::advance(dt)` 遍历 `Scene::animations` 全部通道；
- feature `scene_animation_advance`（61）。

推进仍由宿主调用；不引入时钟、线程或全局状态。

## 2. 应用侧改动

主循环中的 `NavAnim` / `NodeAnim` 改为先写 response/bounce，再调用单参
advance：

```cpp
anim.select.response = 0.22;
anim.select.bounce = 0.10;
anim.select.advance(dt);
```

`animate == false` 时 response 置 0，仍保持原来的立即落位语义。

应用当前仍由 `ViewState` 推进 `NavAnim`/`NodeAnim`，Scene 通道由
`build_scene` snap；没有改用 `Scene::advance`，也没有求解器时钟。

## 3. 验证

- 应用重建通过；默认 `--selftest` PASS（70 帧）；
- `scripts/lap_smoke.py` 30 项 PASS；
- libliui `core.xun`、`core.xun_json`、`core.xun_draw`、ABI/API 通过。

## 4. 边界

- `Scene::advance` 是框架入口，应用尚未把通道状态持久化到 Scene；
- 没有自动时钟，X-14 仍是“部分修”；
- 其他 UI 控件自动测量与多套命名主题未做。

## 5. 相关记录

- [`LIBLIUI-2026-12-21-SCENE-CHANNEL.md`](LIBLIUI-2026-12-21-SCENE-CHANNEL.md)：B-730；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：X-14；
- [`DEVLOG.md`](../DEVLOG.md)：第 39 轮。
