# 使用心得 · 问题清单（仍然有效的条目）

> 2026-12-21。每条给出现象、复现方式、定位、建议与本项目的处理。
> 标注：**已验证** = 亲手复现并确认；**推测** = 读源码/文档得出，未复现；
> **未验证** = 没跑过。
>
> 本页只留**仍然有效**的条目：未修 / 部分修的框架缺口、libqimen 的事实、本项目
> 自己的坑。**已经修掉 / 已删除 / 已复核的条目已迁到
> [history/USAGE-NOTES-RESOLVED.md](history/USAGE-NOTES-RESOLVED.md)**（X-01…X-06、
> X-08、X-09、X-12、X-13、L-01、第 16 轮 L-08、P-11、P-17、P-60）；第 21–43 轮的
> 逐轮采用记录在 [history/USAGE-NOTES-ROUNDS-21-43.md](history/USAGE-NOTES-ROUNDS-21-43.md)；
> 复验总表在 [history/LIBLIUI-2026-12-21.md](history/LIBLIUI-2026-12-21.md)。

复现工具：`./build/yinpanqimen_probe [fill|align|app|bench]`（headless，只 solve
并打印节点 box，不需要窗口）；`./build/yinpanqimen --selftest`（注入输入跑交互断言）。

---

## A. 巽为风（`include/libliui/xun.hpp`）

### X-07 小窗口诊断刷屏（已验证，未解决；B-711/B-713 已提供字号能力，未采用）

- **现象**：1440×640 下一次报 80 条 `row children exceed available height`
  （`board.palace.N.rowM`）。符号字号固定（`TextRole::display`），宫格变矮就溢出。
- **建议**：诊断分级/聚合（同码同节点折叠）；考虑"文字随容器缩放"的约束或
  `min_font_size` 钳制。

### X-10 没有过渡 / 动画原语（已验证；部分已修）

- 原状：状态切换是瞬时的；hover / 选中 / 盘型切换的过渡要应用自己写帧泵。
- 现在：曲线 / 弹簧 / `AnimatedValue`、`Style` ColorMix 与 Scene 动画值通道都有
  了（B-715 / B-719 / B-726 / B-730 / B-731），本应用已采用。仍没有的是求解器
  自动时钟：通道值仍由宿主每帧推进（`scene.advance(dt)` + 自己算曲线）。

### X-11 未验证

`xun_json.hpp` 的 `run_tool` headless 流程（本应用一直直接用 C++）；触屏 / 平板
输入；真实 IME；scale ≠ 1.5 的会话；最小化 / 拖动 / 窗口菜单。
（`LayoutCache` 与全量 solve 的耗时已在第 19 轮补测，见 P-55。）

---

## B. libliui

### L-02 字体族不可选（已验证；B-722/B-725 部分修，应用级五族 + 按节点 alternate）

- 启动日志：`font: /usr/share/fonts/noto/NotoSans-Regular.ttf (+178 fallbacks)`。
  `Fonts` / `FontSpec` 是内部实现（`src/core/detail/text/fonts.*`），公开头没有入口，
  `TextStyle` 也没有 face 字段，只有 9 个 `TextRole` 与 bold/mono 标志。
- B-722 增加 `libliui_core_font_desc`、`Application::set_fonts` 和
  `Engine::create_with_fonts`；应用新增 `--font-latin/cjk/numeric/lyrics`，
  用同一 descriptor 设置窗口与测量。仍没有每节点 face，所以盘面可以整体选
  宋体/楷体。B-725 又增加 `--font-alt` 与 `Style::font_family`，盘面角色可单独
  切到 alternate；仍只有 default/alternate 两个角色，不能按节点指定任意家族名。

### L-03 巽为风与 `libliui::ui` 控件不互通（已验证；B-721/B-728/B-729/B-732 部分修，leaf 可调 `ui::*`、`Kind::ui` 节点、button/chip 自动测量）

- `draw_plan` 只调 Canvas 原语，不调 `ui::*`；ui 控件也进不了 Scene。结果指示条、
  色块、空亡圈这些在 `src/leaves.cpp` 里又实现了一遍。

### L-04 没有安装、build 树里也没有可用的 package config（已验证，绕路）

- `pkg-config` 无 `libliui_core` / `libliui_ui`；`/usr/local` 下没有；
  `build/` 里只有 `libliuiConfig.cmake`，没有 `libliuiTargets.cmake`。
