# libliui AnimatedValue 值通道采用记录（B-726）

> 日期：2026-12-21。libliui 提交：`891c25c`（`feat(motion): 增加
> AnimatedValue 目标/值通道`）。前置：
> [`LIBLIUI-2026-12-21-FONT-ALT.md`](LIBLIUI-2026-12-21-FONT-ALT.md)。

## 1. 缺口与结论

X-14 记录：没有共享的“目标 + 当前值”动画通道；应用每个弹簧都在
`ViewState` 里手动维护。B-715 公开了 `Spring`，B-719 提供了颜色插值，但
仍然没有一个统一的值对象。

B-726 增加公开 header-only `libliui::ui::AnimatedValue`：

```cpp
ui::AnimatedValue value;
value.target = 1.0;          // 或 set_target(1.0)
value.advance(dt, 0.22, 0.10);
const double current = value.value();
```

- 保存 `Spring`、`target` 和当前值；
- `set_target` 只改目标，`advance(dt, response, bounce)` 推进；
- `snap` 立即到位，`settled` 查询收敛；
- 宿主拥有帧泵；Scene / leaf 仍只读取 `value()`；
- 不引入全局状态、自动时钟或自动动画引擎。

## 2. 应用侧改动

- `ViewState` 的 `NavAnim` / `NodeAnim` 字段从 `motion::Spring` 改为
  `motion::AnimatedValue`；
- 主循环改为 `set_target(...)` 后 `advance(dt, ...)`，收敛判断改为
  `settled()`；
- Scene 生成器、leaf 侧导航反馈改读 `value()`；
- 初始选中项用 `snap(1.0)`，保持首帧位置不变。

## 3. 验证

- libliui：`ui.core_state` 覆盖 `AnimatedValue` 推进到目标并收敛；
  `core.abi_headers` / `core.llm_api_index` 通过；
- yinpanqimen：重建通过；默认 `--selftest` PASS（70 帧）；
  `scripts/lap_smoke.py` 30 项 PASS；导航选中/悬停/按下动画仍正常。

## 4. 仍未完成

- X-14 仍为“部分修”：有值通道与颜色插值，但 Scene 仍由宿主每帧重建，
  没有把目标/进度下放到求解器或自动节点动画。
- Theme 自定义 token/主题文件、ui 控件节点化尚未做。

## 5. 相关记录

- [`LIBLIUI-2026-12-21-FONT-ALT.md`](LIBLIUI-2026-12-21-FONT-ALT.md)：B-725；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：X-14；
- [`DEVLOG.md`](../DEVLOG.md)：第 34 轮。
