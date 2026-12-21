# libliui UI 控件节点（Kind::ui）采用记录（B-728）

> 日期：2026-12-21。libliui 提交：`f30309d`（`feat(xun): 增加 Kind::ui 与
> UiRegistry UI 控件节点`）。前置：
> [`LIBLIUI-2026-12-21-THEME-FILE.md`](LIBLIUI-2026-12-21-THEME-FILE.md)。

## 1. 缺口与结论

L-03 的剩余部分是：custom leaf 已能调用 `ui::*`，但 ui 控件仍没有节点身份，
不进入 xun 的布局、命中与 World 投影。

B-728 增加：

- `Kind::ui` 节点；`Node::ui` 保存 `UiRegistry` 控件名；
- `UiRegistry` 由调用方拥有，回调收到 theme-aware `ui::Canvas`；
- `DrawResources::ui` 携带 UI 注册表；
- UI 节点有显式 Fixed/Fill 尺寸、id、box、命中与 World 投影；
- 未登记控件或缺少主题时返回 `UNSUPPORTED`/`INVALID_STATE`；
- 不引入 ui 自身测量：尺寸由 Scene 给出，和 custom leaf 一致。

## 2. 应用侧改动

`register_leaves` 现在同时：

- `resources.ui.set_theme(&theme)`；
- 注册 `"button"` 回调，使用 `ui::draw_button`；
- 回调从 `ViewState` 读取 hovered/pressed id，构造 `ui::ButtonState`。

`make_toolbar` 的 **历史** chip 改成 `Kind::ui`：

```cpp
Node history = make_node("ctl.action.history", Kind::ui);
history.ui = "button";
history.text = "历史";
history.layout.width = SizeSpec::fixed(Length::px(48.0f));
history.layout.height = SizeSpec::fixed(Length::px(28.0f));
```

节点 id 仍是 `ctl.action.history`；点击、World 投影和 selftest 的历史按钮
断言都沿用原路径。其他 chip 暂时仍走 xun + custom leaf。

## 3. 验证

- 应用重建通过；默认 `--selftest` PASS（70 帧，含点击历史）；
- `scripts/lap_smoke.py` 30 项 PASS；
- 截图确认历史按钮渲染为 ui::button，位置与工具栏其它 chip 对齐；
- libliui `core.xun`/`core.xun_draw`/`core.xun_json` 与 ABI/API 测试通过。

## 4. 边界

- UI 节点尺寸显式给出，不能自动使用 `ui::measure_button` 的 hug 尺寸；
- 注册回调仍由宿主提供，未做成节点内建控件类型；
- Scene 自动动画时钟仍未做。

## 5. 相关记录

- [`LIBLIUI-2026-12-21-THEME-FILE.md`](LIBLIUI-2026-12-21-THEME-FILE.md)：B-727；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：L-03；
- [`DEVLOG.md`](../DEVLOG.md)：第 36 轮。