- 独立项目只能手工声明 imported target（`CMakeLists.txt` 里指向源码树 include 与
  `build/liblibliui_*.so`）。
- **建议**：提供 build-tree package，或在 README 写明"从源码树消费"的推荐方式。

### L-05 输入注入与真实输入同路径、无法区分（已验证）

- `inject_pointer` / `inject_key` 与真实输入走同一个窗口回调。自测把悬停断言放在
  注入后隔一帧，被真实鼠标的 move 盖掉；改成"注入后立刻断言"才稳定。
- 这对 LAP 的 `input.inject` 同样成立：宿主与 Agent 谁最后说话，语义上不确定。

### L-06 窗口捕获不含装饰（已验证）

- `capture_next` 只有内容区，KWin 画的标题栏不在里面；截图看整体观感要另用桌面截图。

### L-07 GPU 资源生命周期（推测，未踩到）

- 这轮只用了同步原语。`Gradient` / `Image` / `Layer` / `Material` 的"句柄最后一次
  绘制后即可销毁、GPU 释放延迟到帧边界"规则一旦用上就要时刻记住。

---

## C. libqimen

### Q-01 `-freflection` 传给 Clang 消费者（已验证）

- `Qimen::Core` 的 `INTERFACE_COMPILE_OPTIONS` 带 `-freflection`、
  `INTERFACE_COMPILE_DEFINITIONS` 带 `QIMEN_HAS_REFLECTION=1`。Clang 23 只是警告
  "argument unused"，能编过；但 `qimen/reflect.h` 用到 `std::meta`，Clang 下不能
  include（这轮没包含它）。
- 库本身是 GCC 16 + `-freflection -fcontracts` 构建的，Clang 链接正常。

### Q-02 `PalaceData` 五个字段工厂不填（已验证）

- `four_corner_word` / `human_deity` / `earth_deity` / `heaven_life_stage` /
  `earth_life_stage` 始终为空；四维字与人/地八神要从
  `ChartData::xuan_nv_corners` / `human_deities` / `earth_deities`（0-based）取。

### Q-03 心盘 `palaces` 为空（已验证）

- 原盘在 `background_palaces`；前端把未布的宫画成淡色底图。

### Q-04 没有公开的"单字 → 五行"查询（已验证）

- 只有 `palace_element` 与 `wuxing::si_hai_*`。`src/palette.hpp` 里的映射只用于着色。

### Q-05 时间口径（已验证）

- 无时区、无真太阳时；`now_year` 默认 2026，必须显式传；`custom_ju` 必须配
  `custom_ju_yinyang`。

---

## D. 本项目自身

### P-01 `add_compile_options` 要拆分（已验证）

- 把 `"-O3 -march=native"` 整串传进去会被当成一个带空格的参数
  （`argument to '-O' should be a non-negative integer`）；用 `separate_arguments`。

### P-02 编译器要在 `project()` 之前定（已验证）

- 否则 CMake 先用默认 `c++`（GCC）探测。

### P-03 稳定 id 的前缀长度写错（已验证，自测抓到）

- `"board.palace."` 是 13 字符、`"side.actions."` 是 13 字符，写成 14 / 12 时命中
  归不到可交互节点，点击静默无效。这类错误不会崩、只会"点了没反应"，靠自测发现。
- **建议（对巽为风）**：提供"可交互祖先"查询或命中链，减少应用自己解析 id。

### P-04 宫格圆角 + `gap` 会让格线断开（已验证）

- `grid gap=1` + 宫格 `radius=6` 只在交叉点留下小圆点；改直角后 1px 格线完整。

### P-05 自测断言依赖窗口尺寸（已验证）

- 右栏是否超高取决于窗口高度，"滚动后偏移 > 0"在 900 高时不成立；改成验证
  `scroll` 意图被发出。

### P-06 屏幕与缩放（已验证）

- 本机屏幕逻辑分辨率 1707×914（物理 2560×1371，scale 1.5）；请求 1920×1080 会被
  clamp 到屏幕可用区。

---

## 第 6 轮 · 界面完整性（顶部控件 / 长生注音 / 外圈上盘）

### P-07 盘外带与宫内行高的预算（已验证）

- **现象**：加外圈（+44px）与长生注音（每行 +10px）后，48 条
  `column children exceed available height (need 54, have 50)`。
