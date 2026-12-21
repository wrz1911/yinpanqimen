# libliui ThemeSet 多套命名主题采用记录（B-733）

> 日期：2026-12-21。libliui 提交：`8773f99`（`feat(theme): 增加 ThemeSet
> 多套命名主题`）。前置：
> [`LIBLIUI-2026-12-21-THEME-FILE.md`](LIBLIUI-2026-12-21-THEME-FILE.md)。

## 1. 缺口与结论

Theme 只有单个句柄；B-727 支持自定义 token 与主题文件，但不能携带多套命名
主题。B-733 增加 `ui::ThemeSet`：

- `set` / `remove` / `find` / `clone` / `names` / `size`；
- `standard()` 提供 `contrast`、`dark`、`light`；
- 调用方拥有、无全局注册表、C++ only。

## 2. 应用侧改动

- `make_theme` 从 `ThemeSet::standard()` 按名 clone 基础主题；
- `--theme` 增加 `contrast`，启动时选择高对比 dark 主题；
- 运行时主题按钮仍切换 light/dark，并把主题名清为 `light`/`dark`；
- `--theme-file`、`--accent`、`--brand` 继续叠加在所选基础主题上。

## 3. 验证

- 应用重建通过；
- 默认 `--selftest` PASS（70 帧，0 diagnostics）；
- `--theme contrast --selftest` PASS（70 帧，0 diagnostics）；
- `--theme contrast` 截图确认高对比深色主题；
- `scripts/lap_smoke.py` 30 项 PASS；
- libliui `ui.theme_cpp` 覆盖 ThemeSet 标准命名、排序、缺失与空名错误。

## 4. 边界

- 应用 CLI 只暴露 light/dark/contrast；任意命名主题尚未提供文件或命令行入口；
- ThemeSet 无 C API；
- 主题文件仍只描述单套覆盖，不含多主题 section。

## 5. 相关记录

- [`LIBLIUI-2026-12-21-THEME-FILE.md`](LIBLIUI-2026-12-21-THEME-FILE.md)：B-727；
- [`DEVLOG.md`](../DEVLOG.md)：第 42 轮。
