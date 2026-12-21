# 交接心得：yinpanqimen 前端 → 后端

> 前端功能到第 19 轮；第 21 轮按 libliui B-703…B-714 做了一次复验与文档回填；第 22 轮采用 B-715 动画原语；第 23 轮采用 B-716 主题颜色覆盖；第 24 轮采用 B-717 rich runs；第 25 轮采用 B-718 rich 省略号/shrink；第 26 轮采用 B-719 ColorMix 颜色插值；第 27 轮采用 B-720 Theme 全 token 覆盖；第 28 轮采用 B-721 custom leaf→ui::Canvas 桥接；第 29 轮采用 B-722 字体族公开入口；第 30 轮采用 text_align / aspect 与诊断修正；第 31 轮弹层改用 layout_exempt 单 Scene；第 32 轮采用 B-724 grid fill 内容盒；第 33 轮采用 B-725 alternate 字体族与按节点 font_family；第 34 轮采用 B-726 AnimatedValue 值通道；第 35 轮采用 B-727 Theme 自定义 token 与主题文件；第 36 轮采用 B-728 UI 控件节点；第 37 轮采用 B-729 UI button 自动测量；第 38 轮采用 B-730 Scene 动画值通道；第 39 轮采用 B-731 AnimatedValue 默认响应与 Scene 推进；第 40 轮持久化导航 Scene 通道并修正选中宫位重复 ID；第 41 轮采用 B-732 UI chip 自动测量；第 42 轮采用 B-733 ThemeSet 多套命名主题；第 43 轮完成动画帧泵 P0 与诊断不变量 P1。
> 剩下的没有一件是"画"的事，都是业务。

这一页写给接手后端的人（或 Agent）：现在是什么状态、边界在哪、你要做什么、
libliui 那边还欠着什么、哪些地方最容易踩坑。细节不重复抄，指向
[USAGE-NOTES.md](USAGE-NOTES.md)（19 轮、71 条）、
[LIBLIUI-2026-12-21.md](LIBLIUI-2026-12-21.md)（本轮复验）与源码。

## 0. 一页纸

| 项 | 现状 |
|---|---|
| 界面 | 六种盘型、顶部信息区、九宫、盘外带、工具列、右栏卡片、术语弹层、心盘布盘编辑器、移星换斗、命理与穿壬参数、主题切换、圆角窗口与外框阴影——都画完了 |
| 交互 | 鼠标 / 键盘 / 滚轮 / 文本输入（IME 锚点）/ LAP 注入；悬停、按压、选中、弹层进出场都有过渡 |
| 验证 | `--selftest` 23 项断言、`scripts/lap_smoke.py` 30 项、headless 性能基准、`--stats` 逐帧耗时 |
| 边界 | 前端只做"画"和"把输入翻译成意图"；排盘、规则、历史、持久化都在后端 |
| 后端待办 | 存盘 / 导出 / 历史、请求参数持久化、命理流月流日下钻、（需要先画界面的）Mini 模式与设置面板、释义补全 |
| libliui 改动 | 第 17 轮：`move` / `show_menu` / `set_transparent`（`be8f273`）；第 21 轮复验 B-703…B-714；第 22 轮采用 B-715 动画原语；第 23 轮采用 B-716 主题颜色覆盖；第 24 轮采用 B-717 rich runs；第 25 轮采用 B-718 rich 省略号/shrink；第 26 轮采用 B-719 ColorMix 颜色插值；第 27 轮采用 B-720 Theme 全 token 覆盖；第 28 轮采用 B-721 custom leaf→ui::Canvas 桥接；第 29 轮采用 B-722 字体族公开入口；第 30 轮采用 text_align / aspect 与诊断修正；第 31 轮弹层改用 layout_exempt 单 Scene；第 32 轮采用 B-724 grid fill 内容盒；第 33 轮采用 B-725 alternate 字体族与按节点 font_family；第 34 轮采用 B-726 AnimatedValue 值通道；第 35 轮采用 B-727 Theme 自定义 token 与主题文件；第 36 轮采用 B-728 UI 控件节点；第 37 轮采用 B-729 UI button 自动测量；第 38 轮采用 B-730 Scene 动画值通道；第 39 轮采用 B-731 AnimatedValue 默认响应与 Scene 推进；第 40 轮持久化导航 Scene 通道并修正选中宫位重复 ID；第 41 轮采用 B-732 UI chip 自动测量；第 42 轮采用 B-733 ThemeSet 多套命名主题；第 43 轮完成动画帧泵 P0 与诊断不变量 P1；详见 [复验记录](LIBLIUI-2026-12-21.md) / [动画采用](LIBLIUI-2026-12-21-MOTION.md) / [主题采用](LIBLIUI-2026-12-21-THEME.md) / [rich runs](LIBLIUI-2026-12-21-RICH.md) / [颜色插值](LIBLIUI-2026-12-21-COLORMIX.md) |
| 最大的坑 | `act` 返回 ok ≠ 生效；LAP 截图可能滞后；实例别共用 socket 路径 |

