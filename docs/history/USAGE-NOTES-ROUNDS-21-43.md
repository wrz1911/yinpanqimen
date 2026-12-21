# 使用心得 · 第 21–43 轮（归档）

> 2026-12-21 归档自 [../USAGE-NOTES.md](../USAGE-NOTES.md)：第 21–43 轮是 libliui
> B-703…B-734 复验与采用的逐轮记录，已修 / 已采用的内容在
> [LIBLIUI-2026-12-21.md](LIBLIUI-2026-12-21.md)。当前有效的条目在
> [../USAGE-NOTES.md](../USAGE-NOTES.md)。

## 第 21 轮 · libliui B-703…B-714 复验

参照 libliui 的提交范围（`8742fd9`…`b06b76a`）逐条对照本仓库的旧坑，状态表
见 [`LIBLIUI-2026-12-21.md`](LIBLIUI-2026-12-21.md)。本轮实际改的应用代码只有
一处：`board.marks` / `board.fade` 设 `hit_transparent`，删除
`palace_at()` / `term_key_at()`；业务、排盘和场景视觉逻辑没有变。

复验结果：

- `cmake --build build -j 4`：通过；
- `./build/yinpanqimen --selftest --quit-after-ms 25000`：`selftest PASS`，渲染
  70 帧；
- `python3 scripts/lap_smoke.py`：30 项 PASS，含 2244×1434 截图。

仍未接线 / 未修：字体族、Theme 写入口（后续 B-716 部分修）、rich runs（后续
B-717/B-718 已修）、Scene 自动动画值通道、最小窗口字号自适应、LAP
`time.control`、AT-SPI、本应用复制的 frame helper 的 `frame_generation` 回填。这些问题在复验表里保持了明确状态，不因为 libliui 提供
了新原语就写成"已修"。

---

## 第 22 轮 · B-715 公开动画原语

libliui 在 `9766e4f` 把内部 `Bezier` / `Spring` 变成公开 header-only 的
`libliui/ui/motion.hpp`。本项目的 `src/motion.hpp` 不再复制实现，改为转发该
头；`pace` 常量仍属于本项目。

B-715 只解决"动画数学没有公开入口"，B-719 又提供 Style ColorMix 颜色插值；
Scene 仍没有自动动画值通道，宿主仍按帧推进弹簧值、重建 Scene 并写入
`opacity` / `text_mix`。

验证：编译通过；`--selftest` PASS（70 帧）；`scripts/lap_smoke.py` 30 项 PASS。
详见 [`LIBLIUI-2026-12-21-MOTION.md`](LIBLIUI-2026-12-21-MOTION.md)。

---

## 第 23 轮 · B-716 主题颜色覆盖

libliui 在 `c68adcb` 增加 `libliui_ui_theme_with_color` /
`Theme::with_color`：复制内置主题并覆盖一个基础颜色 token，源主题不变；
派生 token（`on_accent` / `faint` / `line` / `surface_edge` / `fill`）
写入返回 `UNSUPPORTED`。

应用新增 `--accent #RRGGBB`，初始主题与主题切换都通过 `with_color` 派生
accent；不传选项时沿用 Light / Dark。它解决了 L-01 中“主题颜色不可写”的
最小用例，但没有主题文件、多套命名主题、新 token，也没有让派生 token 独立
可写。

验证：重建通过；普通与 `--accent '#ff7a1a'` 的 `--selftest` 均 PASS（70 帧）；
`scripts/lap_smoke.py` 30 项 PASS；`--accent bad` 报
`--accent expects #RRGGBB`。详见
[`LIBLIUI-2026-12-21-THEME.md`](LIBLIUI-2026-12-21-THEME.md)。

---

## 第 24 轮 · B-717 rich runs

libliui 在 `8e7fe0b` 把 `TextSpan` 扩展为 `text + text_color? +
text_role?`：每个 span 解析独立 `TextStyle`，测量、行盒、绘制、hit、caret、
selection 使用同一组 runs；`SolvedNode::text_spans` 输出 role 与解析后的 style。
当时省略号和 `shrink_text` 仍回退基础样式，并记为 catalog limitation
`rich_runs_ellipsis_or_shrink_fallback`（第 25 轮 B-718 已补齐）。

应用把 `scene.cpp` 的顶部四柱从每字一个节点改成 rich-runs 文本节点，保留
五行色；字间用空格 span 近似原 3px gap。宫内天/地盘干仍保留逐字节点，因为
`heaven.chars.<i>` / `earth.chars.<i>` 是术语命中的稳定 id。