- **处理**：暗干带 26 → 22px、宫内上下 padding 10 → 6px，外圈 56 → 44px。
- **根因**：字号固定（`TextRole::display` + `micro`），宫格变小只能挤 padding。
  这是 X-06 / X-07（没有按容器缩放的字号）的直接后果——功能每加一层就要重新
  配一次预算。

### P-08 竖排外圈位放不下五个字（已验证，有损）

- 外圈竖排位只有 44px，"神后子·建"五个字需要约 54px。竖排时取前 3 个字，
  完整文本仍在右栏卡片里。

### P-09 寄宫暗干两字在 22px 带里挤压（已验证）

- 暗干带收窄后，两字暗干（如"癸庚"）用 caption 字号放不下，换成 micro。

### P-10 控件标签要显示后端实际采用的值（已验证）

- `view.request.shanxiang_year` 默认是 0，直接显示会写成"年份 0"；标签改用
  `chart.shan_xiang->year`（后端实际采用值）。

---

## 第 7 轮 · 布局与美工（工具栏 / 卡片化分块）

参考：`~/jing/yinpanqimen-qt` 的顶栏与信息条布局；`~/Src/lyren` 的配色层次
（`src/ui/theme.hpp`）。

### P-12 行高预算是第三次手动配（已验证）

- **现象**：加顶栏（约 49px）后又是 48 条 `need 54, have 50`。
- **处理**：信息区上下 padding 18 → 12、body 上下 4/12 → 2/8、宫内上下 padding
  6 → 4、外圈带 44 → 40。
- **根因**同 P-07：字号固定，盘面高度每被占一次就要重新挤一遍。这三次（外圈、
  工具栏、卡片化）都是同一个问题的不同表现，建议框架提供"文字随容器缩放"或
  `min_font_size`。

### P-13 大分块用 overlay 实现（已验证）

- 分块卡片 = `Kind::overlay`：下层 `ypq.card` leaf 画阴影 + surface 底 +
  `surface_edge` 1px 结构边 + 圆角 12，上层是内容。背景 leaf 不拦截命中（overlay
  逆序遍历，内容在上）。

### P-14 盘外带盖的是窗口底色（已验证，刻意）

- `board.marks` 把盘外带盖回 `bg`，而宫格是 `surface`，于是盘面呈现"灰底白格"，
  比之前"盘外带 = 卡片底色"更有层次。保留。
- 第 18 轮起外带改为 `bg` 与 `surface` 的中间色（更淡一点），让九宫更浮起来。

### P-15 lyren 的层次可以直接用 libliui 的 22 色（已验证）

- lyren 的层次是 `bg → surface（卡片）→ fill`（`text @4.5%` 的安静容器）+
  `surface_edge`（`text @4.5%` 的 1px 结构边）+ radius 10 / sheet 12。
  libliui 的 `faint` / `fill` / `line` / `surface_edge` 正是这四个派生色，
  不需要自己算；`accent` 固定为 Paper 的 `#c4323b`（朱砂），恰好合用。
- lyren 另有 5 套色板与 8 个 accent 预设，libliui 只带 Paper / Obsidian，且
  Theme 不可写（见 L-01），这次用不上。

### P-16 `ctl.*` 的 id 解析（已验证）

- 顶栏控件的 id 形如 `ctl.<group>.<name>[.<action>]`，值文本不带 `ctl` 前缀。
  解析时先去掉 `.label` / `.value` / `.holder` 叶子段，超过 3 段取到第 3 个 `.`。
  这类约定靠自测兜底（写错只会"点了没反应"）。

---

## 第 8 轮 · 术语释义弹层 / 心盘布盘编辑器

### P-18 content 表的键是显示名（已验证）

- `shen_full` / `xing_full` / `men_full` 的键是全名（"值符" / "天任" / "杜门"），
  要先用 `names::deity_full_name` / `star_full_name` / `gate_full_name` 把简称换过去；
  `gan_full` 的键就是天干本身。写错只会静默查不到。

### P-19 弹层遮罩不用主题 shadow（已验证）

- 浅色主题的 `shadow` token 太淡，0.38 alpha 几乎盖不出层次；遮罩改用固定半透明黑。

### P-20 "弹层外的居中容器"也算遮罩（已验证）