## 1. 先跑通（十分钟）

```sh
./scripts/build-deps.sh                      # tyme4cpp + libqimen → _prefix（C++26 / GCC 16）
cmake -S . -B build -G Ninja && cmake --build build -j 8   # Clang 23，C++26 硬基线

export WAYLAND_DISPLAY=wayland-1 XDG_RUNTIME_DIR=/run/user/1000   # shell 不继承图形会话变量
./build/yinpanqimen --selftest --quit-after-ms 25000     # 期望：selftest PASS
python3 scripts/lap_smoke.py                              # 期望：全部通过（约 10 s）
./build/yinpanqimen --pan 1 --select 4 --screenshot /tmp/out.png --quit-after-ms 8000
```

- 编译标准不够会在第一行报错（`src/baseline.hpp` 被强制包含进每个翻译单元）。
- libliui 没有安装到系统，CMake 手工声明 imported target，只读引用
  `~/jing/libliui/include` 与它 `build/` 下的 `.so`。libliui 哪天安装了，再换成
  `find_package`。
- 依赖 libqimen / tyme4cpp 用 GCC 16 构建，本项目用 Clang 23 链接：已验证可行。
  不要 include `qimen/reflect.h`（它要真正的 reflection，Clang 下编不过）。

## 2. 边界：谁做什么

| 前端（已完成） | 后端（待接手） |
|---|---|
| `build_scene(view, chart)` 纯函数：只写作者值 | 排盘：`ChartSource::fetch` 产出 `qimen::ChartData` |
| 命中 → `Intent`（19 种） | 响应意图：`IntentSink`，现在是 mock |
| 术语弹层的壳、进场 / 离场 | 释义内容：`TermSource::lookup` |
| 显式视图状态 `ViewState`（此刻长什么样） | 业务状态、会话、持久化 |
| 过渡动画、主题、窗口装饰 | —— |

`src/main.cpp` 里的 sink 是演示用 mock：收到意图只改 `ViewState`、不含业务；
`activate`（存盘 / 导出 / 历史）只打印"后端未接"。`window_control` 不走 sink，
由宿主直接调窗口接口。

## 3. 三个接口

### `ChartSource`（`src/backend.hpp`）

```cpp
virtual std::expected<qimen::ChartData, std::string>
fetch(const qimen::ChartDataOptions &options, int jinkou_difen = -1) = 0;
```

- 只在 `request_key()` 变化时调用（盘型、时间、自选局、山向 / 穿壬 / 命理参数、
  姓名、性别、金口诀地分）。`request_key` 的字段就是"一次排盘请求的全部身份"。
- 默认实现包 `qimen::create_chart_data`，时盘 / 刻盘顺带 `create_jinkou_panel`。
- **它在主线程上、帧回调或输入处理里被调用**。慢的排盘会卡住那一帧；真要慢，得
  挪到工作线程，并给 `ViewState` 加一个"加载中"状态（现在没有）。