验证：重建通过；`--selftest` PASS（70 帧）；`scripts/lap_smoke.py` 30 项
PASS；截图检查顶部四柱五行色与间距正常。详见
[`LIBLIUI-2026-12-21-RICH.md`](LIBLIUI-2026-12-21-RICH.md)。

---

## 第 25 轮 · B-718 rich runs 省略号 / shrink_text 边界

libliui 在 `693b234` 让省略号显示生成 `text_display_spans`，绘制和
hit/caret/selection 使用显示 span；`shrink_text` 逐 span 缩放并保留 role。
移除 `rich_runs_ellipsis_or_shrink_fallback`，catalog limitations 恢复 2 条。

本轮应用无新增代码改动；重建后 `--selftest` PASS（70 帧），
`scripts/lap_smoke.py` 30 项 PASS。详见
[`LIBLIUI-2026-12-21-RICH-EDGE.md`](LIBLIUI-2026-12-21-RICH-EDGE.md)。

---

## 第 26 轮 · B-719 ColorMix 颜色插值

libliui 在 `10da9bf` 增加 Style 的 `text_mix` / `fill_mix` / `border_mix`，
每项是 `ColorMix{from,to,amount}`，按线性 sRGB 在两个主题 token 间插值；
amount 越界/非有限产生 `color_mix_invalid`。应用导航文字从普通/强调两层
overlay 改成一个 text 节点 + `text_mix`，选中进度仍由 `nav_anim.select` 弹簧
写入。

Scene 的自动动画值通道仍未实现：宿主仍逐帧重建 Scene，只是不再需要用
opacity 叠层模拟文字颜色过渡。

验证：应用重建通过；`--selftest` PASS（70 帧）；`scripts/lap_smoke.py` 30 项
PASS；截图检查导航选中颜色正常。libliui `core.xun`/`core.xun_json`/ABI/API
测试通过。详见 [`LIBLIUI-2026-12-21-COLORMIX.md`](LIBLIUI-2026-12-21-COLORMIX.md)。

---

## 第 27 轮 · B-720 Theme 全 token 覆盖

libliui 在 `d896be1` 让 22 个颜色 token 和 10 个度量 token 可覆盖；派生颜色
读写按可选 override 处理，未覆盖时仍由基础 token 计算。应用暂未新增使用点，
`--accent` 继续使用 `with_color`。Theme 文件、多套命名主题和新增 token 仍未做。

验证：libliui `ui.theme_c`/`ui.theme_cpp`/ABI/API 通过；应用用最新头重建后
`--selftest` PASS（70 帧），`scripts/lap_smoke.py` 30 项 PASS。详见
[`LIBLIUI-2026-12-21-THEME-TOKENS.md`](LIBLIUI-2026-12-21-THEME-TOKENS.md)。

---

## 第 28 轮 · B-721 custom leaf → ui::Canvas 桥接

libliui 在 `3b7235e` 增加 `core::Canvas::from_native`；custom leaf 回调可在
帧内把原始画布包成 `core::Canvas`，再构造 `ui::Canvas` 调用 `ui::*`。应用
`ypq.hairline` 叶子改用 `ui::Canvas::draw_separator`，其余叶子仍直接用
Canvas 原语。ui 控件还没有进入 Scene 节点模型，测量、命中和 World 投影仍
不经过 ui 控件。

验证：libliui `core.xun_draw` 覆盖句柄往返；应用重建通过；`--selftest`
PASS（70 帧）；`scripts/lap_smoke.py` 30 项 PASS。详见
[`LIBLIUI-2026-12-21-UIBRIDGE.md`](LIBLIUI-2026-12-21-UIBRIDGE.md)。

---

## 第 29 轮 · B-722 字体族公开入口

libliui 在 `4374431` 增加 `libliui_core_font_desc`、`Application::set_fonts`
与 `Engine::create_with_fonts`；应用新增 `--font-latin/cjk/numeric/lyrics`，
并在窗口创建前把同一 descriptor 同时交给应用和 xun Engine。设置字体会重建
Wayland 字体状态，必须在窗口创建前调用。仍没有每节点 face，不能在同一
Scene 中混用不同字体。

验证：默认字体 `--selftest` PASS（70 帧），`scripts/lap_smoke.py` 30 项 PASS；
`--font-cjk "Noto Serif CJK SC"` 的 `--selftest` PASS（70 帧），截图确认盘面
文字变为衬线字体。libliui core/ABI/API 测试通过。详见
[`LIBLIUI-2026-12-21-FONTS.md`](LIBLIUI-2026-12-21-FONTS.md)。