- 弹层是 `overlay(scrim, center column)`，center 铺满并盖在 scrim 上；点卡片外的
  区域命中的是 `popup.center` 而不是 `popup.scrim`。两者都归到遮罩。

### P-21 `switch` 的 case 里声明变量要加花括号（已验证）

- `case PointerEventType::press:` 里声明 `const std::string term_key` 会让后面的
  case 报 "jump bypasses variable initialization"。

---

## 第 9 轮 · 玄女环 / 金口诀 / 山向副盘

### P-22 缩略图的尺寸预算（已验证）

- 56px 的缩略图里每宫只有约 18px：最初每宫两行四字（天盘干+九星 / 地盘干+八门）
  全部叠成一团。改成每宫一行"九星 + 八门"、字号 8px 才可读。

### P-23 同一份数据在两处要跟着同一状态走（已验证）

- 外圈模式切换后，盘外圈（leaf）与右栏"外圈"卡都要跟着换；只改一处会出现
  "盘上是玄女、卡片里是天门地户"。

### P-24 `ChartSource::fetch` 需要带上地分（已验证）

- 金口诀的地分是 `create_jinkou_panel(options, mode, difen)` 的独立参数，不在
  `ChartDataOptions` 里，所以后端接口多了个 `jinkou_difen`；请求键也要含它，
  否则改地分后 `rebuild` 不会重新取数。

---

## E. 已排除的误判

- **"顶部四柱偏左约 50px"**：看截图量出来的怀疑。`yinpanqimen_probe app` 显示
  `top.pillars.row center=720.00`（viewport 1440，中线 720），三个 `fill(1)` 列各
  461.33 宽，`align_x=center` 的 hug 子节点也精确居中。**巽为风的 Fill 分配与
  `align_x` 没有问题**，是我量错了。

---

## 第 10 轮 · 动画与响应式

参考：`~/Src/lyren` 的 `src/ui/motion.hpp`（MIT）——`Bezier` 计时曲线
（standard / emphasized / exit）+ 以"到达 99% 的秒数"为 response 的 `Spring` +
`pace` 常量。本项目在 `src/motion.hpp` 里按同样的思路重新实现了一份。

### X-14 巽为风曾经没有动画原语，Style 也表达不了插值（已验证；已修，只剩自动时钟）

- **现象**：选中 / 悬停过渡要宿主自己做：按 id 存弹簧状态，每帧推进后**重建
  Scene 并重新 solve**。`Style` 的 `fill` / `text_color` 是主题色枚举，没有
  "两个颜色按 0.4 混合"的值。
- **处理**：背景（底色 + 阴影）交给 custom leaf，leaf 捕获 `ViewState` 读弹簧值；
  文字用两层叠放（普通色 + 强调色，强调层 `opacity` = 选中进度）。
- **成本已测**：第 19 轮 P-55 量过（动画帧中位 3.1 ms）；第 43 轮改为 Scene 通道后
  纯动画帧不重建 Scene（实测中位 1.8 ms）。
- **B-726**：`ui::AnimatedValue` 提供 target/当前值，宿主每帧 advance；Scene/leaf 读取 `value()`；仍没有求解器自动动画时钟。

### P-25 背景 leaf 不能当 row 的子节点（已验证）

- **现象**：把背景 leaf 放进 `row` 并设 `Fill`，它只分到"剩余空间"（行宽减去
  指示条、文字、键帽），于是阴影和底色只盖住左半边。`row` 的 `Fill` 是主轴剩余
  空间分配，不是"铺满父节点"。
- **处理**：item 改成 `overlay`（下层背景 leaf 铺满，上层内容 row）。

### P-26 截图 / 自测模式要跳过淡入（已验证）

- 盘面淡入要 340ms；`--screenshot` 抓的是首帧，会截到半透明的中间态。截图与
  自测模式下不启动淡入。

### P-27 紧凑布局是"减法"（已验证）

- 窗口窄于 1180 时：左栏收成 72px 只留数字、右栏 288、顶栏只留时间与"此刻"、
  金口诀十二课改 2 列、盘面去掉外圈 / 暗干带 / 长生注音（否则 720 高下 102 条
  溢出）。最小窗口放宽到 1024×680。

### P-28 弹簧状态放 ViewState，leaf 捕获引用（已验证）

- `register_leaves` 捕获 `const ViewState &`，弹簧值变化不需要重新注册 leaf；
  只有盘面数据（`chart`）变化才重注册。

---

