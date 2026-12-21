# libliui 动画原语公开后的采用记录（B-715）

> 日期：2026-12-21。libliui 提交：`9766e4f`（`feat(ui): 公开
> Bezier/Spring/ease 动画原语`）。承接
> [`LIBLIUI-2026-12-21.md`](LIBLIUI-2026-12-21.md)。

## 1. 缺口与结论

`docs/FRAMEWORK-NOTES.md` 的 X-10 / X-14 写过：巽为风没有动画原语，
过渡只能由宿主逐帧重建 Scene；应用为此在 `src/motion.hpp` 复制了一份
Bezier / Spring 实现。

libliui B-715 把同一套数学原语公开为 header-only 的
`include/libliui/ui/motion.hpp`：

- `libliui::ui::Bezier`（CSS cubic-bezier）；
- `libliui::ui::Spring`（含 `settled()`）；
- `libliui::ui::ease`（standard / emphasized / exit / linear）。

这不是状态化动画引擎：Scene 的节点值仍由宿主按帧写入，仍然没有
"场景自己持有目标值并自动插值"的通道。`Style` 里的颜色仍走 ThemeColor
枚举，不能直接变成两个颜色的插值结果。

## 2. 应用侧改动

- `src/motion.hpp` 不再保留自己的一份 Bezier / Spring 实现；
  改为包含 `libliui/ui/motion.hpp`，用 `using`/namespace alias 暴露给
  现有代码；
- 应用自己的 `motion::pace` 常量（snap / quick / steady / glide / arrive）
  仍留在 yinpanqimen，属于本应用节奏，不上升为框架契约；
- 动画帧泵、`ViewState` 的弹簧表、逐帧 `solve` 与 `draw_plan` 都不变；
  没有引入全局状态、后台线程或新协议。

这样，应用只保留"什么时候推进、推进哪个值"的宿主逻辑；曲线与弹簧的
数值行为由公开原语统一。

## 3. 验证

```sh
cmake --build build -j 4
./build/yinpanqimen --selftest --quit-after-ms 25000
python3 scripts/lap_smoke.py
```

- 编译通过；
- `--selftest`：`selftest PASS`，渲染 70 帧；
- `lap_smoke.py`：30 项 PASS，含 2244×1434 截图；
- libliui 侧：`ui.core_state`（Debug/Release）、`core.llm_api_index`、
  `ui.abi_symbols`、`ui.abi_headers` 通过；文档链接检查 126 文件 /
  864 链接 / 0 缺失。

## 4. 仍未完成

- **X-14 剩余部分**：Scene 节点没有自动动画值通道，`Style` 不能表达颜色
  插值。当前 yinpanqimen 仍用"反馈层 leaf + 弹簧值写进 opacity"和
  "普通 / 强调两层文字"绕行。
- 应用尚未把 `text_align`、颜色 span、`aspect`、`shrink_text` 等已公开
  能力接入实际布局；这些仍按"框架已提供、应用未采用"记录。
- LAP 的 `time.control` 仍未接到应用的动画时钟；`render.snapshot` 的缓存
  帧语义仍按旧办法验证。

## 5. 相关记录

- [`LIBLIUI-2026-12-21.md`](LIBLIUI-2026-12-21.md)：B-703…B-714 的总表；
- [`FRAMEWORK-NOTES.md`](../FRAMEWORK-NOTES.md)：缺口清单与当前状态；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：X-10 / X-14 的历史现象与建议；
- [`DEVLOG.md`](../DEVLOG.md)：第 22 轮的变更与验证。