- libqimen 的五个坑（USAGE-NOTES Q-01…Q-05）：
  - `PalaceData` 的四维字 / 人八神 / 地八神 / 长生工厂**不填**，要从
    `ChartData::xuan_nv_corners` / `human_deities` / `earth_deities` 取，长生用
    `changsheng::for_stem`；
  - 心盘 `palaces` 为空，原盘在 `background_palaces`；
  - 没有公开的"单字 → 五行"查询，`src/palette.hpp` 的映射只用于着色；
  - 无时区、无真太阳时；`now_year` 默认 2026，**必须显式传**；`custom_ju` 必须配
    `custom_ju_yinyang`；
  - `content::*` 表的键是显示名（八神 / 九星 / 八门要先换全名）。

### `TermSource`（`src/terms.hpp`）

`lookup(key)`，键形如 `shen:符` / `xing:任` / `men:杜` / `gan:己` / `gong:4` /
`stage:旺衰` / `help:<name>`。默认实现查 libqimen 的 content 表，`help:` 读
`assets/help/<name>.txt`（`#` 一级标题、`##` 小节）。宫内符号、详情里的值、
"宫位详解"、工具列玄女按钮的右键都发 `show_term`。

### `IntentSink`（`src/intent.hpp`）

19 种 `Kind`，每种的 `target` / `value` 含义写在头文件的注释里。改枚举时注意：

- `switch` 的 `case` 里声明变量要带花括号（踩过两次，P-21 / P-47）；
- 鼠标点击与 LAP 的 `invoke` 共用 `dispatch_target()`，新节点要在那里加分支
  ——命理步进器漏了一次，鼠标点它一直没反应（P-57）。

## 4. 后端待办（建议顺序）

1. **存盘 / 导出**。`ctl.action.<save|export|history>` 发 `Intent::activate`。
   存盘要落的是 `ViewState::request`（`qimen::ChartDataOptions`）+ `jinkou_difen` +
   `rotation` + 工具列开关 + 主题 + 选中宫。导出可以直接用宿主的帧捕获
   （`--screenshot` / `render.snapshot` 已经在）。
2. **历史**。前端只有按钮，没有列表。要先定一个 `HistorySource`（列表 + 读一条 +
   删除），前端再画列表与恢复；恢复就是把第 1 条那份参数写回 `ViewState`。
3. **命理流月 / 流日下钻**。libqimen 有现成的
   `analysis::build_mingli_view(chart, dayun, year, month, …)`
   （`include/qimen/analysis/mingli_view.h`）；前端现在只有四柱、大运、流年的静态表。
4. **Mini 模式、设置面板**。界面还没画，需要前端先画，再接后端。
5. **释义补全**。哪些键后端给不出内容，前端会显示"暂无释义"；玄女说明目前抄自
   Qt 项目。
6. **LAP 未接项**：`time.control`、AT-SPI、host-only 节点、事件订阅。

## 5. libliui 侧：三个新接口（已提交 `be8f273`）

应用默认的客户端装饰（圆角窗口 + 外框阴影 + 窗口按钮）依赖三个新公开接口。
改动已提交到 `~/jing/libliui`（`be8f273`，`feat(core): 公开窗口移动、窗口菜单与透明输出`）
并推送到 `wrz1911/libliui` 的 `main`：

| 接口 | 作用 | 位置 |
|---|---|---|
| `libliui_core_window_move` | 交互式拖动（`xdg_toplevel.move`） | `src/core/window.cpp` |
| `libliui_core_window_show_menu(window, x, y)` | 合成器窗口菜单，入参是内容坐标 | 同上 |
| `libliui_core_window_set_transparent(window, bool)` | 帧清屏从 `{0,0,0,1}` 改成 `{0,0,0,0}`；默认仍不透明 | `src/core/window.cpp` 附近 |

- `minimize()` / `toggle_maximize()` 公开 API 里本来就有。
- C++ 封装在 `include/libliui/core/window.hpp`；`src/core/internal.hpp` 加了一个
  `transparent` 字段；两份 ABI 快照与 `docs/LLM-API-INDEX.md` 已同步。
- 已验证：libliui 重建通过；ABI 相关测试 13/13；帧探针里边距区像素 alpha 随阴影
  衰减（`-6px` 处 34、`-14px` 处 8、`-27px` 处 1）。