## 第 11 轮 · 接入 LAP

`src/agency.{hpp,cpp}`：host + World + 节点投影 + action / command / input handler +
`render.snapshot`。验证用 `~/jing/libliui/scripts/lap`（`probe` / `run` / `session` /
`stop`），全部通过。

### P-29 4 段 id 被截成 3 段（已验证，真实功能 bug）

- **现象**：`interactive_id` 里"超过 3 段取到第 3 个 '.'"的规则把
  `ctl.field.year.prev` 截成 `ctl.field.year`。后果：这些 `‹` `›` 既没有投影到
  World，鼠标点 `‹` 也会按 `›` 处理（时间反向错误）。
- **发现方式**：不是自测抓到的，是 `lap` 的 `observe.snapshot` 里缺了这些节点。
- **处理**：去掉截断，只剥离 `.label` / `.value` / `.holder` 叶子段；并把字段 /
  心盘字段的**容器行**判为不可点。自测补了"点 `‹` 时间 −1 小时"。

### P-30 节点名要按结构取（已验证）

- 左栏项是 `overlay(bg leaf, content row(label overlay(plain, accent), keycap))`，
  文本在第 3 层；按"第一个文本子孙"取到的是键帽数字。`nav.pan.*` 直接用盘型名，
  其余优先 `.value` 文本。

### P-31 `command` 的参数是 `args`（已验证）

- 协议里是 `{"name": ..., "args": {...}}`，不是 `arguments`。

### P-32 动态节点要清理（已验证）

- 切到穿壬后 `ctl.jinkou.*` 从快照消失（`projected_` 记录上一轮 id，消失的
  `remove_node`）。

### 接入成本与做法（已验证）

- 稳定 id 直接当 World 节点 id，bounds 取 Plan 的 box；`dispatch_target()` 被鼠标
  与 LAP `invoke` 共用，action / command 都回到同一个 `IntentSink`，没有 Agent
  专用旁路。
- `sync` 每帧一次（可交互节点约 40 个）；`render.snapshot` 用 libliui examples 的
  `AgencyFrameSnapshot`（需要 `nlohmann_json`；PNG 还依赖 `libliui_image`）。
- 未接：`time.control`（动画仍用 `steady_clock`，暂停 World 不会冻结动画）、
  AT-SPI 投影、host-only 节点、事件订阅。

---

## 第 12 轮 · 盘面工具列（Qt 版的右侧开关列）

参考 `~/jing/yinpanqimen-qt/app/main_window.cpp:856-965`（`buildToolColumn`）与
`app/render/board_widget.cpp:686-760`（外圈各模式）。显隐矩阵与外圈互锁照 Qt 版。

### P-33 `render.snapshot` 返回的是上一帧（已验证；B-714 补代次与文档）

- **现象**：`act` 之后立刻 `capture`，拿到的是动作之前的帧——三次 capture 各自
  滞后一拍，"关掉三个开关"那张实际是上一步的时神将。
- **处理**：验证视觉变化要连续 capture 两次（或先看 `observe.snapshot` 的状态，
  再用第二张图确认）。这与 LLM-NATIVE 文档里"轮询到帧变化"是同一件事。
- **第 21 轮补充**：参考 provider 增加 `frame_generation`（B-714），可比较两次
  捕获是否换了代次；本应用复制的 helper 尚未回填，所以仍需按旧办法验证。

### P-34 开关状态要投影到 World（已验证）

- **现象**：工具按钮的节点内容不随开关变化，`observe.snapshot` 的 `seq` 一直
  不动，Agent 从快照里看不出当前开了哪些。
- **处理**：`sync` 时给工具按钮写 `SELECTED` 与 `value`（`on` / `off`）。

### P-35 神将外圈的算法（已验证）

- 取对应柱（年 / 月 / 日 / 时）的地支 → `names::kTwelveGeneralsStartPalace[zhi]`
  → 从该位起依次填 `names::kTwelveGenerals`；左右两侧竖排。
  抽到 `palette::general_ring`，盘外圈 leaf 与右栏"外圈"卡共用。

### P-36 四维字只在玄女模式显示（已验证）

- Qt 版：`PalaceData::four_corner_word` 为空时，仅在玄女模式取
  `xuan_nv_corners`。之前我无条件显示，现在跟随外圈模式。

### P-37 工具列占宽后盘面变窄（已验证）

