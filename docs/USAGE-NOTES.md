# 使用心得 · 逐轮问题清单

> 2026-12-21，yinpanqimen 前端一轮（地基 → 三栏 → 九宫 → 右栏与状态层 → 主题与缩放）。
> 每条给出现象、复现方式、定位、建议与本项目的处理，方便后端直接接手。
> 标注：**已验证** = 亲手复现并确认；**推测** = 读源码/文档得出，未复现；
> **未验证** = 没跑过。
>
> **2026-12-21 晚更新**：libliui 补了 B-703…B-714，随后 B-715 公开动画原语、B-716 主题颜色覆盖、B-717 rich runs、B-718 rich 省略号/shrink、B-719 ColorMix、B-720 Theme 全 token、B-721 custom leaf→ui::Canvas 桥接、B-722 字体族入口、B-723 诊断/采用、B-724 grid fill、B-725 alternate 字体、B-726 AnimatedValue、B-727 Theme 自定义/文件、B-728 UI 控件节点、B-729 UI 自动测量、B-730 Scene 动画值通道、B-731 AnimatedValue 默认响应/Scene 推进、第 40 轮 Scene 导航通道持久化与宫位 ID 修正、B-732 UI chip 自动测量、B-733 ThemeSet 多套命名主题、第 43 轮动画帧泵 P0 与诊断不变量 P1；
> 下面带"已修 / 部分修 / 未采用"的标题是这一轮复验后的状态。完整对照与复现命令见
> [`LIBLIUI-2026-12-21.md`](LIBLIUI-2026-12-21.md)。

复现工具：`./build/yinpanqimen_probe [fill|align|app]`（headless，只 solve 并打印
节点 box，不需要窗口）；`./build/yinpanqimen --selftest`（注入输入跑交互断言）。

---

## A. 巽为风（`include/libliui/xun.hpp`）

### X-01 装饰性 leaf 无法跟随内容尺寸（已验证，绕路；B-708 已修，未采用）

- **现象**：想做"圆角卡片背景 + 阴影"，高度必须显式 `Fixed`/`Fill`；写 `Hug` 报
  `custom_leaf_needs_size`（`xun.hpp:383` 诊断码，校验在 `validate_node`）。
- **影响**：卡片背景、头像底、徽标底这类"包住内容"的装饰做不了。右栏卡片最后改用
  `column` + Style 自带的 fill/border，放弃了阴影。
- **建议**：给 `Kind::custom` 一个"装饰模式"——不参与布局（跟随父内容盒）、不参与
  命中、不参与绘制顺序之外的任何计算。

### X-02 覆盖型 leaf 挡住命中（已验证，绕路；B-703 已修，已采用）

- **现象**：`board.marks`（画盘外暗干与四角驿马）必须覆盖整个盘面，
  `hit_test_node`（`xun.hpp:725`）逆序遍历子节点，先撞到它，宫位点不中。
- **旧处理**：`src/main.cpp` 的 `palace_at()` 按九宫几何把坐标映射回宫号。
- **2026-12-21 复验**：B-703 增加 `Node::hit_transparent`；本项目给
  `board.marks` / `board.fade` 标记后，已删除 `palace_at()` / `term_key_at()`。
  自测的九星术语点击与 LAP 冒烟继续通过。

### X-03 没有 text-align（已验证，绕路；B-706 已修，B-723 已采用）

- **现象**：文字永远从内容区左上角开始画（`draw_solved_node` 用
  `draw_text_runs(canvas, content.x, content.y, …)`，`xun.hpp:2698`）。
- **影响**：居中标题、居中数字都要外面套一层容器用 `align_x`；宫内"左/中/右"要
  3 个等宽 `column`。全项目因此多出约 80 个容器节点。
- **建议**：`Style` 增加 `text_align`（start/center/end），作用于 text 节点内容盒。

### X-04 没有 rich runs（已验证，绕路；B-709 颜色 span + B-717 逐 span TextRole + B-718 省略号/shrink 已修，已采用顶部四柱）

- **现象**：`Node` 曾只有 `std::string text`，一个节点一种样式；盘面逐字五行色
  只能一个字一个节点。
