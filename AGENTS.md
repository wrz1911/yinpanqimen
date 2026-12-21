# yinpanqimen · 项目记忆

## 目标与边界

用 libliui 的**巽为风**（`libliui/xun.hpp`）画一个三栏式阴盘奇门前端：左栏六种盘型、
顶部信息区、中间九宫盘面、右栏信息与功能区。

- 前端只负责"画"和"把输入翻译成意图"；排盘、规则、历史、持久化都在后端。
- 后端接口是 `ChartSource`（默认实现直接包 libqimen 的 `create_chart_data`）与
  `IntentSink`。前端不含任何业务状态机。
- 这是一次框架实验：巽为风与 Canvas 都还不成熟，做不成由后端接手。

## 用户决定（2026-12-21）

| 项 | 决定 |
|---|---|
| 位置 | 独立项目 `~/jing/yinpanqimen`（不放在 libliui 仓库内） |
| 数据 | 链接真实 libqimen |
| 交互 | 做一层最小状态（悬停 / 选中 / 切盘型 / 滚轮 / 意图回调），不含业务 |
| 验证 | 在用户当前 Wayland 会话里跑并截图 |
| 视觉 | 浅色（Paper）默认、克制、不追求华丽；允许 custom leaf 用 Canvas 补质感 |
| 编译基线 | **C++26 硬基线**（CMake `cxx_std_26` + `src/baseline.hpp` 强制包含守卫；依赖脚本显式传 26）；本项目与领域依赖统一 `-O3 -march=native` |
| 交接 | 前端功能到第 19 轮；第 21 轮复验 B-703…B-714，第 22 轮采用 B-715 动画原语，第 23 轮采用 B-716 主题颜色覆盖，第 24 轮采用 B-717 rich runs，第 25 轮采用 B-718 rich 省略号/shrink，第 26 轮采用 B-719 ColorMix 颜色插值，第 27 轮采用 B-720 Theme 全 token 覆盖，第 28 轮采用 B-721 custom leaf→ui::Canvas 桥接，第 29 轮采用 B-722 字体族公开入口，第 30 轮采用 text_align / aspect 与 X-08/X-09 修正，第 31 轮弹层改用 layout_exempt 单 Scene，第 32 轮采用 B-724 grid fill 内容盒，第 33 轮采用 B-725 alternate 字体族与按节点 font_family，第 34 轮采用 B-726 AnimatedValue 值通道，第 35 轮采用 B-727 Theme 自定义 token 与主题文件，第 36 轮采用 B-728 UI 控件节点，第 37 轮采用 B-729 UI button 自动测量，第 38 轮采用 B-730 Scene 动画值通道，第 39 轮采用 B-731 AnimatedValue 默认响应与 Scene 推进，第 40 轮持久化 Scene 导航通道并修正选中宫位 ID，第 41 轮采用 B-732 UI chip 自动测量，第 42 轮采用 B-733 ThemeSet 多套命名主题，第 43 轮完成动画帧泵 P0 与诊断不变量 P1；后端待办与坑见 [`docs/HANDOVER.md`](docs/HANDOVER.md) |

## 环境与构建

```sh
# 领域依赖 → 项目内前缀（只读引用 ~/jing 源码，不改源仓库）
./scripts/build-deps.sh

# 本项目
cmake -S . -B build -G Ninja && cmake --build build -j 8

# 运行（DSH 的 shell 不继承图形会话变量，必须显式给）
WAYLAND_DISPLAY=wayland-1 XDG_RUNTIME_DIR=/run/user/1000 \
  ./build/yinpanqimen --pan 1 --select 4 --screenshot /tmp/out.png --quit-after-ms 8000
```

- libliui **没有安装到系统**（pkg-config 无、build 树里没有 `libliuiTargets.cmake`），
  所以 CMakeLists 手工声明 imported target，只读引用
  `~/jing/libliui/include` 与 `~/jing/libliui/build/liblibliui_{ui,core}.so`。
- libqimen / tyme4cpp 用 GCC 16 构建（`-freflection -fcontracts`），本项目用 Clang 23
  链接它们：已验证可行。Clang 只是把 `-freflection` 当未使用参数警告；不要 include
  `qimen/reflect.h`（它需要真正的 reflection）。
