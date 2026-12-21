# libliui 主题颜色覆盖后的采用记录（B-716）

> 日期：2026-12-21。libliui 提交：`c68adcb`（`feat(ui): 支持派生自定义主题颜色`）。
> 承接 [`LIBLIUI-2026-12-21.md`](LIBLIUI-2026-12-21.md) 与
> [`LIBLIUI-2026-12-21-MOTION.md`](LIBLIUI-2026-12-21-MOTION.md)。

## 1. 缺口与结论

USAGE-NOTES 的 L-01 / FRAMEWORK-NOTES 的 Theme 条目记录：公开主题只有
`create` / `high_contrast` / `color` / `metric`，没有写入口；22 个语义色之外
的颜色只能在 leaf 里自己画，深浅两套都要维护。

libliui B-716 增加了：

- C ABI：`libliui_ui_theme_with_color(theme, token, color, &out)`
- C++：`Theme::with_color(ThemeColor, core::Color)`

语义：

- 从现有主题复制并覆盖**一个基础颜色 token**，源主题不变，返回独立新句柄；
- 可写的是 `bg` / `surface` / `elevated` / `border` / `text` / `text_dim` /
  `accent` / `danger` / `hover` / `press` / `shadow` / `focus_ring` 和五个
  五行色；
- `on_accent` / `faint` / `line` / `surface_edge` / `fill` 是派生 token，
  仍由基础 token 计算；直接写它们返回 `LIBLIUI_RESULT_UNSUPPORTED`；
- 颜色分量必须为四个有限且位于 `[0,1]` 的 float；
- 不改内置 Light / Dark 的取值，不引入主题文件格式或全局主题注册表。

## 2. 应用侧改动

新增 `--accent #RRGGBB` 命令行选项：

- 解析 6 位十六进制颜色；
- 初始主题与主题切换都通过 `Theme::with_color(ThemeColor::accent, ...)`
  派生自定义 accent；
- 只影响主题的 accent 及依赖它的派生色（例如 `on_accent` 的计算），
  其他颜色仍沿用 Light / Dark；
- 不给默认视觉换色；不传选项时行为完全不变；
- 非法值在参数解析阶段报 `--accent expects #RRGGBB` 并退出。

使用：

```sh
./build/yinpanqimen --pan 1 --select 4 --accent '#ff7a1a' \
  --screenshot /tmp/out.png --quit-after-ms 8000
```

## 3. 验证

```sh
cmake --build build -j 4
./build/yinpanqimen --selftest --quit-after-ms 25000
./build/yinpanqimen --selftest --accent '#ff7a1a' --quit-after-ms 25000
python3 scripts/lap_smoke.py
```

- 应用编译通过；
- 普通与自定义 accent 的 `--selftest` 均为 `selftest PASS`（70 帧）；
- `lap_smoke.py` 30 项 PASS，含 2244×1434 截图；
- libliui 侧：`ui.theme_c`、`ui.theme_cpp`、`ui.abi_symbols`、
  `ui.abi_headers`、`core.llm_api_index` 通过；
- `--accent bad` 返回 `--accent expects #RRGGBB`；
- 检查了自定义 accent 截图，选中边框与 accent 文字确实随主题变化。

## 4. 仍未完成

- 派生 token（`faint` / `line` / `surface_edge` / `fill` / `on_accent`）
  不能独立覆盖；它们继续由基础色和对比度策略计算。
- 没有主题文件、主题编辑器、多套命名主题或主题市场；不支持从空主题开始。
- 字体族公开入口仍未实现（L-02）。
- 其余缺口（完整 rich runs、Scene 动画值通道、ui 控件互通）仍按
  FRAMEWORK-NOTES / USAGE-NOTES 的旧状态记录。

## 5. 相关记录

- [`LIBLIUI-2026-12-21.md`](LIBLIUI-2026-12-21.md)：B-703…B-714 总表；
- [`LIBLIUI-2026-12-21-MOTION.md`](LIBLIUI-2026-12-21-MOTION.md)：B-715
  动画原语；
- [`FRAMEWORK-NOTES.md`](../FRAMEWORK-NOTES.md)：L-01 当前状态；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：L-01 历史现象；
- [`DEVLOG.md`](../DEVLOG.md)：第 23 轮。
