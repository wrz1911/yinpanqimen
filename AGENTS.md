# yinpanqimen · 项目记忆

## 目标与边界

基于主线 libliui 实现一个完整的阴盘奇门桌面应用：左栏六种盘型、顶部信息区、
中间九宫盘面、右栏信息与功能区。界面用 libliui 的**巽为风**（`libliui/xun.hpp`）、
公开 UI / Canvas 与 Wayland 窗口实现；排盘、释义、命理与历史由独立领域库
libqimen 提供。界面与领域库已经连接，可直接运行。

- **应用定位**：这是一个正常应用程序，不是待后端填充的前端骨架。用户 2026-12-25
  明确：性质是“基于主线 libliui 实现的完整应用程序”，不再是“前端”。
- **职责分层**：应用层负责 `ViewState`、纯函数 `build_scene`、输入翻译与展示；
  领域库负责算法、规则、数据与持久化。应用层不负责任何排盘规则，也不把领域
  真源复制进 UI；业务状态由领域库 / 宿主拥有，应用只持临时交互态。
- **领域接口**：通过 `ChartSource`（默认实现直接包 libqimen 的
  `create_chart_data`）、`TermSource`、`MingLiSource`、`HistorySource` 取数据，
  通过 `IntentSink` 把用户意图交回应用 / 领域库。鼠标、键盘、LAP、AT-SPI 动作走
  同一条意图路径。分层规范见 `~/jing/libliui/docs/APP-LAYERING.md`。
- 存盘 / 历史 / 导出已有 `HistoryStore` 本地实现与 HTTP + SQLite 服务端实现
  （`--state-dir` / `--history-url`）。

## 用户决定（2026-12-21）

| 项 | 决定 |
|---|---|
| 位置 | 独立项目 `~/jing/yinpanqimen`（不放在 libliui 仓库内） |
| 数据 | 链接真实 libqimen |
| 交互 | 做一层最小状态（悬停 / 选中 / 切盘型 / 滚轮 / 意图回调），不含业务 |
| 验证 | 在用户当前 Wayland 会话里跑并截图 |
| 视觉 | 浅色（Paper）默认、克制、不追求华丽；允许 custom leaf 用 Canvas 补质感 |
| 编译基线 | **C++26 硬基线**（CMake `cxx_std_26` + `src/baseline.hpp` 强制包含守卫；依赖脚本显式传 26）；本项目与领域依赖统一 `-O3 -march=native` |
| 时间口径 | 不做真太阳时 / 时区换算；直接用输入的时辰 / 本地时间 |
| 多用户 | **不做**——这是单用户排盘程序；历史服务的多用户隔离 / 多租户不列入待办 |
| Mini 真实合成器手测 | 用户 2026-12-21 已在真实合成器上测过双击中宫 / 切换 / 还原，没问题；用户同日决定 Mini 只用工具栏按钮 + 左键双击中宫，**不做右键菜单 / 命令入口** |
| B 组视觉/行为（20:20 决定） | B1 图标对齐 Qt；B2 页签 + 折叠按 Qt 类似、我们的实现；B3 命理列式表格交 libqimen 模块；B4 配色按 Qt 口径；B5 时间改下拉；B6 主题选项保留我们的 |
| 交接 | **第 78 轮起后端同时接手界面层（历史记录）**：完整操作手册见 [`docs/BACKEND-HANDOFF.md`](docs/BACKEND-HANDOFF.md)（代码地图 / 改动流程 / 待办与归属 / 约定 / 验证）；交接心得与坑见 [`docs/HANDOVER.md`](docs/HANDOVER.md)；所有已完成 / 历史文档归档在 [`docs/history/`](docs/history/README.md) |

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
- **2026-12-25 与 libliui 主线同步**：主库 B-791..B-820 的公开 UI/巽为风新增
  （behavior/measured layout/scroll/a11y/popup、文本样式覆盖、min/max、wrap、
  grid 跨格、Hug 行高 Fill、虚拟化、交互绑定、C ABI、why/where）均为追加字段或
  本应用未使用的接口；本仓库源码无需修改。主库 `xun.hpp` 的 `uses_grid_spans`
  曾漏 `inline`，多翻译单元链接会 multiple definition，已在 libliui `ac7c75a`
  修复并加入 `core.xun` 多 TU 链接回归。本应用已用最新 Release 与 Debug
  libliui 重建，`yinpanqimen_probe golden` 18 例与 `--selftest` 通过。
  默认 `build/` 是 libliui Debug 构建树，需先重建 libliui；要跟 Release 库可用
  `-DLIBLIUI_BUILD=~/jing/libliui/build-jing-release`。