- C++26 是硬基线：`project()` 之前就用 `-std=c++26` 探测编译器，每个目标声明
  `cxx_std_26`，`src/baseline.hpp` 被 `-include` 带进每个翻译单元（`__cplusplus <
  202400L` 即 `#error`）。
- 窗口捕获是预乘 BGRA8、物理像素（scale 1.5 → 1440×900 逻辑 = 2160×1350）。

## 巽为风能力边界（已验证，读 xun.hpp）

- 颜色 token 仍只有 22 个 `ThemeColor`（含五行色 wood/fire/earth/metal/water）；
  B-716/B-720 起所有颜色与度量 token 可覆盖。字号只有 9 个 `TextRole`；`Style`
  没有阴影 / 渐变 / 字重。B-722 起字体族可在应用级选择，但没有每节点 face。
- B-703…B-714 后新增：`hit_transparent`、`HitResult::chain`、`layout_exempt`、
  `Style::text_align`、`Node::spans`（B-717 起支持逐 span TextRole）、
  `Layout::aspect`、`Style::text_scale`、`Layout::shrink_text`。
- B-715 后新增公开 header-only `libliui::ui::Bezier` / `Spring` / `ease`；
  yinpanqimen 的 `src/motion.hpp` 已改为转发它，保留自己的 `pace`。
- B-716 后 `--accent #RRGGBB` 通过 `Theme::with_color` 覆盖主题 accent；
  不传选项时仍用内置 Light / Dark。B-720 的 `with_metric` 暂未在应用中使用。
  B-721 的 `Canvas::from_native` 用于 hairline leaf 调 `ui::Canvas::draw_separator`。
  B-722 的 `--font-latin/cjk/numeric/lyrics` 设置窗口与 Engine 的同一组字体族。
  B-723 起工具按钮/窗口按钮用 text_align 居中，弹层卡片用 aspect 推导高度。
  第 31 轮起术语弹层作为主 Scene 的 layout_exempt 子节点，不再单独 solve/draw。
  B-724 起 grid 的 fill 只画内容盒；盘面 marks 仍画外带与暗干。
  B-725 起 `--font-alt` 配 alternate 族，盘面角色按 `Style::font_family` 切换。
  B-726 起 `NavAnim`/`NodeAnim` 使用 `motion::AnimatedValue`，宿主仍推进 dt。
  B-727 起 `--brand` 设置 Theme 自定义色，`--theme-file` 加载主题覆盖。
  B-728 起工具栏“历史”是 `Kind::ui`，走 UiRegistry/`ui::draw_button`；
  B-729 起其宽度为 Hug，由 `ui::measure_button` 测量。
  B-730 起 board.fade 与 nav.select.* 通过 Scene::animations 通道取值；
  B-731 起 NavAnim/NodeAnim 写 response/bounce 后调用单参 advance。
  第 40 轮把 nav.select.* 持久化进 Scene，每帧 Scene::advance 后回写
  view.nav_anim.select；选中宫关系角标 holder 改用 row1.extra 避免重复 id。
  B-732 起存盘按钮为 Kind::ui ui=chip，宽度 Hug。
  B-733 起 ThemeSet::standard() 提供 contrast/dark/light；--theme contrast 可选择。
  第 43 轮把 board.fade/fx/popup/nav/scroll 都变成 Scene 通道，动画帧默认
  不 rebuild；--selftest 启动时跑选中宫 0..9 + 术语弹层的诊断矩阵。
- B-717 后 `Node::spans` 的每个 span 可带 `text_role`；顶部四柱已经改成
  rich-runs 文本节点，宫内的逐字节点因术语命中 id 仍保留。B-718 又让
  省略号显示与 `shrink_text` 保留 span 样式。
- `draw_plan` 只用 `fill_rect` / `stroke_rect` / `draw_text_runs` / `push_clip`。
  质感靠 `Kind::custom` + `LeafRegistry`（本项目 `src/leaves.cpp`）。
- 布局要点：
  - 一行里"左 / 中 / 右"三个元素要靠 **3 个等宽 `column`**，各自 `align_x`
    （`overlay` 的 align 是父级统一的；`row` 的 `align_x` 是整组对齐）。
  - `custom` 节点两个轴都要显式 `Fixed`/`Fill`（否则 `custom_leaf_needs_size`）。
  - `grid` 高度 exact 时子节点高度 `Fill` 才按行分配。
  - `scroll` 的偏移是显式输入，滚轮由应用写入。
  - 解析顺序：role recipe → recipe 的 state_style → node.style → node.state_style。
