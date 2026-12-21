# libliui Style ColorMix 采用记录（B-719）

> 日期：2026-12-21。libliui 提交：`10da9bf`（`feat(xun): 增加 Style
> ColorMix 颜色插值`）。前置：
> [`LIBLIUI-2026-12-21-RICH-EDGE.md`](LIBLIUI-2026-12-21-RICH-EDGE.md)。

## 1. 缺口与结论

FRAMEWORK-NOTES / USAGE-NOTES 的 X-14 记录：巽为风没有自动动画值通道，
`Style` 也表达不了颜色插值。应用为了导航选中文字，曾叠两层 text（普通色和
强调色，强调层 opacity=选中进度）。

B-719 增加纯值的颜色插值：

```cpp
label.style.text_mix = xun::ColorMix{
    .from = ui::ThemeColor::text,
    .to = ui::ThemeColor::accent,
    .amount = select,
};
```

- `text_mix` / `fill_mix` / `border_mix` 各自是
  `ColorMix{from, to, amount}`；
- 引擎按线性 sRGB 插值两个主题 token，把结果放进 ResolvedStyle；
- `amount` 必须是有限值且位于 `[0,1]`，否则产生 `color_mix_invalid`
  warning；
- mix 存在时优先于对应颜色 token；
- 宿主仍按帧把弹簧进度写进 `amount`，Scene 仍是纯值；没有自动动画引擎或
  全局状态。

这解决的是"Style 无法表达颜色插值"，不等于"Scene 自动持有目标值并插值"。
X-14 的自动值通道仍未实现。

## 2. 应用侧改动

`src/scene.cpp` 的 `make_nav` 删除普通 / 强调两层文字：

- 每个非紧凑导航项只有一个 `text` 节点；
- `text_color` 仍来自主题正文色；
- `text_mix` 从正文色向 accent 插值，`amount` 是 `nav_anim.select` 弹簧值；
- 视觉上选中时文字直接过渡到 accent，不再叠一层节点。

## 3. 验证

```sh
cmake --build build -j 4
./build/yinpanqimen --selftest --quit-after-ms 25000
python3 scripts/lap_smoke.py
```

- 应用重建通过；`--selftest` PASS（70 帧）；`scripts/lap_smoke.py` 30 项
  PASS；
- 截图检查：左侧导航选中项文字显示 accent 混色，其余项为正文色；
- libliui 侧 `core.xun`、`core.xun_draw`、`core.xun_json`、ABI/API 测试通过；
  `core.xun` 覆盖 0.5 混合后的红蓝分量与越界诊断，JSON 覆盖 `text_mix`
  解析/输出；feature 增 `color_mix`（56），diagnostics 增
  `color_mix_invalid`（29）。

## 4. 仍未完成

- Scene 仍没有自动动画值通道；宿主仍逐帧重建 Scene。
- 字体族公开入口、ui 控件互通、Theme 派生 token、LAP 宿主项仍未做。
- ColorMix 只支持两个主题 token 的线性 sRGB 插值；不支持任意直接颜色或
  多段颜色梯度。

## 5. 相关记录

- [`LIBLIUI-2026-12-21-RICH-EDGE.md`](LIBLIUI-2026-12-21-RICH-EDGE.md)：B-718；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：X-14；
- [`DEVLOG.md`](../DEVLOG.md)：第 26 轮。
