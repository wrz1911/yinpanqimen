# HANDOVER 第 21–43 轮逐轮追加（归档）

> 2026-12-21 归档自 [../HANDOVER.md](../HANDOVER.md) 的 §5.1–§5.23。这些是
> libliui B-703…B-734 复验与采用的逐轮记录；总表与复现命令见
> [LIBLIUI-2026-12-21.md](LIBLIUI-2026-12-21.md)，当前交接状态看
> [../HANDOVER.md](../HANDOVER.md)。

### 第 21 轮复验：B-703…B-714

本轮 libliui 的命中透明、leaf 错误隔离、命中链、text-align、文本颜色 span、
layout_exempt、aspect、text_scale、shrink_text、LAP 截图编码优化与捕获代次
已复验。应用只采用了 `hit_transparent`（`board.marks` / `board.fade`），删除了
旧的 `palace_at` / `term_key_at` 几何命中兜底；其余能力标记为"框架已提供、
应用未采用"。

完整状态表、每条对应的 libliui 提交和复现命令见
[LIBLIUI-2026-12-21.md](LIBLIUI-2026-12-21.md)。本轮验证：重建通过、
`--selftest` PASS（70 帧）、`scripts/lap_smoke.py` 30 项 PASS。

### 第 22 轮追加：B-715 动画原语

libliui 在 `9766e4f` 公开了 header-only `libliui/ui/motion.hpp`
（Bezier / Spring / ease）。yinpanqimen 的 `src/motion.hpp` 现在转发该头，
保留本项目的 `pace` 常量；弹簧与帧泵仍由宿主推进。Scene 的自动动画值通道
仍未实现，详见 [LIBLIUI-2026-12-21-MOTION.md](LIBLIUI-2026-12-21-MOTION.md)。

### 第 23 轮追加：B-716 主题颜色覆盖

libliui 在 `c68adcb` 增加 `Theme::with_color` /
`libliui_ui_theme_with_color`：复制内置主题并覆盖一个基础颜色 token，
派生 token 拒绝。应用新增 `--accent #RRGGBB`，不传时保持原视觉。详见
[LIBLIUI-2026-12-21-THEME.md](LIBLIUI-2026-12-21-THEME.md)。

### 第 24 轮追加：B-717 rich runs

libliui 在 `8e7fe0b` 让 `Node::spans` 支持逐 span 的 `text_role`；
`SolvedNode::text_spans` 保存解析后的 role/style，测量、绘制、hit、caret、
selection 走同一组 runs。省略号/shrink 在 B-718 之后也保留 span 样式。应用把顶部四柱改成 rich-runs 文本节点，宫内干因术语命中 id
保持逐字节点。详见 [LIBLIUI-2026-12-21-RICH.md](LIBLIUI-2026-12-21-RICH.md)。

### 第 25 轮追加：B-718 rich runs 边界

libliui 在 `693b234` 让省略号显示生成 `text_display_spans`、`shrink_text`
逐 span 缩放并保留 role；移除 `rich_runs_ellipsis_or_shrink_fallback`
limitation，catalog limitations 恢复 2 条。应用重建/自测/冒烟复验通过，
应用代码无新增改动。详见
[LIBLIUI-2026-12-21-RICH-EDGE.md](LIBLIUI-2026-12-21-RICH-EDGE.md)。

### 第 26 轮追加：B-719 ColorMix 颜色插值

libliui 在 `10da9bf` 增加 `Style::text_mix` / `fill_mix` / `border_mix`：
`ColorMix{from, to, amount}` 按线性 sRGB 插值两个主题 token，amount 必须在
`[0,1]`；mix 优先于对应颜色 token。应用的导航文字从两层 overlay 改成单 text
节点 + text_mix。Scene 自动动画值通道仍未实现。详见
[LIBLIUI-2026-12-21-COLORMIX.md](LIBLIUI-2026-12-21-COLORMIX.md)。

### 第 27 轮追加：B-720 Theme 全 token 覆盖

libliui 在 `d896be1` 让 22 个颜色 token（包括派生 `faint`/`line`/
`surface_edge`/`fill`/`on_accent`）和 10 个度量 token 可覆盖，仍返回独立
不可变句柄。应用暂未使用 `with_metric`；`--accent` 已走 `with_color`。详见
[LIBLIUI-2026-12-21-THEME-TOKENS.md](LIBLIUI-2026-12-21-THEME-TOKENS.md)。