---

## 第 30 轮 · B-723 text_align / aspect 采用与诊断修正

libliui 在 `5da6c31` 修正 `custom_leaf_needs_size`，消息指明明宽/高/两轴
未定界；`xun.hpp` 头注释复核无剩余漂移。应用采用已修的 X-03/X-06：

- 工具按钮与窗口按钮的 label 改为 Fill 宽 + `text_align = center`；
- 术语弹层卡片改为宽 560、Hug 高、`aspect = 1.4`（推导 400 高）。

验证：应用重建通过；`--selftest` PASS（70 帧）；`lap_smoke.py` 30 项 PASS；
普通截图与 `--term "xing:任"` 截图检查正常。libliui `core.xun` 与 Debug 8 项
通过。详见 [`LIBLIUI-2026-12-21-ADOPTION.md`](LIBLIUI-2026-12-21-ADOPTION.md)。

---

## 第 31 轮 · 术语弹层改用 layout_exempt 单 Scene

`build_scene` 在 `view.term` 时把 `build_term_scene(view).root` 作为主 Scene
根的最后一个 `layout_exempt` 子节点追加。删除独立的 `popup_scene` /
`popup_cache` / `popup_plan`、二次 `draw_plan` 和二次 `hit_test`；主 Plan 同时
负责主界面与弹层。LAP `AgencyRuntime::sync` 仍能在主 Plan 中找到
`popup.card` / `popup.card.close` / `popup.scrim` 并保留 dialog/button 投影。

验证：应用重建通过；`--selftest` PASS（70 帧，术语弹层显示/关闭断言通过）；
`scripts/lap_smoke.py` 30 项 PASS；普通弹层截图 hash 与改动前一致；
`--sheet --term` 截图检查正常（弹层位于衬页内）。详见
[`LIBLIUI-2026-12-21-POPUP.md`](LIBLIUI-2026-12-21-POPUP.md)。

---

## 第 32 轮 · B-724 grid fill 内容盒

libliui 在 `cb98864` 让 `Kind::grid` 的 `Style::fill` 只覆盖内容盒，不包含
padding；其他容器（column/overlay/card）仍覆盖整 box。应用 Scene 无需改动，
`ypq.board.marks` 仍画外带与暗干。验证：重建通过；`--selftest` PASS（70 帧）；
`scripts/lap_smoke.py` 30 项 PASS；截图检查盘面/九宫线/外带正常，截图 hash 因
band 绘制来源变化而改变。详见
[`LIBLIUI-2026-12-21-GRIDFILL.md`](LIBLIUI-2026-12-21-GRIDFILL.md)。

---

## 第 33 轮 · B-725 alternate 字体族与按节点 font_family

libliui 在 `2cf8802` 增加第五个 alternate 族与 `Style::font_family`；
应用新增 `--font-alt`，并让 `ypq.palace.symbol/corner/minor/ghost/stage`
使用 alternate，其他文本保持默认。默认视觉不变；
`--font-alt "Noto Serif CJK SC"` 截图确认只有盘面切衬线。

验证：默认字体 `--selftest` PASS（70 帧）、`lap_smoke.py` 30 项 PASS；
`--font-alt` 的 `--selftest` PASS（70 帧）；libliui `core.xun`/`core.xun_draw`/
`core.xun_json`、ABI 与 API 索引通过。详见
[`LIBLIUI-2026-12-21-FONT-ALT.md`](LIBLIUI-2026-12-21-FONT-ALT.md)。

---

## 第 34 轮 · B-726 AnimatedValue 目标/值通道

libliui 在 `891c25c` 公开 `ui::AnimatedValue`：保存 Spring、target 和当前
值，提供 `snap` / `set_target` / `advance` / `value` / `settled`。应用的
`NavAnim` / `NodeAnim` 改用该类型，主循环先设 target 再 `advance(dt)`；
Scene 生成器和 leaf 读取 `value()`。宿主仍拥有帧泵，Scene 仍每帧重建，
B-730 起 `Scene::animations` 可按名提供 `opacity` 与 `ColorMix.amount` 通道，应用 board.fade 与 nav.select.* 已改用；B-731 又让 `AnimatedValue` 自带 response/bounce 并提供 `Scene::advance`，应用 `NavAnim`/`NodeAnim` 改用单参 advance；第 40 轮把 nav.select.* 持久化到 Scene 并每帧 `Scene::advance` 后回写；第 43 轮把 board.fade/fx/popup/nav/scroll 都变成 Scene 通道，纯动画帧不再调用 rebuild；但宿主仍推进弹簧/时间曲线、结构变化仍重建，没有求解器自动时钟，所以 X-14 仍是“部分修”。