- **影响**：九宫因此约 300 节点。设计草案 §6.3 里有 rich runs，早期实现没有。
- **2026-12-21 更新**：B-709 先做颜色 span；B-717 把 `TextSpan` 扩展为
  `text + text_color? + text_role?`，每个 span 解析独立 `TextStyle`，测量/
  行盒/绘制/hit/caret/selection 走多 run。顶部四柱已改成 rich-runs 文本节点
  （`top.pillar.N.chars`），宫内干仍因 `heaven.chars.<i>` / `earth.chars.<i>`
  术语命中 id 保留逐字节点。B-718 之后省略号与 `shrink_text` 也保留 span 样式。

### X-05 `grid` 的 `style.fill` 会画到 padding 上（已验证，绕路；B-724 已修）

- **现象**：`grid.style.fill` 填的是整个 box（含 padding）。用 padding 给盘外带留位置
  时，整圈带都被染色。
- **处理**：`board.marks` leaf 先把四条带盖回窗口底色。
- B-724 后 grid 的 `Style::fill` 只覆盖内容盒，不包含 padding；应用 marks 仍画外带。

### X-06 没有 aspect-ratio（已验证，未解决；B-710 已修，B-723 已采用）

- **现象**：九宫要正方形只能让 viewport 参与 Scene 构建，或整块交给 leaf 自己算。
  现在用 `grid` fill×fill，单元格 286×226，不是正方形。
- **建议**：`Layout` 增加 `aspect`（宽高比），在分配 Fill 时钳制。

### X-07 小窗口诊断刷屏（已验证，未解决；B-711/B-713 已提供字号能力，未采用）

- **现象**：1440×640 下一次报 80 条 `row children exceed available height`
  （`board.palace.N.rowM`）。符号字号固定（`TextRole::display`），宫格变矮就溢出。
- **建议**：诊断分级/聚合（同码同节点折叠）；考虑"文字随容器缩放"的约束或
  `min_font_size` 钳制。

### X-08 `custom_leaf_needs_size` 的数值误导（已验证；B-723 已修）

- **现象**：诊断写 `need 292, have 292`，看不出问题在哪（实际是另一个轴没定尺寸）。
- **建议**：诊断里带上"哪个轴"。

### X-09 `xun.hpp` 文件头注释与实现漂移（已验证；B-723 复核无剩余漂移）

- **现象**：头注释（L37-47）仍写"没有 image 节点、没有增量布局"，实现里
  `ImageRegistry`（L502）、`LayoutCache`（L1031）、`Kind::image`（L792）都有。
- **影响**：只读公开材料的 Agent 会据此误判能力边界。

### X-10 没有过渡 / 动画原语（已验证；B-715 公开曲线/弹簧，Scene 值通道仍未修）

- 状态切换是瞬时的；hover / 选中 / 盘型切换的过渡要应用自己写帧泵。

### X-11 未验证

`LayoutCache` 的实际效果；约 300 节点全量 solve 的耗时；`xun_json.hpp` 的
`run_tool` headless 流程（这轮直接用 C++）。

---

## B. libliui

### L-01 Theme 不可写（已验证；B-716/B-720/B-727 已修，`--accent`/`--brand`/`--theme-file` 已采用）

- 旧 API 只有 `create` / `high_contrast` / `color` / `metric`（`ui/theme.h`），
  没有 setter；22 个语义色之外的颜色只能在 leaf 里自己画。
- B-716 增加 `Theme::with_color` / `libliui_ui_theme_with_color`，可从内置
  主题复制并覆盖一个基础颜色 token；派生 token 仍不可直接写。应用新增
  `--accent #RRGGBB` 使用它；不传选项时视觉不变。
- B-720 又把全部 22 个颜色 token 与 10 个度量 token 变成可覆盖；B-727 增加
  命名自定义色与 `--theme-file` 逐行覆盖；B-733 增加 ThemeSet（standard：
  contrast/dark/light），`--theme contrast` 可选；仍没有任意命名主题文件
  section 或从空主题
  开始的入口。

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

### P-11 `palace_at` 不能依赖盘外带常量（已验证；B-703 后已删除）

- 历史：命中映射最初用 `grid->box` 减去 `kBoardBand` 常量；外圈一加就错位。
  第 21 轮改用 `hit_transparent` 后，这套几何映射已删除，条目只作记录。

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

### X-12 巽为风没有"不参与布局"的节点（已验证，宿主绕路；B-708 已修，第 31 轮已采用）

- **现象**：把弹层 overlay 放进主 Scene 的 root，它按 `Fill` 分走了主布局的高度，
  盘面被压扁（一次报 117 条溢出）。