- 背景与 lyren 的做法见 USAGE-NOTES 的 L-08 及其补充。

### 5.1 第 21 轮复验：B-703…B-714

本轮 libliui 的命中透明、leaf 错误隔离、命中链、text-align、文本颜色 span、
layout_exempt、aspect、text_scale、shrink_text、LAP 截图编码优化与捕获代次
已复验。应用只采用了 `hit_transparent`（`board.marks` / `board.fade`），删除了
旧的 `palace_at` / `term_key_at` 几何命中兜底；其余能力标记为"框架已提供、
应用未采用"。

完整状态表、每条对应的 libliui 提交和复现命令见
[LIBLIUI-2026-12-21.md](LIBLIUI-2026-12-21.md)。本轮验证：重建通过、
`--selftest` PASS（70 帧）、`scripts/lap_smoke.py` 30 项 PASS。

### 5.2 第 22 轮追加：B-715 动画原语

libliui 在 `9766e4f` 公开了 header-only `libliui/ui/motion.hpp`
（Bezier / Spring / ease）。yinpanqimen 的 `src/motion.hpp` 现在转发该头，
保留本项目的 `pace` 常量；弹簧与帧泵仍由宿主推进。Scene 的自动动画值通道
仍未实现，详见 [LIBLIUI-2026-12-21-MOTION.md](LIBLIUI-2026-12-21-MOTION.md)。

### 5.3 第 23 轮追加：B-716 主题颜色覆盖

libliui 在 `c68adcb` 增加 `Theme::with_color` /
`libliui_ui_theme_with_color`：复制内置主题并覆盖一个基础颜色 token，
派生 token 拒绝。应用新增 `--accent #RRGGBB`，不传时保持原视觉。详见
[LIBLIUI-2026-12-21-THEME.md](LIBLIUI-2026-12-21-THEME.md)。

### 5.4 第 24 轮追加：B-717 rich runs

libliui 在 `8e7fe0b` 让 `Node::spans` 支持逐 span 的 `text_role`；
`SolvedNode::text_spans` 保存解析后的 role/style，测量、绘制、hit、caret、
selection 走同一组 runs。省略号/shrink 在 B-718 之后也保留 span 样式。应用把顶部四柱改成 rich-runs 文本节点，宫内干因术语命中 id
保持逐字节点。详见 [LIBLIUI-2026-12-21-RICH.md](LIBLIUI-2026-12-21-RICH.md)。

### 5.5 第 25 轮追加：B-718 rich runs 边界

libliui 在 `693b234` 让省略号显示生成 `text_display_spans`、`shrink_text`
逐 span 缩放并保留 role；移除 `rich_runs_ellipsis_or_shrink_fallback`
limitation，catalog limitations 恢复 2 条。应用重建/自测/冒烟复验通过，
应用代码无新增改动。详见
[LIBLIUI-2026-12-21-RICH-EDGE.md](LIBLIUI-2026-12-21-RICH-EDGE.md)。

### 5.6 第 26 轮追加：B-719 ColorMix 颜色插值

libliui 在 `10da9bf` 增加 `Style::text_mix` / `fill_mix` / `border_mix`：
`ColorMix{from, to, amount}` 按线性 sRGB 插值两个主题 token，amount 必须在
`[0,1]`；mix 优先于对应颜色 token。应用的导航文字从两层 overlay 改成单 text
节点 + text_mix。Scene 自动动画值通道仍未实现。详见
[LIBLIUI-2026-12-21-COLORMIX.md](LIBLIUI-2026-12-21-COLORMIX.md)。

### 5.7 第 27 轮追加：B-720 Theme 全 token 覆盖

libliui 在 `d896be1` 让 22 个颜色 token（包括派生 `faint`/`line`/
`surface_edge`/`fill`/`on_accent`）和 10 个度量 token 可覆盖，仍返回独立
不可变句柄。应用暂未使用 `with_metric`；`--accent` 已走 `with_color`。详见
[LIBLIUI-2026-12-21-THEME-TOKENS.md](LIBLIUI-2026-12-21-THEME-TOKENS.md)。

