# libliui alternate 字体族与按节点 font_family 采用记录（B-725）

> 日期：2026-12-21。libliui 提交：`2cf8802`（`feat(font): 增加 alternate
> 字体族与按节点 font_family`）。前置：
> [`LIBLIUI-2026-12-21-FONTS.md`](LIBLIUI-2026-12-21-FONTS.md)。

## 1. 缺口与结论

B-722 只能设置应用级四族字体，整个 Scene 共用；L-02 的"盘面用宋体、正文用
黑体"仍做不到。

B-725 增加第五个 `alternate` 族和按节点选择：

- `libliui_core_font_desc` 追加 `alternate` / `alternate_length`，旧
  `struct_size` 仍兼容；
- 新增公开文本 flag `LIBLIUI_TEXT_STYLE_ALTERNATE`，`core::TextStyle` 增加
  `alternate` 布尔值，并映射到 shaper feature；
- xun `Style::font_family` 接受 `default` / `alternate`，只影响该节点文本；
- `alternate` 未配置时按默认链回退，不破坏现有视觉；
- 不新增任意字体名、每 glyph 选择或文本协议。

## 2. 应用侧改动

新增 CLI：

```sh
--font-alt FAM
```

该选项与 `--font-latin/cjk/numeric/lyrics` 共用同一个 font descriptor，
窗口和 `xun::Engine` 同时生效。

`make_roles()` 中盘面角色改用 alternate：

- `ypq.palace.symbol`
- `ypq.palace.corner`
- `ypq.palace.minor`
- `ypq.palace.ghost`
- `ypq.palace.stage`

其他角色（顶部四柱、导航、右栏正文等）保持 default。

验证命令：

```sh
./build/yinpanqimen --font-alt "Noto Serif CJK SC" --screenshot /tmp/alt.png --quit-after-ms 8000
```

截图确认：盘面汉字变为衬线，顶部四柱和右栏保持原字体；不传
`--font-alt` 时默认视觉不变。

## 3. 验证

- 应用重建通过；默认字体 `--selftest` PASS（70 帧）、`lap_smoke.py` 30 项
  PASS；
- `--font-alt "Noto Serif CJK SC"` 的 `--selftest` PASS（70 帧）；截图确认
  仅盘面角色切换；
- libliui `core.xun`/`core.xun_draw`/`core.xun_json`、`core.abi_*`、
  `core.llm_api_index` 通过；`core.xun` 覆盖 alternate 解析到 text 样式，
  JSON 覆盖 `font_family` 往返；feature 增 `font_family`（57）。

## 4. 仍未完成

- 仍只有 default/alternate 两个字体角色，不能按节点指定任意家族名；
- 没有每 glyph 字体选择、字重轴或字体文件管理；
- X-14 自动动画值通道、Theme 新 token/主题文件、ui 控件节点化仍未做。

## 5. 相关记录

- [`LIBLIUI-2026-12-21-FONTS.md`](LIBLIUI-2026-12-21-FONTS.md)：B-722；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：L-02；
- [`DEVLOG.md`](../DEVLOG.md)：第 33 轮。