- 工具列 100px 让宫格变窄，出现 12 条溢出。处理：宫内左右 padding 14 → 8、
  长生注音限制单行（否则折行把行高撑高）。

---

## 第 13 轮 · 三宫通气 / 命理与穿壬右栏

参考 Qt 版：`board_widget.cpp` 的三宫标记（本 / 先 / 后）与右栏命理、穿壬面板。

### P-38 角标不能占一行（已验证）

- **现象**：把"本 / 先 / 后"角标作为一个 `fill×fill` 的 column 塞进宫里，宫内从 3 行
  变成 4 行，行高立刻溢出（18 条）。
- **处理**：角标与空亡圈同放在第 1 行右槽；先天 / 后天宫另用各自颜色的边框。
  残留 3 条 warning 是角标行比八神行略高，不影响显示。

### P-39 四柱详情列要允许折行（已验证）

- 右栏 2 列 grid 的右列放不下"十神 藏干 纳音 地势 自坐 空亡"，`single_line`
  会截成省略号；右栏本来就能滚动，去掉单行限制即可。

---

## 第 14 轮 · 详情词释义 / 宫位详解 / 主题切换

### P-40 浮层节点要在 action 之后同步进 World（已验证；宿主契约已写入文档）

- **现象**：`act` 打开弹层后立刻 `observe.snapshot`，弹层节点还不存在——因为
  投影只在下一帧做；`command` 更糟，handler 之后连帧都没请求。
- **处理**：action / command / intent 之后同步 `solve` 一次并 `sync`（`refresh_world`），
  不等帧。现在 `act` → `observe.snapshot` 能立刻看到 `popup.card` /
  `popup.card.close` / `popup.scrim`，再 `act` 关闭后立刻消失。
- **建议（对 LAP 宿主侧）**：把"动作后刷新 World"作为协议约定写进文档——
  语义动作的响应应当已经反映在同一个 `seq` 之后的快照里。

### P-41 浮层也要投影（已验证）

- 弹层是独立 Scene，最初只有 `popup.scrim` / `popup.card.close` 的 id 规则，
  节点没有进 World，Agent 只能靠坐标注入去关。现在投影成
  `popup.card`（dialog）+ `popup.scrim`（button）+ `popup.card.close`（button），
  都支持 `invoke`。（第 31 轮起弹层改为主 Scene 的 `layout_exempt` 子节点，
  不再是独立 Scene；投影不变。）

### P-42 主题切换要重建 Theme 与 leaf（已验证）

- `Theme` 是不可变句柄；切换时新建 `Theme` 并重新注册 leaf（leaf 捕获了
  `const Theme&`），再重建 Scene。

---

## 第 15 轮 · 移星换斗 / 命理出生时间与姓名 / 穿壬起课参数 / 玄女说明

### P-43 回调必须在 `Window::create` 之前装配（已验证）

- **现象**：姓名编辑的 `text_input` 回调设在 `Window::create(…, std::move(callbacks))`
  之后——callbacks 已经被移进窗口，回调实际没注册，注入的文本全部丢失。
- **处理**：所有 `Window::Callbacks` 字段在 `create` 之前设好。

### P-44 `input.inject` 的 key 名要宿主自己解析（已验证）

- 协议允许给 `keysym` 数值或 `key` 字符串（xkbcommon keysym 名），文档只说
  "宿主收到事件后经 `inject_key` 投递"——把名字转成 keysym 是宿主的事
  （`examples/qimen` 用 `xkb_keysym_from_name`）。不解析的话 `key: "Return"`
  到达回调时 `keysym == 0`，Enter / Esc 都不生效。

### P-45 移星换斗只换显示来源（已验证）

- `palette::rotated_chart(chart, rotation)` 按 Qt 版 `sourcePalace` 的环位映射
  重排九宫内容（宫号不变）；盘面、宫位详情、术语命中都读旋转后的盘，缩略图
  leaf 按节点 id 末尾的 rotation 各自重算。

### P-46 帮助文本走 `TermSource`（已验证）

- 玄女十六诀说明放在 `assets/help/xuannv.txt`（来源：Qt 项目的同名文件），
  `TermSource` 以 `help:xuannv` 读取；`#` 一级标题、`##` 小节。工具列的玄女按钮
  右键打开。

### P-47 `case` 里声明变量要带花括号（已验证，第二次踩）