- `text_align` 已可用，但本项目仍未采用；多色混排仍用逐字节点（当前实现保留
  字距与逐字命中）；顶部四柱已改用 B-717 的 rich runs，宫内干仍拆节点。
- `layout_exempt` 已可用；弹层仍是独立 Scene，未重构进主 Scene。
- `hit_transparent` 已用于 `board.marks` / `board.fade`；几何命中兜底已删除。

## 本项目踩过的坑

1. ~~**`board.marks` 挡住命中**~~（已修，B-703）：盘外暗干 / 驿马 leaf 覆盖整个
   盘面；现在 `board.marks` / `board.fade` 设 `hit_transparent`，原 `palace_at` /
   `term_key_at` 几何兜底已删除。详见 `docs/LIBLIUI-2026-12-21.md`。
2. **稳定 id 前缀长度**：`"board.palace."` 是 13 字符、`"side.actions."` 是 13 字符，
   写错会让命中归不到可交互节点（自测抓到）。
3. **`add_compile_options` 要拆分**：把 `"-O3 -march=native"` 整串传进去会被当成一个
   带空格的参数；用 `separate_arguments`。
4. **编译器要在 `project()` 之前定**：否则 CMake 先用默认 `c++` 探测。
5. **grid 底色会染到 padding**：`grid.style.fill` 画的是整个 box；盘外带要由 marks leaf
   盖回窗口底色。
6. **宫格圆角会让格线断开**：`gap=1` + 圆角只留下交叉点小圆点；宫格用直角。
7. **窗口太矮时宫内文字溢出**（字号固定）：设了 `set_min_size(1024, 680)`。巽为风
   现在有 `Style::text_scale`（B-711）和高度有界的 `Layout::shrink_text`（B-713），
   本项目尚未接入；不能据此删掉最小尺寸。

## libqimen 要点

- `create_chart_data(ChartDataOptions)` 是六种盘型的统一入口，返回
  `std::expected<ChartData, std::string>`。
- `palaces` 是 0-based 存储，`operator[](宫号 1–9)`。
- `PalaceData` 的 `four_corner_word` / `human_deity` / `earth_deity` / 十二长生工厂不填；
  四维字与人 / 地八神取 `ChartData::xuan_nv_corners` / `human_deities` / `earth_deities`。
- 心盘 `palaces` 为空、原盘在 `background_palaces`（前端把空宫画成淡色底图）。
- 没有公开的"单字 → 五行"查询；`src/palette.hpp` 里的映射只用于着色。
- 无时区 / 真太阳时；`now_year` 要显式传；`custom_ju` 必须配 `custom_ju_yinyang`。

## 框架使用笔记