### 5.8 第 28 轮追加：B-721 custom leaf → ui::Canvas 桥接

libliui 在 `3b7235e` 增加 `core::Canvas::from_native`，custom leaf 可在帧内
把原始 `libliui_core_canvas*` 包成 `ui::Canvas` 并调用 `ui::*`。应用的
`ypq.hairline` 叶子改用 `ui::Canvas::draw_separator`。ui 控件仍不是 Scene
节点，测量/命中/World 投影不经过它们。详见
[LIBLIUI-2026-12-21-UIBRIDGE.md](LIBLIUI-2026-12-21-UIBRIDGE.md)。

### 5.9 第 29 轮追加：B-722 字体族公开入口

libliui 在 `4374431` 增加 `libliui_core_font_desc`、`Application::set_fonts`
和 `Engine::create_with_fonts`；窗口与 headless 测量可以用同一组四族字体名。
应用新增 `--font-latin/cjk/numeric/lyrics`。仍不支持每节点 face 或字体文件。
详见 [LIBLIUI-2026-12-21-FONTS.md](LIBLIUI-2026-12-21-FONTS.md)。

### 5.10 第 30 轮追加：text_align / aspect 与诊断修正

libliui 在 `5da6c31` 修正 custom leaf 无界尺寸诊断并复核头注释；应用把工具/
窗口按钮标签改为 Fill + `text_align` 居中，术语弹层卡片改用 `aspect` 从
固定宽推导高。详见
[LIBLIUI-2026-12-21-ADOPTION.md](LIBLIUI-2026-12-21-ADOPTION.md)。

### 5.11 第 31 轮：术语弹层改用 layout_exempt 单 Scene

`build_scene` 把弹层 root 作为根的最后一个 `layout_exempt` 子节点；删除独立
`popup_scene` / `popup_cache` / `popup_plan` 与二次 draw/hit。非 sheet 截图与
之前一致；`--sheet` 下弹层位于衬页内。LAP 仍用主 Plan 找到 popup 节点投影
dialog/button。详见 [LIBLIUI-2026-12-21-POPUP.md](LIBLIUI-2026-12-21-POPUP.md)。

### 5.12 第 32 轮：grid fill 内容盒修正

libliui 在 `cb98864` 让 `Kind::grid` 的 `Style::fill` 只覆盖内容盒；应用
Scene 无需改动，`ypq.board.marks` 仍画外带与暗干。验证通过，截图 hash 因
band 绘制来源变化而改变。详见
[LIBLIUI-2026-12-21-GRIDFILL.md](LIBLIUI-2026-12-21-GRIDFILL.md)。

### 5.13 第 33 轮：alternate 字体族与按节点 font_family

libliui 在 `2cf8802` 增加 alternate 第五族和 `Style::font_family`；应用新增
`--font-alt`，盘面 `ypq.palace.*` 角色切 alternate，其他文本保持默认。
默认视觉不变；`--font-alt "Noto Serif CJK SC"` 截图确认只有盘面变衬线。
详见 [LIBLIUI-2026-12-21-FONT-ALT.md](LIBLIUI-2026-12-21-FONT-ALT.md)。

### 5.14 第 34 轮：AnimatedValue 目标/值通道

libliui 在 `891c25c` 公开 `ui::AnimatedValue`；应用的 `NavAnim`/`NodeAnim`
改用 `target + value()` 值通道，宿主仍每帧 `advance(dt)`。Scene 仍逐帧重建，
X-14 保持“部分修”。详见
[LIBLIUI-2026-12-21-ANIMATED.md](LIBLIUI-2026-12-21-ANIMATED.md)。

### 5.15 第 35 轮：Theme 自定义 token 与主题文件

libliui 在 `98cd6e3` 增加命名自定义色与 `theme_file.hpp`。应用新增
`--brand`（设置 Theme 的 `brand` 自定义色）和 `--theme-file`（逐行覆盖
颜色/度量/`custom.<name>`）；选中宫边框与导航指示条使用 brand。默认
brand 跟随 accent，视觉不变。详见
[LIBLIUI-2026-12-21-THEME-FILE.md](LIBLIUI-2026-12-21-THEME-FILE.md)。

