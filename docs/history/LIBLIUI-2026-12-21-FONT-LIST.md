# 公共字体族枚举 API 与应用采用（第 52 轮）

> 日期：2026-12-21。前置：
> [`LIBLIUI-2026-12-21-ASYNC-SETTINGS.md`](LIBLIUI-2026-12-21-ASYNC-SETTINGS.md)、
> [`LIBLIUI-2026-12-21-LIVE-FONTS.md`](LIBLIUI-2026-12-21-LIVE-FONTS.md)。

## 1. libliui 新增（B-737）

- C API（`include/libliui/core/font.h`）：
  - `libliui_core_font_family`：`struct_size`、UTF-8 `family` / `path` 与长度、
    `index`、`flags`；
  - `libliui_core_font_family_flag`：CJK / MONO / SERIF；
  - `libliui_core_font_family_fn` 回调；
  - `libliui_core_list_system_fonts(callback, userdata)`：回调式枚举已安装 family。
- 字符串由库持有，只在回调期间有效；回调必须非空；实现复用字体引擎的
  `text::list_system_fonts()`，与运行时 Fontconfig 解析一致。
- C++ 包装（`include/libliui/core/font.hpp`）：`core::list_system_fonts()` 返回
  `std::expected<std::vector<FontFamilyInfo>, Error>`。
- 同一套枚举同时用于 ABI 头快照 / API 索引（32 共享库、735 个 C 符号、234 个头文件）。

## 2. 应用采用

- 删除宿主 `popen("fc-list ...")` 命令与字符串解析；
- 设置面板通过 `core::list_system_fonts()` 取得 family 与 CJK 标记：
  - 全部字体族用于拉丁 / 数字 / 备用；
  - `family.cjk` 过滤后的列表用于中文 / 歌词；
- `settings_smoke.py` 通过设置面板切换中文字体并检查快照；不再依赖外部命令。
- 字体枚举只影响设置面板，不改变快照/历史格式。

## 3. 验证

- libliui：`core.cpp_application`（含 `core.text_layout` 的 Fonts 重配置与
  `list_system_fonts` 断言）、`core.xun*`、`core.abi_*`、`core.llm_api_index` 通过；
- 应用：`settings_smoke.py`、`font_history_smoke.py`、`--selftest` 36 行、
  `lap_smoke.py` 30 项通过；
- `probe popups` 在 1440×900 / 1024×680 诊断为零。

## 4. 边界

- 每个 family 只返回一个代表 face（path/index）；不枚举全部字重、字宽或 face。
- 枚举顺序由 Fontconfig / 内部排序决定，应用再按需去重、排序。
- 回调式 API 不保留结果；调用方自行复制 family/path。
- 不引入字体文件安装、字体下载或每节点任意字体名。