- B-708 后可用 `layout_exempt`；第 31 轮已将弹层 root 作为主 Scene 的
  `layout_exempt` 子节点，去掉独立 `popup_scene` / `popup_cache` / `popup_plan`，
  主 Plan 同时负责绘制、命中与 LAP 投影。
- **建议**：这是 X-01（装饰节点）的延伸，但影响更大——浮层、抽屉、拖动中的
  指示器都要宿主自己叠一层 Scene。建议给节点一个"脱离布局"模式，或提供
  `solve` 的"叠加层"入口。

### P-17 覆盖型 leaf 也挡住符号命中（已验证；B-703 已修，兜底已删除）

- 旧现象：`board.marks` 盖住整个盘面，点击宫内符号时 `hit_test` 返回 marks，
  术语 key 取不到字段名。应用层按宫内 3×3 槽位几何反推（`term_key_at`）。
  第 21 轮随 X-02 一起删除，改为 `hit_transparent`。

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

### X-13 leaf 返回错误会中断整棵树的绘制（已验证；B-704 已修）

- **现象**：副盘缩略图第一次用了 `draw_hairline` 画零宽 / 零高的 rect（返回非 OK），
  `draw_solved_node`（`xun.hpp:2705`）直接 `return`，结果副盘卡之后的右栏内容
  （详情卡、图例）全部没画。
- **建议**：leaf 失败只跳过该节点并记一条诊断，不要中断兄弟与后续子树；否则
  一个装饰性 leaf 的小错会让整块界面消失，很难定位。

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

### X-14 巽为风没有动画原语，Style 也表达不了插值（已验证；B-715 公开曲线/弹簧、B-719 ColorMix、B-726 AnimatedValue、B-730 Scene 通道、B-731 默认响应/Scene 推进、第 40 轮 nav.select.* 持久化、第 43 轮动画帧泵；自动时钟仍未修）

- **现象**：选中 / 悬停过渡要宿主自己做：按 id 存弹簧状态，每帧推进后**重建
  Scene 并重新 solve**。`Style` 的 `fill` / `text_color` 是主题色枚举，没有
  "两个颜色按 0.4 混合"的值。
- **处理**：背景（底色 + 阴影）交给 custom leaf，leaf 捕获 `ViewState` 读弹簧值；
  文字用两层叠放（普通色 + 强调色，强调层 `opacity` = 选中进度）。
- **成本未量**：动画期间每帧重建约 300+ 节点的 Scene 并 solve，实际耗时没有测。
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
  都支持 `invoke`。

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

## 第 16 轮 · 窗口四角圆角 + 外框阴影

目标：主窗口四角圆角、外框带阴影。结论：**目前框架层做不到**，应用层只能做近似。
复现工具：`./build/yinpanqimen_frame_probe [ssd|csd] [png|none] [alpha]`。

### L-08 窗口 surface 无法透明（已验证，框架缺口）

- **已验证可行的部分**：`set_decoration_mode(client_side)` + `set_shadow(margin,
  resize_border)` 生效——surface 变成"内容 + 2×margin"，`Canvas::size()` 仍报
  **内容尺寸**，画布原点在 surface 原点，所以内容盒是 `(margin, margin, w, h)`；
  最大化 / 平铺 / 全屏时边距自动消失。
- **卡住的地方**：未绘区域是**不透明黑**。证据：
  1. `capture_next` 的角像素 `(0,0,0,255)`；
  2. 整幅画 50% 黑之后捕获 alpha 仍是 255；
  3. `spectacle` 桌面截图里 CSD 窗口的边距区与圆角外是纯黑，阴影看不见。
- **线索**：`src/core/detail/gfx/renderer.cpp` 内部 render pass 的清屏值是
  `{1,1,1,0}`，swapchain 在支持时用 `VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR`——
  两者都是为透明准备的，但最终输出被强制成不透明（`Renderer::draw` 的 `clear`
  参数 / `Kind::present` 图元）。公开 Canvas 没有 `clear(color)` 入口。
- **需要框架做的**：让窗口可以选择"透明输出"（保留 alpha 到 present），或给公开
  Canvas 一个 `clear(color)` / `Window::Options::transparent`。改动应集中在呈现
  阶段；应用侧只需要"边距区不画 + 画阴影"。