### 第 28 轮追加：B-721 custom leaf → ui::Canvas 桥接

libliui 在 `3b7235e` 增加 `core::Canvas::from_native`，custom leaf 可在帧内
把原始 `libliui_core_canvas*` 包成 `ui::Canvas` 并调用 `ui::*`。应用的
`ypq.hairline` 叶子改用 `ui::Canvas::draw_separator`。ui 控件仍不是 Scene
节点，测量/命中/World 投影不经过它们。详见
[LIBLIUI-2026-12-21-UIBRIDGE.md](LIBLIUI-2026-12-21-UIBRIDGE.md)。

### 第 29 轮追加：B-722 字体族公开入口

libliui 在 `4374431` 增加 `libliui_core_font_desc`、`Application::set_fonts`
和 `Engine::create_with_fonts`；窗口与 headless 测量可以用同一组四族字体名。
应用新增 `--font-latin/cjk/numeric/lyrics`。仍不支持每节点 face 或字体文件。
详见 [LIBLIUI-2026-12-21-FONTS.md](LIBLIUI-2026-12-21-FONTS.md)。

### 第 30 轮追加：text_align / aspect 与诊断修正

libliui 在 `5da6c31` 修正 custom leaf 无界尺寸诊断并复核头注释；应用把工具/
窗口按钮标签改为 Fill + `text_align` 居中，术语弹层卡片改用 `aspect` 从
固定宽推导高。详见
[LIBLIUI-2026-12-21-ADOPTION.md](LIBLIUI-2026-12-21-ADOPTION.md)。

### 第 31 轮：术语弹层改用 layout_exempt 单 Scene

`build_scene` 把弹层 root 作为根的最后一个 `layout_exempt` 子节点；删除独立
`popup_scene` / `popup_cache` / `popup_plan` 与二次 draw/hit。非 sheet 截图与
之前一致；`--sheet` 下弹层位于衬页内。LAP 仍用主 Plan 找到 popup 节点投影
dialog/button。详见 [LIBLIUI-2026-12-21-POPUP.md](LIBLIUI-2026-12-21-POPUP.md)。

### 第 32 轮：grid fill 内容盒修正

libliui 在 `cb98864` 让 `Kind::grid` 的 `Style::fill` 只覆盖内容盒；应用
Scene 无需改动，`ypq.board.marks` 仍画外带与暗干。验证通过，截图 hash 因
band 绘制来源变化而改变。详见
[LIBLIUI-2026-12-21-GRIDFILL.md](LIBLIUI-2026-12-21-GRIDFILL.md)。

### 第 33 轮：alternate 字体族与按节点 font_family

libliui 在 `2cf8802` 增加 alternate 第五族和 `Style::font_family`；应用新增
`--font-alt`，盘面 `ypq.palace.*` 角色切 alternate，其他文本保持默认。
默认视觉不变；`--font-alt "Noto Serif CJK SC"` 截图确认只有盘面变衬线。
详见 [LIBLIUI-2026-12-21-FONT-ALT.md](LIBLIUI-2026-12-21-FONT-ALT.md)。

### 第 34 轮：AnimatedValue 目标/值通道

libliui 在 `891c25c` 公开 `ui::AnimatedValue`；应用的 `NavAnim`/`NodeAnim`
改用 `target + value()` 值通道，宿主仍每帧 `advance(dt)`。Scene 仍逐帧重建，
X-14 保持“部分修”。详见
[LIBLIUI-2026-12-21-ANIMATED.md](LIBLIUI-2026-12-21-ANIMATED.md)。

### 第 35 轮：Theme 自定义 token 与主题文件

libliui 在 `98cd6e3` 增加命名自定义色与 `theme_file.hpp`。应用新增
`--brand`（设置 Theme 的 `brand` 自定义色）和 `--theme-file`（逐行覆盖
颜色/度量/`custom.<name>`）；选中宫边框与导航指示条使用 brand。默认
brand 跟随 accent，视觉不变。详见
[LIBLIUI-2026-12-21-THEME-FILE.md](LIBLIUI-2026-12-21-THEME-FILE.md)。

