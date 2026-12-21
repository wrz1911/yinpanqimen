# libliui Theme 全 token 覆盖记录（B-720）

> 日期：2026-12-21。libliui 提交：d896be1（`feat(ui): 覆盖全部
> Theme 颜色与度量 token`）。前置：
> [`LIBLIUI-2026-12-21-THEME.md`](LIBLIUI-2026-12-21-THEME.md)。

## 1. 缺口与结论

B-716 的 `with_color` 只允许覆盖基础颜色；`on_accent`、`faint`、`line`、
`surface_edge`、`fill` 是派生 token，写入返回 `UNSUPPORTED`；也没有
`with_metric` 入口。

B-720 补齐：

- 内部 Theme 为五个派生 token 增加可选覆盖值；未覆盖时仍按原策略计算；
- `with_color` 接受全部 22 个颜色 token；
- 新增 `libliui_ui_theme_with_metric` / `Theme::with_metric`，覆盖字号、
  圆角、motion、focus ring、contrast boost、字段比例和 padding 共 10 个度量；
- 颜色分量要求有限且位于 `[0,1]`；度量要求有限且非负；
- 主题句柄仍不可变：源主题不变，返回独立新句柄；
- 不新增 token、不引入主题文件格式或全局主题注册表。

## 2. 应用侧

本轮应用没有新增使用点；现有 `--accent` 继续走 `Theme::with_color`。
Theme 的派生 token 覆盖和 metric 覆盖供后续需要自定义主题的宿主使用。

## 3. 验证

- libliui：`ui.theme_c`、`ui.theme_cpp`、`ui.abi_symbols`、
  `ui.abi_headers`、`core.llm_api_index` 通过；
- C 测试覆盖派生 `faint`、自定义 `radius`、源主题不变和负 metric 拒绝；
- C++ 测试覆盖派生颜色与 `with_metric`；
- 应用用最新头重建通过，`--selftest` PASS（70 帧），`lap_smoke.py` 30 项
  PASS（本轮无应用改动，仍复验）。

## 4. 仍未完成

- 不能新增自定义 color token 名称，也不能从空主题开始；
- 主题文件、多套命名主题、主题编辑器仍不做；
- 字体族、ui 控件互通、Scene 自动动画值通道仍未做。

## 5. 相关记录

- [`LIBLIUI-2026-12-21-THEME.md`](LIBLIUI-2026-12-21-THEME.md)：B-716；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：L-01；
- [`DEVLOG.md`](../DEVLOG.md)：第 27 轮。