- 应用分层规范见 `~/jing/libliui/docs/APP-LAYERING.md`（领域库 / 框架库 / 应用层
  的依赖方向、接口与状态所有权、测试与升级约定；本项目是该规范的参考实现）。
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
- `text_align` 已采用（工具按钮、窗口按钮的标签居中）；多色混排用 B-717 的
  rich runs（顶部四柱已改），宫内干因术语命中 id 仍拆逐字节点。
- `layout_exempt` 已采用：第 31 轮起术语弹层是主 Scene 的 layout_exempt 子节点，
  不再单独 solve / draw（见 `src/scene.hpp`）。
- `hit_transparent` 已用于 `board.marks` / `board.fade`；几何命中兜底已删除。

## 已完成轮次（归档）

第 1–77 轮全部完成，逐轮记录都在 [`docs/history/`](docs/history/README.md)：
[`AGENTS-ROUNDS-60-77.md`](docs/history/AGENTS-ROUNDS-60-77.md)（第 64–77 轮小节）、
[`AGENTS-ROUNDS-44-59.md`](docs/history/AGENTS-ROUNDS-44-59.md)（第 44–59 轮小节）、
[`HANDOVER-ROUNDS-60-77.md`](docs/history/HANDOVER-ROUNDS-60-77.md) 与早前的
ROUNDS-21-43 / 44-59、[`DEVLOG.md`](docs/history/DEVLOG.md)。
当前有效的能力边界、用户决定、踩坑与要点都在本文件其余部分。

## 本项目踩过的坑

1. ~~**`board.marks` 挡住命中**~~（已修，B-703）：盘外暗干 / 驿马 leaf 覆盖整个
   盘面；现在 `board.marks` / `board.fade` 设 `hit_transparent`，原 `palace_at` /
   `term_key_at` 几何兜底已删除。详见 `docs/history/LIBLIUI-2026-12-21.md`。
2. **稳定 id 前缀长度**：`"board.palace."` 是 13 字符、`"side.actions."` 是 13 字符，
   写错会让命中归不到可交互节点（自测抓到）。
3. **`add_compile_options` 要拆分**：把 `"-O3 -march=native"` 整串传进去会被当成一个
   带空格的参数；用 `separate_arguments`。
4. **编译器要在 `project()` 之前定**：否则 CMake 先用默认 `c++` 探测。
5. ~~**grid 底色会染到 padding**~~（B-724 已修：`grid.style.fill` 只画内容盒）；盘外带
   仍由 marks leaf 画。
6. **宫格圆角会让格线断开**：`gap=1` + 圆角只留下交叉点小圆点；宫格用直角。
7. **窗口太矮时宫内文字溢出**（字号固定）：设了 `set_min_size(1024, 680)`。第 44 轮
   起紧凑布局里两字干用 `Style::text_scale = 0.85`、缩略图改用 Fill + aspect 1，
   1100×720 与 1024×680 诊断归零；固定高度按钮 / 胶囊文字已接入
   `Layout::shrink_text`；最小尺寸仍是 1024×680（宽度溢出不由 shrink_text 解决）。
8. **agency 泵必须单飞**：同一时刻最多挂一个 tick（`agency_tick_pending`）；退出先置
   `stopping` 停泵。旧写法每 16ms 无条件 `post` 会饿死主循环（帧 / 窗口事件 / 退出全卡）。
9. **帧内 solve 与 LayoutCache**：libliui B-740 起缓存键含节点引用的动画通道当前值，
   帧内 solve 可传 `&layout_cache`（`--stats` 有命中）；若动画样式又被冻住先查缓存键。
   修前曾致真实启动盘面发灰（第 72 轮），归档见 history/USAGE-NOTES / HANDOVER-ROUNDS。
10. **状态重置点**：弹层打开 / 关闭、切盘型、`apply_snapshot`、换盘时清相关 pending
    （`text_focus`/`text_buffer`、`history_date_*`、`mingli_panel_scroll`、`side_scroll`、
    各类弹层 state）；加新状态字段时照这些位置清。
