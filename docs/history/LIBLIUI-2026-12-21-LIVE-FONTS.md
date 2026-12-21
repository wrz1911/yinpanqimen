# 运行时字体切换与历史字体恢复（第 49 轮）

> 日期：2026-12-21。前置：
> [`LIBLIUI-2026-12-21-PERSISTENCE.md`](LIBLIUI-2026-12-21-PERSISTENCE.md)。

## 1. libliui 变更（B-736）

- `Application::set_fonts` 在事件循环启动后不再返回 `INVALID_STATE`：
  新 `FontSpec` 存入 `pending_fonts`，下一帧在绘制前原位应用；
- `WaylandState::reconfigure_fonts`：
  - `Fonts::reconfigure` 关闭旧 face、清空映射/回退链/查找缓存，并用新字体族重新解析；
  - `Shaper::clear_cache` 清字形缓存；
  - `Atlas::reset_after_device_loss` 丢弃字形图集缓存并重建纹理；
  - 保留 display / GPU / 窗口表面，因此不需要重建窗口；
- `Fonts::instance_id` 更新，libliui 文本布局缓存因此失效；
- `xun::Engine::set_fonts` 重建测量文本上下文；调用方需重置 `LayoutCache`。

## 2. 应用侧

- `ViewSnapshot` 新增 `font_latin` / `font_cjk` / `font_numeric` / `font_lyrics` /
  `font_alt`；旧 version 1 文件缺字段时按默认字体处理；
- 保存快照记录当前 `--font-*`；
- 恢复时调用 `Application::set_fonts` + `Engine::set_fonts`，重置 `LayoutCache`，
  再重建 Scene；窗口在下一帧应用新字体；
- `scripts/font_history_smoke.py`：第一段以 `--font-cjk "Noto Serif CJK SC"` 保存，
  第二段默认字体启动后恢复，断言进程存活且日志出现 live font 行。

## 3. 验证

- libliui：`core.cpp_application`、`core.text_layout`（在 `libliui_core_cpp_test` 内）、
  `core.xun*`、`core.abi_*`、`core.llm_api_index` 通过；
- yinpanqimen：`font_history_smoke.py`、`persistence_smoke.py`、`--selftest` 36 行、
  `lap_smoke.py` 30 项通过。

## 4. 边界

- 运行时切换仍是五族级别，不提供按节点任意字体名；
- 事件循环结束后的 `set_fonts` 返回 `INVALID_STATE`；
- headless application 仍不支持 `set_fonts`（文本上下文可用 descriptor）；
- 切换是下一帧生效，不是调用瞬间的同步绘制。

## 5. 调研依据

- egui 的运行时字体刷新实践：刷新字体图集 / 纹理并请求重绘，避免复用旧图集。
  [solidcraft resume_ui.rs](https://github.com/tangency-labs/solidcraft/blob/27ab0806d793e6eb21cd7affd0ceeb0320f70d66/crates/ui-egui/src/resume_ui.rs#1)
- 字体目录重扫 ADR 明确指出：文本缓存与 glyph atlas 不会自动重置。
  [ADR 0259](https://raw.githubusercontent.com/Latias94/fret/3c4cdcd108639c34a6abf6daaec2b5ad1605981a/docs/adr/0259-system-font-rescan-and-injected-font-retention-v1.md#1)
- HarfBuzz 的 `hb_ft_font_changed` / FreeType face 变化后需刷新形状缓存，对应本实现的
  `Shaper::clear_cache` 与 `Atlas` 重置。
  [hb-ft.cc](https://chromium.googlesource.com/external/github.com/harfbuzz/harfbuzz/+/cb995b575462cb1d3510117c5c07ab7c546226d1c/src/hb-ft.cc#4)