### 5.16 第 36 轮：UI 控件节点

libliui 在 `f30309d` 增加 `Kind::ui` + `UiRegistry`；应用注册 `"button"` 回调，
把工具栏历史按钮改为 UI 节点（48×28），其它 chip 仍走 xun + leaf。
UI 节点有 id/box/命中/World，尺寸显式，未接 `ui::measure_*`。详见
[LIBLIUI-2026-12-21-UI-NODE.md](LIBLIUI-2026-12-21-UI-NODE.md)。

### 5.17 第 37 轮：UI button 自动测量

libliui 在 `16c90c9` 公开文本上下文画布桥接；`Kind::ui` 的 `ui="button"`
在宽/高未定时调用 `ui::measure_button`。应用历史按钮宽度改 Hug，高度固定
28；其他 UI 控件仍需显式尺寸。详见
[LIBLIUI-2026-12-21-UI-MEASURE.md](LIBLIUI-2026-12-21-UI-MEASURE.md)。

### 5.18 第 38 轮：Scene 动画值通道

libliui 在 `3252d67` 增加 `Scene::animations` 以及
`Style::opacity_channel`、`ColorMix::amount_channel`。应用把 board.fade 与
nav.select.* 改为通道引用；字面量保留为回退。宿主仍推进值并重建 Scene，
没有自动时钟。详见
[LIBLIUI-2026-12-21-SCENE-CHANNEL.md](LIBLIUI-2026-12-21-SCENE-CHANNEL.md)。

### 5.19 第 39 轮：AnimatedValue 默认响应与 Scene 推进

libliui 在 `a2b5cf6` 让 `AnimatedValue` 保存 response/bounce 并提供单参
`advance(dt)`，同时增加 `Scene::advance(dt)`。应用 `NavAnim`/`NodeAnim` 改用
自带参数推进；Scene 通道仍由 `build_scene` snap，应用尚未使用
`Scene::advance`，也没有自动时钟。详见
[LIBLIUI-2026-12-21-MOTION-DEFAULTS.md](LIBLIUI-2026-12-21-MOTION-DEFAULTS.md)。

### 5.20 第 40 轮：Scene 通道持久化与选中宫位 ID 修正

`rebuild()` 合并旧 `scene.animations`，`nav.select.*` 跨重建保留；每帧设置
目标后调用 `scene.advance(dt)`，再回写 `view.nav_anim.select`。选中宫关系
holder 的 `row1.r` 与行右槽重名，改为 `row1.extra`，`--select` 现在 0
diagnostics。详见
[LIBLIUI-2026-12-21-PERSISTENT-CHANNELS.md](LIBLIUI-2026-12-21-PERSISTENT-CHANNELS.md)。

### 5.21 第 41 轮：UI chip 自动测量

libliui 在 `e0135a0` 让 `Kind::ui` 的 `ui="chip"` 用 `ui::measure_chip`
自动测量 Hug 轴。应用存盘按钮改为 UI chip，id 仍为 `ctl.action.save`；
宽度由 UI 测量得出，高度 28。详见
[LIBLIUI-2026-12-21-UI-CHIP.md](LIBLIUI-2026-12-21-UI-CHIP.md)。

### 5.22 第 42 轮：ThemeSet 多套命名主题

libliui 在 `8773f99` 增加 `ThemeSet`（standard：contrast/dark/light）。应用
`--theme` 增加 `contrast`，`make_theme` 从标准 ThemeSet 按名 clone，再叠加
theme file/accent/brand；运行时主题按钮切回 light/dark。详见
[LIBLIUI-2026-12-21-THEME-SET.md](LIBLIUI-2026-12-21-THEME-SET.md)。

### 5.23 第 43 轮：动画帧泵 P0 与诊断不变量 P1