- `case Intent::Kind::edit_name:` 里没有 `{` 却补了 `}`，把整个 switch 提前关掉；
  编译报 "'case' statement not in switch statement"。与 P-21 同一个坑。

---

## 第 18 轮 · 观感：色彩克制 + 通用反馈过渡

目标："简单但耐看"。做了三件事：收色彩、统一圆角、给所有可交互节点加弹簧反馈，
术语弹层淡入 + 上移。

### P-50 `faint` 不是淡底色（已验证）

- 主题色实测（浅色）：`hover` = 文字 5%、`press` = 文字 9%、`fill` = 文字 5%、
  `surface_edge` = 文字 5%，而 **`faint` = 文字 42%**——它接近次要文字色，不是
  淡底色。之前把 `faint` 当悬停底色用，悬停会变成一块深灰。悬停 / 按下背景应该用
  `hover` / `press`。

### P-51 强调色只留给"当前选中"（已验证）

- 工具列开关的"开"态从实心强调色改成浅底 + 强调色文字；金口诀选中课同理；
  按钮悬停不再换强调色描边。圆角统一为 面板 12 / 卡片 8 / 按钮 6 / 宫格 0。
- 盘外带从窗口底色改成"窗口底色与卡片底色的中间色"，九宫更浮起来。

### P-52 通用反馈层（已验证）

- 每个可交互节点是 `overlay`：下层是 `ypq.fx` leaf（按 Style 画填充 / 描边，
  透明度取 `style.opacity`），上层是内容。悬停 / 按下 / 选中各一层，透明度来自
  `ViewState::anims[id]` 的弹簧，由宿主每帧推进。
- 宫位因此变成 `overlay[base, 关系边框, hover, 选中边框, inner]`——底色从内层
  移到 base leaf，否则反馈层会被内层的填充盖住。
- 覆盖范围：工具按钮、窗口按钮、金口诀课、宫位。**胶囊按钮（宽度 hug）保持即时
  悬停**：hug 宽度的 overlay 里放不了 Fill 的反馈层（Fill 需要有界的父轴）。

### P-53 弹簧条目不能在"收敛到非零"时丢掉（已验证）

- 第一版在弹簧收敛后就从 `anims` 里删掉条目，结果收敛到 1 的（选中宫、选中工具）
  读回去是 0，选中边框消失。规则改成：目标全为 0 且收敛才删；目标非 0 的条目
  留着，只是不再推进。

### P-54 截图 / 自测不做过渡（已验证）

- `--screenshot` 与 `--selftest` 下弹簧直接到位（response = 0），弹层不做淡入，
  否则截到中间态。

---

## 第 19 轮 · 性能测量、右栏滚动平滑、LAP 冒烟脚本

### P-55 过渡动画的帧耗时：不用优化（已验证）

工具：`./build/yinpanqimen_probe bench`（headless）与 `--stats`（应用内逐帧）。

| 场景 | 耗时 |
|---|---|
| `build_scene`（675 节点） | 中位 0.2 ms |
| `solve` 无缓存 | 中位 0.85 ms |
| `solve` + `LayoutCache` | 中位 0.33 ms |
| 重建 Scene + `solve`（缓存） | 中位 0.54 ms |
| 应用内动画帧（solve + draw + World 同步） | 中位 3.1 ms，p90 3.8 ms |
| 应用内静态帧 solve | 0.4–0.5 ms |

- 16.7 ms 的帧预算下，3 ms 的动画帧还有五倍余量；**首帧是例外**（冷启动
  46–53 ms：字形图集、着色器、缓存全 miss），之后不再出现。
- `LayoutCache` 已接进主循环与 `refresh_world`：静态帧的 solve 从约 1.4 ms 降到
  0.45 ms。测量时机器同时跑着 Firefox（load≈3），数字有噪声，量级不变。
- **第 43 轮通道化之后复测**：悬停 / 滚动动画帧中位 1.8 ms、p90 2.2 ms；静态帧
  solve 0.4–0.5 ms；纯动画帧不重建 Scene（`--stats` 里 `rebuilds 1/0 needs`）。
  `--stats` 现在也打印 rebuild 次数。

### P-56 右栏滚动：指数逼近（已验证）

