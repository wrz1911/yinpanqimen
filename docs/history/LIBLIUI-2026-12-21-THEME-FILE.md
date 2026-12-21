# libliui 自定义 Theme token 与主题文件采用记录（B-727）

> 日期：2026-12-21。libliui 提交：`98cd6e3`（`feat(theme): 增加自定义
> 颜色 token 与主题文件`）。前置：
> [`LIBLIUI-2026-12-21-ANIMATED.md`](LIBLIUI-2026-12-21-ANIMATED.md)。

## 1. 缺口与结论

L-01 此前允许覆盖 22 个固定颜色与 10 个度量，但不能保存 22 色之外的品牌
色，也没有主题文件。

B-727 增加：

- Theme 内命名自定义色：`with_custom_color` / `custom_color` /
  `custom_color_names` / `clone`（C API 同步）；
- xun `Style::custom_text_color` / `custom_fill` / `custom_border` 引用命名
  颜色，优先级 custom > ColorMix > 固定 token；缺失报 `custom_color_missing`；
- header-only `libliui/ui/theme_file.hpp`：`apply_theme_text` /
  `load_theme_file` / `theme_to_text`，逐行覆盖颜色、度量和
  `custom.<name>`，错误带行号。

主题仍是值对象；没有全局 token 注册表，也不引入运行时。

## 2. 应用侧改动

### `--brand #RRGGBB`

- 设置 Theme 的 `brand` 自定义色；未传时自动使用当前 accent；
- 选中宫边框以 `Style::custom_border = "brand"` 使用；
- 导航选中指示条在 leaf 中优先读取 `theme.custom_color("brand")`，缺失时
  回退 accent。

因此默认视觉不变；传 `--brand` 时只改变选中宫边框与导航指示条。

### `--theme-file PATH`

- 启动时从基础主题（含 accent/brand 之前的状态）加载文件；
- 文件可覆盖颜色、度量或 `custom.brand`；
- 随后 `--accent` / `--brand` 再覆盖文件值；
- 无效文件输出 `theme file error at line N: ...` 并退出。

示例：

```ini
accent = #2a8f5a
custom.brand = #ff7a1a
radius = 12
```

## 3. 验证

- 应用重建通过；
- 默认 `--selftest` PASS（70 帧）、`scripts/lap_smoke.py` 30 项 PASS；
- `--brand '#ff7a1a'` 的 `--selftest` PASS（70 帧），截图确认选中宫边框与
  导航指示条变为品牌色；
- `--theme-file /tmp/ypq-theme.txt` 出图成功；未知 key 文件报
  `theme file error at line 1: unknown theme key`；
- libliui C/C++ theme、`core.xun(_json)`、ABI 符号/头快照与 API 索引通过。

## 4. 仍未完成

- 没有从空主题开始的入口，也没有多套命名主题管理；
- 主题文件是纯覆盖格式，不创建新的固定语义 token；
- ui 控件成为 Scene 节点、Scene 自动动画时钟仍未做。

## 5. 相关记录

- [`LIBLIUI-2026-12-21-ANIMATED.md`](LIBLIUI-2026-12-21-ANIMATED.md)：B-726；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：L-01；
- [`DEVLOG.md`](../DEVLOG.md)：第 35 轮。