验证：应用重建通过；默认 `--selftest` PASS（70 帧）；`scripts/lap_smoke.py`
30 项 PASS；libliui `ui.core_state`、`core.abi_headers` 与 API 索引通过。
详见 [`LIBLIUI-2026-12-21-ANIMATED.md`](LIBLIUI-2026-12-21-ANIMATED.md)。

---

## 第 35 轮 · B-727 Theme 自定义 token 与主题文件

libliui 在 `98cd6e3` 增加命名自定义色（`with_custom_color` / `custom_color`
/ `custom_color_names` / `clone`）和 `theme_file.hpp`。应用新增：

```sh
--brand #RRGGBB
--theme-file PATH
```

`--brand` 设置 Theme 的 `brand` 自定义色；未传时自动跟随 accent。选中宫边框
通过 `Style::custom_border` 使用 brand，导航指示条在 leaf 中优先读取
`theme.custom_color("brand")`。`--theme-file` 可覆盖颜色、度量与
`custom.<name>`，无效 key 报 `theme file error at line N`。

验证：默认 `--selftest` PASS（70 帧）、`scripts/lap_smoke.py` 30 项 PASS；
`--brand '#ff7a1a'` 的 `--selftest` PASS（70 帧）并截图确认品牌色；
`--theme-file` 出图成功，未知 key 报行号；libliui theme/C++/xun/ABI/API 通过。
详见 [`LIBLIUI-2026-12-21-THEME-FILE.md`](LIBLIUI-2026-12-21-THEME-FILE.md)。

---

## 第 36 轮 · B-728 UI 控件节点

libliui 在 `f30309d` 增加 `Kind::ui`、`Node::ui`、`UiRegistry` 与
`DrawResources::ui`。应用在 `register_leaves` 中设置 theme 并注册 `"button"`
回调（`ui::draw_button`），把工具栏历史按钮改为 UI 节点（48×28）；点击、命中、
World 投影沿用 `ctl.action.history`。

验证：应用重建通过；默认 `--selftest` PASS（70 帧，历史按钮点击断言通过）；
`scripts/lap_smoke.py` 30 项 PASS；截图检查历史按钮位置与样式；libliui
`core.xun`/`core.xun_draw`/`core.xun_json` 与 ABI/API 通过。UI 节点尺寸仍需
显式给出，未接 `ui::measure_*`。详见
[`LIBLIUI-2026-12-21-UI-NODE.md`](LIBLIUI-2026-12-21-UI-NODE.md)。

---

## 第 37 轮 · B-729 UI button 自动测量

libliui 在 `16c90c9` 公开 `libliui_core_text_context_canvas`；`Kind::ui` 的
`ui="button"` 在宽/高未定时用临时 `ui::Canvas` 调 `ui::measure_button`，
未定轴吸收测量值。应用历史按钮宽度改为 Hug、高度 28，位置仍与其他 chip 对齐；
其他 UI 控件仍需显式尺寸。

验证：应用重建通过；默认 `--selftest` PASS（70 帧，历史按钮点击通过）；
`scripts/lap_smoke.py` 30 项 PASS；截图确认历史按钮宽度由 UI 测量得出；
libliui `core.xun`、ABI/API 测试通过。详见
[`LIBLIUI-2026-12-21-UI-MEASURE.md`](LIBLIUI-2026-12-21-UI-MEASURE.md)。

---

## 第 38 轮 · B-730 Scene 动画值通道

libliui 在 `3252d67` 增加 `Scene::animations`，以及
`Style::opacity_channel` / `ColorMix::amount_channel`。应用在 `build_scene`
末尾把 board.fade 与 nav.select.* snap 进 Scene，盘面淡入层和主导航文字
改为按通道名取值；字面量保留为回退。求解仍为 0 diagnostics。

验证：应用重建通过；默认 `--selftest` PASS（70 帧）；`scripts/lap_smoke.py`
30 项 PASS；截图正常；libliui `core.xun`/`core.xun_json`、ABI/API 通过。
宿主仍推进通道值并重建 Scene，没有求解器自动时钟，X-14 仍为部分修。详见
[`LIBLIUI-2026-12-21-SCENE-CHANNEL.md`](LIBLIUI-2026-12-21-SCENE-CHANNEL.md)。