### 第 36 轮：UI 控件节点

libliui 在 `f30309d` 增加 `Kind::ui` + `UiRegistry`；应用注册 `"button"` 回调，
把工具栏历史按钮改为 UI 节点（48×28），其它 chip 仍走 xun + leaf。
UI 节点有 id/box/命中/World，尺寸显式，未接 `ui::measure_*`。详见
[LIBLIUI-2026-12-21-UI-NODE.md](LIBLIUI-2026-12-21-UI-NODE.md)。

### 第 37 轮：UI button 自动测量

libliui 在 `16c90c9` 公开文本上下文画布桥接；`Kind::ui` 的 `ui="button"`
在宽/高未定时调用 `ui::measure_button`。应用历史按钮宽度改 Hug，高度固定
28；其他 UI 控件仍需显式尺寸。详见
[LIBLIUI-2026-12-21-UI-MEASURE.md](LIBLIUI-2026-12-21-UI-MEASURE.md)。

### 第 38 轮：Scene 动画值通道

libliui 在 `3252d67` 增加 `Scene::animations` 以及
`Style::opacity_channel`、`ColorMix::amount_channel`。应用把 board.fade 与
nav.select.* 改为通道引用；字面量保留为回退。宿主仍推进值并重建 Scene，
没有自动时钟。详见
[LIBLIUI-2026-12-21-SCENE-CHANNEL.md](LIBLIUI-2026-12-21-SCENE-CHANNEL.md)。

### 第 39 轮：AnimatedValue 默认响应与 Scene 推进

libliui 在 `a2b5cf6` 让 `AnimatedValue` 保存 response/bounce 并提供单参
`advance(dt)`，同时增加 `Scene::advance(dt)`。应用 `NavAnim`/`NodeAnim` 改用
自带参数推进；Scene 通道仍由 `build_scene` snap，应用尚未使用
`Scene::advance`，也没有自动时钟。详见
[LIBLIUI-2026-12-21-MOTION-DEFAULTS.md](LIBLIUI-2026-12-21-MOTION-DEFAULTS.md)。

### 第 40 轮：Scene 通道持久化与选中宫位 ID 修正

`rebuild()` 合并旧 `scene.animations`，`nav.select.*` 跨重建保留；每帧设置
目标后调用 `scene.advance(dt)`，再回写 `view.nav_anim.select`。选中宫关系
holder 的 `row1.r` 与行右槽重名，改为 `row1.extra`，`--select` 现在 0
diagnostics。详见
[LIBLIUI-2026-12-21-PERSISTENT-CHANNELS.md](LIBLIUI-2026-12-21-PERSISTENT-CHANNELS.md)。

### 第 41 轮：UI chip 自动测量

libliui 在 `e0135a0` 让 `Kind::ui` 的 `ui="chip"` 用 `ui::measure_chip`
自动测量 Hug 轴。应用存盘按钮改为 UI chip，id 仍为 `ctl.action.save`；
宽度由 UI 测量得出，高度 28。详见
[LIBLIUI-2026-12-21-UI-CHIP.md](LIBLIUI-2026-12-21-UI-CHIP.md)。

### 第 42 轮：ThemeSet 多套命名主题

libliui 在 `8773f99` 增加 `ThemeSet`（standard：contrast/dark/light）。应用
`--theme` 增加 `contrast`，`make_theme` 从标准 ThemeSet 按名 clone，再叠加
theme file/accent/brand；运行时主题按钮切回 light/dark。详见
[LIBLIUI-2026-12-21-THEME-SET.md](LIBLIUI-2026-12-21-THEME-SET.md)。

### 第 43 轮：动画帧泵 P0 与诊断不变量 P1

board.fade、fx hover/press/select、弹层渐隐、导航指示条与侧栏滚动全部改为
Scene 通道；主循环区分 `animating` 与 `needs_rebuild`，纯动画帧不重建。
启动淡入 12 帧 `rebuilds 1/0 needs`；`--selftest --stats` 为
`rebuilds 65/7 needs`。`--selftest` 另跑选中宫 0..9 + 术语弹层的诊断矩阵。
详见
[LIBLIUI-2026-12-21-ANIMATION-PUMP.md](LIBLIUI-2026-12-21-ANIMATION-PUMP.md)。