- 滚轮只改 `side_scroll_target`；每帧 `current += gap × (1 − exp(−dt/τ))`，τ = 70 ms，
  差值 < 0.25 px 落位。`--stats` 逐帧打印的 scroll：0 → 55.9 → 105 → 139 → 165 → …
  → 240，约 24 帧（0.4 s）收敛。
- dt 要封顶（1/30 s）：事件后第一帧的间隔常常很大，不封顶的话第一步就跳过大半
  （实测 240 px 的滚动第一帧到了 182 px）。
- 截图 / 自测模式下直接到位。

### P-57 命理出生时间步进器之前根本没接上（已验证，已修）

- `step_field` 支持 `ctl.mingli.*`，但 `dispatch_target` 没有这一分支，点击落到
  默认的 `cycle_param` 上——**鼠标点出生时间步进器一直没反应**。第 15 轮验证时
  只看了"`act` 返回 ok、15 个节点都在"，没看值变没变。
- 冒烟脚本按"值变了没有"断言时查出来的。教训：**`act` 返回 ok ≠ 生效**，LAP
  验证要断言效果。自测也补了这项（点年份 › → 出生时间 +1）和姓名编辑。

### P-58 输入注入之后要立刻同步 World（已验证）

- `hooks.intent` / `hooks.invoke` 之后都调 `refresh_world()`，但 `hooks.pointer` /
  `key` / `text` 没调——注入后紧跟的 `observe.snapshot` 拿到的是上一帧的投影
  （"姓名 张三" 还没提交时的 "张三▏"）。现在三个输入钩子后面也同步 + 请求一帧。

### P-59 窗口 configure 之后要请求一帧（已验证）

- `callbacks.state` 里只 `rebuild()` 不够：libliui 在下一次 `prepare_present` 才
  ack configure 并改 surface 几何，没有新帧就一直不生效——最大化后连续截图尺寸
  不变。状态回调里补了 `request_frame()`。

### P-61 不要让两个实例共用同一个 `--agency` socket 路径（已验证）

- 调试时先后启动的实例用了同一个路径：先退出的实例在 `agency.stop()` 里把路径
  删掉，后启动的实例就"失去 socket"（`lap: no LAP socket`），日志也互相覆盖。
  每次用独立的 socket / 日志名后不再出现。

### 验证工具

- `python3 scripts/lap_smoke.py`：启动应用 → 经 LAP 走 30 项断言（节点、移星换斗、
  宫位、弹层、穿壬、命理、姓名、窗口最大化 / 还原 / 关闭）→ 约 10 s。
  图形会话变量没继承时自动探测。
- `./build/yinpanqimen --stats`：逐帧打印 solve / draw / scroll 与 rebuild 次数，退出时汇总。
- `./build/yinpanqimen_probe bench`：headless 性能基准。
- `./build/yinpanqimen --selftest`：34 行 ok（含 11 项场景诊断）。

### P-49 底色填充也要用圆角（已验证）

- 路径裁剪在底色填充**之后**才生效，所以底色必须自己带圆角
  （`fill_rect(rect, color, corner)`），否则四角是方的。

### P-48 近似方案：窗口内"衬页"（已实现，`--sheet`）

- 在窗口内容里画一张内缩的圆角衬页（内缩 14px、圆角 14、投影），四周是略深的
  底色；标题栏与窗口外框仍由合成器画。视觉上接近"圆角 + 阴影"，但窗口本身
  仍是矩形。
- 实现：内缩写成 Scene 根节点的内边距（`view.sheet_inset`），画布只做路径裁剪，
  指针 / IME / World bounds 都不用换算。
- 第一版用的是画布 `translate(inset)` + 路径裁剪，画面里矩形与文字错位。原因是
  我漏了配对的 `save()`（`restore()` 把状态栈弹空了），**不是**变换在不同绘制
  路径上不一致——隔离测试（`yinpanqimen_frame_probe ssd out.png xform`）里
  `translate(100,50)` 之后 `fill_rect(10,10,40,40)` 落在 (110,60)–(149,99)，
  `draw_text(10, baseline 90)` 落在 x≈113、基线≈139，两者都正确。
- 衬页让内容区四周各少 14px：先是行高差 2px（57 条 warning），再是寄宫两字
  宽度差 2px（9 条）。先后收紧宫内上下 padding（不够）、信息区 / 盘型条上下
  padding 各 4px、宫内左右 padding 各 4px，才归零。这类"每加一层就重配预算"的
  老问题在衬页模式又出现一次。