- **顺带**：CSD 下公开 API 没有移动 / 缩放 / 最小化 / 最大化入口（只有
  `set_fullscreen`），自绘标题栏只能做关闭按钮；窗口移动要靠合成器快捷键。

### L-08 补充：lyren 的做法（调研，未改代码）

`~/Src/lyren`（libliui 的前身）已经完整实现了"圆角窗口 + 外框阴影"。它的窗口层
`src/wl/window.{cpp,hpp}` 与 libliui 的 `src/core/detail/wl/window.*` 是同一份代码
（`set_shadow` / `update_margin` / `set_window_geometry` / `set_input_region` 逐行
一致），差别只在**应用层与帧清屏**。

**lyren 怎么做的**（行号指 lyren 仓库）

| 环节 | 做法 | 位置 |
|---|---|---|
| 边距 | `shadow_margin = 28, resize_border = 8`；CSD 下 `set_shadow(margin, resize_border)`；最大化 / 平铺 / 全屏时边距自动为 0 | `src/app/app.cpp:27,543`；`src/wl/window.cpp:212-216` |
| 画布原点 | `p.begin(scale, m, m)`——之后所有绘制都用内容坐标，原点偏移 margin | `src/app/app.cpp:963`；`src/ui/painter.cpp:41-52` |
| 圆角与阴影 | `floating = client_side() && m > 0`；`radius = floating ? frame_theme_.radius_window(shell_gap) : 0`；先 `p.shadow({0,0,w,h}, radius, 22, frame_theme_.shadow, true)`（`cutout=true`：只画盒外，盒内不栅格化），再 `p.rect({0,0,w,h}, bg, radius, surface_edge(1.1f), 1)` | `src/app/app.cpp:967-972`；`src/ui/painter.cpp:177-222` |
| 圆角取值 | `radius_window(gap) = radius > 0 ? radius_sheet() + gap : 0`，`shell_gap = 8` | `src/ui/theme.hpp:149-151`；`src/app/view/draw.hpp:30` |
| **透明输出** | `renderer_.draw(target, prims, {}, prepare)`——**清屏值是全透明 `{}`**，图元直接画进 swapchain 图像（单通道），swapchain 用 `VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR` | `src/app/app.cpp:884`；`src/gfx/renderer.cpp:459-500,319-320` |
| 标题栏 | 自绘：最小化 / 最大化 / 关闭三个按钮；标题栏空白处左键拖动 `move()`、双击 `toggle_maximize()`、右键 `show_menu(x+m, y+m)`；`activated()` 驱动按钮明暗动画 | `src/app/app.cpp:998-1066` |
| 窗口控制接口 | `wl::Window` 提供 `move()` / `minimize()` / `toggle_maximize()` / `show_menu()` / `client_side()` / `maximized()` / `activated()` | `src/wl/window.hpp:53-82` |

**libliui 差在哪**（已验证）

1. **帧清屏是不透明黑**：`src/core/window.cpp:854`
   `const std::array<float, 4> clear{0.0f, 0.0f, 0.0f, 1.0f};` —— lyren 传的是
   `{}`。这一行就是"边距区为什么是黑的"的直接原因。
2. **窗口控制接口没有公开**：libliui 内部 `src/core/detail/wl/window.hpp:112-182`
   有 `move()` / `minimize()` / `toggle_maximize()` / `show_menu()` /
   `client_side()` / `maximized()` / `activated()`（与 lyren 同名同义），但公开
   C API（`include/libliui/core/window.h`）只暴露 `set_title` / `set_app_id` /
   `set_min_size` / `set_fullscreen` / `set_decoration_mode` / `set_shadow`。

**读码结论（未运行验证，因为清屏常量挡着）**：libliui 的两段式呈现本身是
alpha 安全的——

- 第一段把图元画进线性工作帧（`record_pass`，用同一个 `clear`）；
- 第二段用 `Kind::present` 图元把工作帧合成到 swapchain（`draw_pass`，同一个
  `clear`）：`shaders/ui.frag:634-635` 是 `o = texture(...); o = encode_output(o);`，
  `encode_output`（`shaders/ui.frag:193-228`）返回 `vec4(result * a, a)`，alpha
  原样保留；混合状态对颜色与 alpha 都是 `ONE / ONE_MINUS_SRC_ALPHA`
  （`src/core/detail/gfx/renderer.cpp:555-562`），即预乘 over。