对 libliui / LAP / 巽为风的看法与"前端还缺什么"的清单见
[`docs/FRAMEWORK-NOTES.md`](docs/FRAMEWORK-NOTES.md)（含已验证 / 推测 / 未验证标
注）；2026-12-21 这轮 libliui 更新的复验状态见
[`docs/LIBLIUI-2026-12-21.md`](docs/LIBLIUI-2026-12-21.md)，动画原语采用记录见
[`docs/LIBLIUI-2026-12-21-MOTION.md`](docs/LIBLIUI-2026-12-21-MOTION.md)，主题
颜色覆盖记录见
[`docs/LIBLIUI-2026-12-21-THEME.md`](docs/LIBLIUI-2026-12-21-THEME.md)，rich runs 边界见
[`docs/LIBLIUI-2026-12-21-RICH-EDGE.md`](docs/LIBLIUI-2026-12-21-RICH-EDGE.md)，颜色插值采用见
[`docs/LIBLIUI-2026-12-21-COLORMIX.md`](docs/LIBLIUI-2026-12-21-COLORMIX.md)，Theme 全 token 覆盖见
[`docs/LIBLIUI-2026-12-21-THEME-TOKENS.md`](docs/LIBLIUI-2026-12-21-THEME-TOKENS.md)，ui 桥接见
[`docs/LIBLIUI-2026-12-21-UIBRIDGE.md`](docs/LIBLIUI-2026-12-21-UIBRIDGE.md)，字体采用见
[`docs/LIBLIUI-2026-12-21-FONTS.md`](docs/LIBLIUI-2026-12-21-FONTS.md)，采用与诊断修正见
[`docs/LIBLIUI-2026-12-21-ADOPTION.md`](docs/LIBLIUI-2026-12-21-ADOPTION.md)，弹层集成见
[`docs/LIBLIUI-2026-12-21-POPUP.md`](docs/LIBLIUI-2026-12-21-POPUP.md)，grid fill 修正见
[`docs/LIBLIUI-2026-12-21-GRIDFILL.md`](docs/LIBLIUI-2026-12-21-GRIDFILL.md)，alternate 字体见
[`docs/LIBLIUI-2026-12-21-FONT-ALT.md`](docs/LIBLIUI-2026-12-21-FONT-ALT.md)，动画值通道见
[`docs/LIBLIUI-2026-12-21-ANIMATED.md`](docs/LIBLIUI-2026-12-21-ANIMATED.md)，主题文件见
[`docs/LIBLIUI-2026-12-21-THEME-FILE.md`](docs/LIBLIUI-2026-12-21-THEME-FILE.md)，UI 节点见
[`docs/LIBLIUI-2026-12-21-UI-NODE.md`](docs/LIBLIUI-2026-12-21-UI-NODE.md)，自动测量见
[`docs/LIBLIUI-2026-12-21-UI-MEASURE.md`](docs/LIBLIUI-2026-12-21-UI-MEASURE.md)，Scene 通道见
[`docs/LIBLIUI-2026-12-21-SCENE-CHANNEL.md`](docs/LIBLIUI-2026-12-21-SCENE-CHANNEL.md)，默认响应见
[`docs/LIBLIUI-2026-12-21-MOTION-DEFAULTS.md`](docs/LIBLIUI-2026-12-21-MOTION-DEFAULTS.md)，持久化见
[`docs/LIBLIUI-2026-12-21-PERSISTENT-CHANNELS.md`](docs/LIBLIUI-2026-12-21-PERSISTENT-CHANNELS.md)，chip 测量见
[`docs/LIBLIUI-2026-12-21-UI-CHIP.md`](docs/LIBLIUI-2026-12-21-UI-CHIP.md)，多主题见
[`docs/LIBLIUI-2026-12-21-THEME-SET.md`](docs/LIBLIUI-2026-12-21-THEME-SET.md)，帧泵与诊断见
[`docs/LIBLIUI-2026-12-21-ANIMATION-PUMP.md`](docs/LIBLIUI-2026-12-21-ANIMATION-PUMP.md)。

逐轮遇到的问题（现象 / 复现 / 定位 / 建议 / 本项目处理）见
[`docs/USAGE-NOTES.md`](docs/USAGE-NOTES.md)。后端从
[`docs/HANDOVER.md`](docs/HANDOVER.md) 接手。验证与复现工具：
`./build/yinpanqimen --selftest`（23 项断言）、`python3 scripts/lap_smoke.py`
（30 项 LAP 断言）、`./build/yinpanqimen_probe [fill|align|app|terms|bench]`、
`./build/yinpanqimen --stats`。

开发过程（每轮做了什么、怎么验证、关键发现）见
[`docs/DEVLOG.md`](docs/DEVLOG.md)。

## 调研来源

- libliui：`docs/LLM-NATIVE.md`、`docs/LLM-LEXICON.md`、`docs/LLM-RECIPES.md`、
  `docs/XUN-WEI-FENG-STYLE.md`、`docs/XUN-JSON.md`、`docs/CANVAS-USAGE.md`、
  `docs/THEMING.md`、`include/libliui/xun.hpp`。
- 参考实现（未照搬）：`~/jing/libliui/examples/qimen`（原生奇门 Demo）、
  `~/jing/yinpanqimen-qt`（Qt 成品）、`~/jing/daojiayinpan`（更早的 JS 版）。
- 外部前人经验（巽为风设计草案 §4/§16 已调研）：W3C Design Tokens、Yoga、
  Flutter constraints、A2UI / MCP Apps 的 agent-native UI 调研。