board.fade、fx hover/press/select、弹层渐隐、导航指示条与侧栏滚动全部改为
Scene 通道；主循环区分 `animating` 与 `needs_rebuild`，纯动画帧不重建。
启动淡入 12 帧 `rebuilds 1/0 needs`；`--selftest --stats` 为
`rebuilds 65/7 needs`。`--selftest` 另跑选中宫 0..9 + 术语弹层的诊断矩阵。
详见
[LIBLIUI-2026-12-21-ANIMATION-PUMP.md](LIBLIUI-2026-12-21-ANIMATION-PUMP.md)。

## 6. 接手时最容易踩的坑

| 坑 | 一句话 | 条目 |
|---|---|---|
| `act` ok ≠ 生效 | LAP 验证要断言**效果**（值变没变、节点在不在），不能只看返回 | P-57 |
| 回调装配时机 | 所有 `Window::Callbacks` 字段要在 `Window::create` 之前设好，否则没注册上 | P-43 |
| key 名要自己解析 | `input.inject` 允许给 xkbcommon 的 keysym 名，宿主得用 `xkb_keysym_from_name` 转成数值 | P-44 |
| 输入后同步 World | 注入 pointer / key / text 之后要 `refresh_world()`，否则紧跟的快照是上一帧 | P-58 |
| configure 后请求一帧 | 窗口状态回调里只重建 Scene 不够，不请求帧就不 ack、不改 surface 几何 | P-59 |
| 截图慢在客户端 | 旧值 3.5–4 s；B-712 优化透明窗口 PNG 编码后未重测；判断状态仍优先 `observe.snapshot` | P-60 |
| socket 路径 | 两个实例别共用同一个 `--agency` 路径，先退出的会把路径删掉 | P-61 |
| `faint` 不是淡底色 | 它是文字 42%；悬停 / 按下底色用 `hover`（5%）/ `press`（9%） | P-50 |
| 弹簧条目 | 收敛到非零的条目要留着（Scene 读它的值），目标全为 0 且收敛才能删 | P-53 |
| 截图 / 自测不做过渡 | 否则截到中间态；动画期间每帧要重建 Scene + solve（约 3 ms） | P-54 / P-55 |
| 透明窗口 | 窗口 surface 默认不透明；圆角与外框阴影依赖 `set_transparent` | L-08 |
| LAP 捕获代次 | 参考 `AgencyFrameSnapshot` 增 `frame_generation`；本应用复制的 helper 尚未回填；缓存帧仍可能滞后 | LIBLIUI-2026-12-21.md |
| 巽为风边界 | 22 个语义色、9 个 TextRole、字体族不可选；`custom` 节点两个轴都要显式尺寸；`row` 的 Fill 是"剩余空间"不是铺满 | AGENTS.md |

## 7. 没验证过的

- 最小化、工具栏空白处拖动、窗口菜单：与已验证的三个按钮同一条代码路径，但没有
  自动化验证。
- 真实 IME：只验证了注入文本与候选窗锚点。
- 触屏 / 平板输入；scale ≠ 1.5 的会话。
- 暗色主题只截了时盘一张。

## 8. 文档地图