11. **文本编辑**：统一 `text_focus` + `text_buffer`；`callbacks.key` 处理 Enter/Esc，
   `callbacks.text_input` 收字符，帧回调里 `TextInputState` 锚点按 `text_focus` 映射到
   节点 id（IME 用）；历史日期等输入校验失败提示且不改值。
12. **命理面板 / 应用测试约定**：交互 id 沿用 `ctl.mingli.*` 语义（大运同值重复格只首个
   可点），其它术语 `ctl.mingli.panel.term.<t>.<r>.<c>.<b>.<k>`；`lap_smoke.py` 的
   `ctl.mingli.` 计数排除 `ctl.mingli.panel.`；改结构要同步 selftest / lap_smoke /
   probe golden（`--write` 前确认 0 诊断）。

## libqimen 要点

- `create_chart_data(ChartDataOptions)` 是六种盘型的统一入口，返回
  `std::expected<ChartData, std::string>`。
- `palaces` 是 0-based 存储，`operator[](宫号 1–9)`。
- `PalaceData` 的 `four_corner_word` / `human_deity` / `earth_deity` / 十二长生工厂不填；
  四维字与人 / 地八神取 `ChartData::xuan_nv_corners` / `human_deities` / `earth_deities`。
- 心盘 `palaces` 为空、原盘在 `background_palaces`（界面把空宫画成淡色底图）。
- 没有公开的"单字 → 五行"查询；`src/palette.hpp` 里的映射只用于着色。
- 无时区 / 真太阳时换算；本应用按用户输入的时辰 / 本地时间直接使用。`now_year` 要显式传；`custom_ju` 必须配 `custom_ju_yinyang`。

## 框架使用笔记

对 libliui / LAP / 巽为风的看法与“界面层还缺什么”的清单见
[`docs/history/FRAMEWORK-NOTES.md`](docs/history/FRAMEWORK-NOTES.md)（含已验证 / 推测 /
未验证标注）。libliui 更新（B-703…B-743）的复验总表、采用记录与已修条目都在
[`docs/history/`](docs/history/README.md)。

逐轮遇到的问题（现象 / 复现 / 定位 / 建议 / 本项目处理）见
[`docs/history/USAGE-NOTES.md`](docs/history/USAGE-NOTES.md)。**第 78 轮起后端同时
接手界面层（历史记录）**：完整操作手册见 [`docs/BACKEND-HANDOFF.md`](docs/BACKEND-HANDOFF.md)，
交接心得与坑见 [`docs/HANDOVER.md`](docs/HANDOVER.md)。验证与复现工具：
`./build/yinpanqimen --selftest`（99 行 ok，含 29 项场景诊断）、`python3 scripts/lap_smoke.py`
（74 项 LAP 断言）、`python3 scripts/persistence_smoke.py`、
`python3 scripts/font_history_smoke.py`、`python3 scripts/remote_history_smoke.py`、
`python3 scripts/async_history_smoke.py`、`python3 scripts/settings_smoke.py`、
`python3 scripts/last_state_smoke.py`、`python3 scripts/auth_history_smoke.py`、`python3 scripts/xinpan_persist_smoke.py`、`python3 scripts/single_instance_smoke.py`、`python3 scripts/offline_outbox_smoke.py`、`python3 scripts/tls_history_smoke.py`、
`./build/yinpanqimen_probe [fill|align|app|terms|mingli|xinpan|history|popups|bench]`、`./build/yinpanqimen --stats`。

开发过程（每轮做了什么、怎么验证、关键发现）见
[`docs/history/DEVLOG.md`](docs/history/DEVLOG.md)。

## 调研来源

- libliui：`docs/LLM-NATIVE.md`、`docs/LLM-LEXICON.md`、`docs/LLM-RECIPES.md`、
  `docs/XUN-WEI-FENG-STYLE.md`、`docs/XUN-JSON.md`、`docs/CANVAS-USAGE.md`、
  `docs/THEMING.md`、`include/libliui/xun.hpp`。
- 参考实现（未照搬）：`~/jing/libliui/examples/qimen`（原生奇门 Demo）、
  `~/jing/yinpanqimen-qt`（Qt 成品）、`~/jing/daojiayinpan`（更早的 JS 版）。
- 外部前人经验（巽为风设计草案 §4/§16 已调研）：W3C Design Tokens、Yoga、
  Flutter constraints、A2UI / MCP Apps 的 agent-native UI 调研。