所以把清屏改成透明（或做成 `Window::Options::transparent` /
`libliui_core_window_set_transparent`）之后，**现有的 present 通道不需要再改**；
应用侧照 lyren 的四步走：边距 → 原点偏移 → `shadow(cutout)` + 圆角 `rect` →
自绘标题栏。帧捕获读的是 swapchain 图像，alpha 也会跟着保留。

### L-08 已补（2026-12-21，本轮按 lyren 的做法实现）

libliui 侧（已提交 `be8f273`，2026-12-21）：

| 新增公开接口 | 实现 | 位置 |
|---|---|---|
| `libliui_core_window_move` | `native->move()`（xdg_toplevel.move，用最近一次输入 serial） | `src/core/window.cpp` |
| `libliui_core_window_show_menu(window, x, y)` | `native->show_menu(x + margin, y + margin)`（入参是内容坐标） | 同上 |
| `libliui_core_window_set_transparent(window, bool)` | 帧清屏从 `{0,0,0,1}` 改成 `{0,0,0,0}`（默认仍不透明） | `src/core/window.cpp:854` 附近 |
| C++ 封装 `move()` / `show_menu()` / `set_transparent()` | | `include/libliui/core/window.hpp` |

`minimize()` / `toggle_maximize()` 公开 API 里**本来就有**（`window.h:380-381`），
只是之前没用到。ABI 快照 `tests/core/expected_core_abi.txt` 已加 3 个符号；
libliui 重建后导出符号可见。验证：帧探针里边距区像素 alpha 随阴影衰减
（`-6px` 处 34、`-14px` 处 8、`-27px` 处 1），角像素 alpha 0。

应用侧（默认 CSD，`--ssd` 退回服务端装饰）：

- 窗口：`set_decoration_mode(client_side)` + `set_shadow(28, 8)` +
  `set_transparent(true)`；`state` 回调同步 maximized / tiled / fullscreen /
  activated。
- 帧：浮动时先 `draw_shadow(内容盒, α0.5, 圆角 14, 模糊 18)`，再用**圆角**填充
  底色，路径裁剪后画 Plan；最大化 / 全屏时直角无阴影。
- 窗口按钮：不另起标题栏，`win.min` / `win.max` / `win.close` 直接放在工具栏
  这一栏的最右边（用一条短竖线与功能按钮隔开；关闭键 hover 用 danger）。工具栏
  空白处左键拖动 `move()`、双击 `toggle_maximize()`、右键 `show_menu()`。
  第一版单独画了一条标题栏，按用户要求去掉了。
- LAP 验证：`act win.max` → 捕获从 2244×1434 变成 2561×1371（边距消失）、图标
  □→❐；再 `act` 还原；`act win.close` → 进程退出。最小化与拖动未自动验证。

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

### P-60 LAP 截图慢是客户端编码（已验证；B-712 已优化）

- 旧值：`lap` 的 `capture` 一步要 3.5–3.9 s，`cProfile` 显示大头在 `write_bgra_png`
  （纯 Python，2244×1434）与 17 MB base64 的 socket 读取；应用侧只重试了一次
  "not ready"（50 ms）。
- 所以自动化里判断窗口状态要用 `observe.snapshot`（0.2 s），截图只留一张做
  "能出图"的断言。
- **第 21 轮补充**：B-712 把透明窗口的 PNG 编码改为"整行快速交换 + 只对透明
  边带反预乘"；合成 2244×1434 基准约 2.03 s → 0.43 s，输出语义不变。本应用
  没有重新测绝对耗时，`observe.snapshot` 优先策略不变。

### P-61 不要让两个实例共用同一个 `--agency` socket 路径（已验证）

- 调试时先后启动的实例用了同一个路径：先退出的实例在 `agency.stop()` 里把路径
  删掉，后启动的实例就"失去 socket"（`lap: no LAP socket`），日志也互相覆盖。
  每次用独立的 socket / 日志名后不再出现。

### 验证工具

- `python3 scripts/lap_smoke.py`：启动应用 → 经 LAP 走 31 项断言（节点、移星换斗、
  宫位、弹层、穿壬、命理、姓名、窗口最大化 / 还原 / 关闭）→ 约 10 s。
  图形会话变量没继承时自动探测。
- `./build/yinpanqimen --stats`：逐帧打印 solve / draw / scroll，退出时汇总。
- `./build/yinpanqimen_probe bench`：headless 性能基准。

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

---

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