| 文档 | 内容 |
|---|---|
| [README.md](../README.md) | 界面结构、构建、接口、稳定节点 id、LAP、验证 |
| [USAGE-NOTES.md](USAGE-NOTES.md) | 19 轮、71 条：巽为风 / libliui / libqimen / 本项目的问题与结论 |
| [DEVLOG.md](DEVLOG.md) | 每轮做了什么、怎么验证的、踩到什么 |
| [FRAMEWORK-NOTES.md](FRAMEWORK-NOTES.md) | 对巽为风 / libliui / LAP 的看法与缺口清单 |
| [LIBLIUI-2026-12-21.md](LIBLIUI-2026-12-21.md) | libliui B-703…B-734 复验、旧坑状态与验证命令 |
| [LIBLIUI-2026-12-21-MOTION.md](LIBLIUI-2026-12-21-MOTION.md) | B-715 公开动画原语与 yinpanqimen 采用记录 |
| [LIBLIUI-2026-12-21-THEME.md](LIBLIUI-2026-12-21-THEME.md) | B-716 主题颜色覆盖与 yinpanqimen 的 `--accent` 采用记录 |
| [LIBLIUI-2026-12-21-RICH.md](LIBLIUI-2026-12-21-RICH.md) | B-717 rich runs 与顶部四柱的采用记录 |
| [LIBLIUI-2026-12-21-RICH-EDGE.md](LIBLIUI-2026-12-21-RICH-EDGE.md) | B-718 rich runs 省略号 / shrink_text 边界记录 |
| [LIBLIUI-2026-12-21-COLORMIX.md](LIBLIUI-2026-12-21-COLORMIX.md) | B-719 ColorMix 颜色插值与导航文字采用 |
| [LIBLIUI-2026-12-21-THEME-TOKENS.md](LIBLIUI-2026-12-21-THEME-TOKENS.md) | B-720 Theme 全颜色/度量 token 覆盖 |
| [LIBLIUI-2026-12-21-UIBRIDGE.md](LIBLIUI-2026-12-21-UIBRIDGE.md) | B-721 custom leaf 到 ui::Canvas 的帧内桥接 |
| [LIBLIUI-2026-12-21-FONTS.md](LIBLIUI-2026-12-21-FONTS.md) | B-722 字体族公开入口与 yinpanqimen 采用 |
| [LIBLIUI-2026-12-21-ADOPTION.md](LIBLIUI-2026-12-21-ADOPTION.md) | B-723 text_align / aspect 采用与诊断修正 |
| [LIBLIUI-2026-12-21-POPUP.md](LIBLIUI-2026-12-21-POPUP.md) | 术语弹层改用 layout_exempt 单 Scene 记录 |
| [LIBLIUI-2026-12-21-GRIDFILL.md](LIBLIUI-2026-12-21-GRIDFILL.md) | grid style.fill 内容盒修正记录 |
| [LIBLIUI-2026-12-21-FONT-ALT.md](LIBLIUI-2026-12-21-FONT-ALT.md) | alternate 字体族与按节点 font_family 采用 |
| [LIBLIUI-2026-12-21-ANIMATED.md](LIBLIUI-2026-12-21-ANIMATED.md) | AnimatedValue 目标/值通道采用 |
| [LIBLIUI-2026-12-21-THEME-FILE.md](LIBLIUI-2026-12-21-THEME-FILE.md) | Theme 自定义 token 与主题文件采用 |
| [LIBLIUI-2026-12-21-UI-NODE.md](LIBLIUI-2026-12-21-UI-NODE.md) | UI 控件节点 Kind::ui 采用 |
| [LIBLIUI-2026-12-21-UI-MEASURE.md](LIBLIUI-2026-12-21-UI-MEASURE.md) | UI button 自动测量采用 |
| [LIBLIUI-2026-12-21-SCENE-CHANNEL.md](LIBLIUI-2026-12-21-SCENE-CHANNEL.md) | Scene 动画值通道采用 |
| [LIBLIUI-2026-12-21-MOTION-DEFAULTS.md](LIBLIUI-2026-12-21-MOTION-DEFAULTS.md) | AnimatedValue 默认响应与 Scene 推进采用 |
| [LIBLIUI-2026-12-21-PERSISTENT-CHANNELS.md](LIBLIUI-2026-12-21-PERSISTENT-CHANNELS.md) | Scene 通道持久化与选中宫位 ID 修正 |
| [LIBLIUI-2026-12-21-UI-CHIP.md](LIBLIUI-2026-12-21-UI-CHIP.md) | UI chip 自动测量采用 |
| [LIBLIUI-2026-12-21-THEME-SET.md](LIBLIUI-2026-12-21-THEME-SET.md) | ThemeSet 多套命名主题采用 |
| [LIBLIUI-2026-12-21-ANIMATION-PUMP.md](LIBLIUI-2026-12-21-ANIMATION-PUMP.md) | 动画帧泵与诊断不变量 P0/P1 |
| [AGENTS.md](../AGENTS.md) | 项目记忆：用户决定、环境、巽为风能力边界 |
