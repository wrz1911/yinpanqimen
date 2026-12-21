# libliui 字体族公开入口采用记录（B-722）

> 日期：2026-12-21。libliui 提交：`4374431`（`feat(core): 增加字体族公开
> 入口`）。前置：
> [`LIBLIUI-2026-12-21-UIBRIDGE.md`](LIBLIUI-2026-12-21-UIBRIDGE.md)。

## 1. 缺口与结论

USAGE-NOTES L-02 记录：`Fonts` / `FontSpec` 是内部实现，公开头没有字体族
入口，`TextStyle` 也没有 face 字段；盘面无法选择宋体/楷体。

B-722 增加应用级与测量侧的公开入口：

```c
typedef struct libliui_core_font_desc {
    uint32_t struct_size;
    const char *latin;   uint32_t latin_length;
    const char *cjk;     uint32_t cjk_length;
    const char *numeric; uint32_t numeric_length;
    const char *lyrics;  uint32_t lyrics_length;
} libliui_core_font_desc;
```

- `Application::set_fonts` / `libliui_core_application_set_fonts`：在创建任何
  窗口之前设置 Wayland 字体状态；headless 应用返回 `UNSUPPORTED`；
- `libliui_core_text_context_create_with_fonts` 与
  `xun::Engine::create_with_fonts`：让 headless 测量使用同一组字体族；
- 四族（latin/cjk/numeric/lyrics）可选，空字段沿用默认；字体名交给
  Fontconfig；没有每节点 face、字体文件格式或新运行时。

边界：窗口与 xun Engine 必须使用**同一个 descriptor**，否则测量和绘制字体
可能不一致。设置字体会重建 Wayland 字体状态，必须发生在窗口创建之前。

## 2. 应用侧改动

`src/main.cpp` 新增：

```sh
--font-latin FAM --font-cjk FAM --font-numeric FAM --font-lyrics FAM
```

任一选项存在时：

1. 构造 `libliui_core_font_desc`；
2. 在 `Application::create` 之后立刻 `set_fonts`；
3. 用同一 descriptor 调 `xun::Engine::create_with_fonts`。

验证用：

```sh
./build/yinpanqimen --font-cjk "Noto Serif CJK SC" --screenshot /tmp/font.png --quit-after-ms 8000
```

截图确认盘面汉字、导航和标签都变为衬线字体；默认（无选项）仍使用
Noto Sans，视觉不变。`--selftest` 在自定义字体下仍 PASS（70 帧）。

## 3. 验证

- libliui：`core.cpp_application`、`core.xun`、`core.xun_draw`、`core.xun_json`、
  `core.abi_symbols`、`core.abi_headers`、`core.abi_inventory`、
  `core.llm_api_index` 全部通过；
- 应用：默认字体 `--selftest` PASS（70 帧）；自定义 CJK 字体 `--selftest`
  PASS（70 帧）；默认字体 `scripts/lap_smoke.py` 30 项 PASS；
- 无窗口时 `set_fonts` 重建 Wayland 字体状态，修正 Display 析构会清掉
  Loop 唯一 poll hook 的顺序问题（先销毁旧 state，再创建新 state）。

## 4. 仍未完成

- 没有每节点 / 每 span 的字体 face，也没有字重轴；
- 没有字体文件选择、字体集合管理或字体回退诊断；
- 字体族在应用级生效，不能在同一界面里让盘面用宋体、正文用黑体。
- Scene 自动动画值通道、LAP `time.control` 等仍未做。

## 5. 相关记录

- [`LIBLIUI-2026-12-21-UIBRIDGE.md`](LIBLIUI-2026-12-21-UIBRIDGE.md)：B-721；
- [`USAGE-NOTES.md`](../USAGE-NOTES.md)：L-02；
- [`DEVLOG.md`](../DEVLOG.md)：第 29 轮。