---

## 第 39 轮 · B-731 AnimatedValue 默认响应与 Scene 推进

libliui 在 `a2b5cf6` 让 `AnimatedValue` 保存 `response`/`bounce`，增加单参
`advance(dt)`；`Scene::advance(dt)` 统一推进全部通道。应用 `NavAnim`/`NodeAnim`
改为先写参数再单参 advance；`animate == false` 时 response 置 0 保持立即落位。
Scene 通道仍由 `build_scene` snap，应用未持久化 Scene 通道，也没有自动时钟。

验证：应用重建通过；默认 `--selftest` PASS（70 帧）；`scripts/lap_smoke.py`
30 项 PASS；libliui `core.xun`/`core.xun_json`/`core.xun_draw` 与 ABI/API
通过。详见
[`LIBLIUI-2026-12-21-MOTION-DEFAULTS.md`](LIBLIUI-2026-12-21-MOTION-DEFAULTS.md)。

---

## 第 40 轮 · Scene 导航通道持久化与选中宫位 ID 修正

应用 `rebuild()` 保存并合并旧 `scene.animations`，`nav.select.*` 现在跨
Scene 重建保留；帧循环设置目标后调用 `scene.advance(dt)`，再把通道值回写
`view.nav_anim[index].select`，供导航指示条/背景 leaf 读取。`board.fade` 仍由
宿主时间曲线 snap。另修正选中宫关系 holder 与 `row1.r` 槽重名的问题，holder
改为 `row1.extra`。

验证：默认 `--selftest` PASS（70 帧，0 diagnostics）；`--pan 1 --select 4`
截图 0 diagnostics；`scripts/lap_smoke.py` 30 项 PASS。详见
[`LIBLIUI-2026-12-21-PERSISTENT-CHANNELS.md`](LIBLIUI-2026-12-21-PERSISTENT-CHANNELS.md)。

---

## 第 41 轮 · B-732 UI chip 自动测量

libliui 在 `e0135a0` 让 `Kind::ui` 的 `ui="chip"` 调用 `ui::measure_chip`，
未定轴吸收测量值；应用注册 `"chip"` 回调（`ui::draw_chip`），存盘按钮改为
UI chip，宽度 Hug、高度 28，id 仍为 `ctl.action.save`。

验证：默认 `--selftest` PASS（70 帧，0 diagnostics）；`scripts/lap_smoke.py`
30 项 PASS；截图确认存盘按钮对齐；libliui `core.xun`、ABI/API 通过。详见
[`LIBLIUI-2026-12-21-UI-CHIP.md`](LIBLIUI-2026-12-21-UI-CHIP.md)。

---

## 第 42 轮 · B-733 ThemeSet 多套命名主题

libliui 在 `8773f99` 增加 `ThemeSet`，`standard()` 提供 contrast/dark/light。
应用 `--theme` 增加 `contrast`；`make_theme` 从标准 ThemeSet 按名 clone 基础
主题，再叠加 theme file/accent/brand；运行时主题按钮切回 light/dark。

验证：默认 `--selftest` PASS（70 帧，0 diagnostics）；`--theme contrast --selftest`
PASS（70 帧，0 diagnostics）；contrast 截图成功；`scripts/lap_smoke.py` 30 项
PASS；libliui `ui.theme_cpp` 通过。详见
[`LIBLIUI-2026-12-21-THEME-SET.md`](LIBLIUI-2026-12-21-THEME-SET.md)。

---

## 第 43 轮 · 动画帧泵 P0 与诊断不变量 P1

P0：board.fade、fx hover/press/select、弹层渐隐、导航指示条和侧栏滚动改成
Scene 通道；主循环用独立的 `needs_rebuild`，纯动画帧只 `scene.advance` +
重新 solve。libliui 侧新增 B-734 `Layout::scroll_y_channel`（`2f21423`）。
验证：无交互启动 12 帧 `rebuilds 1/0 needs`；`--selftest --stats` 70 帧
`rebuilds 65/7 needs`；默认 selftest PASS（0 diagnostics）；lap_smoke 30 项
PASS。

P1：`--selftest` 启动时构造选中宫 0..9 与术语弹层的纯 Scene 诊断矩阵，
要求 solve 为 0 diagnostics；11 项全部通过。详见
[`LIBLIUI-2026-12-21-ANIMATION-PUMP.md`](LIBLIUI-2026-12-21-ANIMATION-PUMP.md)。
