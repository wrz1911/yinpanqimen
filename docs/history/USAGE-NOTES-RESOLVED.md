# 已修条目（使用心得归档）

> 2026-12-21 归档自 [../USAGE-NOTES.md](../USAGE-NOTES.md)。这些条目在 libliui
> B-703…B-734（`8742fd9`…`2f21423`）或第 16 / 17 / 19 轮的采用里已修 / 已删 /
> 已复核；原文保留，当前状态看 [../USAGE-NOTES.md](../USAGE-NOTES.md) 与
> [LIBLIUI-2026-12-21.md](LIBLIUI-2026-12-21.md)。

## 巽为风（已修）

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

### X-08 `custom_leaf_needs_size` 的数值误导（已验证；B-723 已修）

- **现象**：诊断写 `need 292, have 292`，看不出问题在哪（实际是另一个轴没定尺寸）。
- **建议**：诊断里带上"哪个轴"。

### X-09 `xun.hpp` 文件头注释与实现漂移（已验证；B-723 复核无剩余漂移）

- **现象**：头注释（L37-47）仍写"没有 image 节点、没有增量布局"，实现里
  `ImageRegistry`（L502）、`LayoutCache`（L1031）、`Kind::image`（L792）都有。
- **影响**：只读公开材料的 Agent 会据此误判能力边界。

### X-12 巽为风没有"不参与布局"的节点（已验证，宿主绕路；B-708 已修，第 31 轮已采用）

- **现象**：把弹层 overlay 放进主 Scene 的 root，它按 `Fill` 分走了主布局的高度，
  盘面被压扁（一次报 117 条溢出）。
- B-708 后可用 `layout_exempt`；第 31 轮已将弹层 root 作为主 Scene 的
  `layout_exempt` 子节点，去掉独立 `popup_scene` / `popup_cache` / `popup_plan`，
  主 Plan 同时负责绘制、命中与 LAP 投影。
- **建议**：这是 X-01（装饰节点）的延伸，但影响更大——浮层、抽屉、拖动中的
  指示器都要宿主自己叠一层 Scene。建议给节点一个"脱离布局"模式，或提供
  `solve` 的"叠加层"入口。

### X-13 leaf 返回错误会中断整棵树的绘制（已验证；B-704 已修）

- **现象**：副盘缩略图第一次用了 `draw_hairline` 画零宽 / 零高的 rect（返回非 OK），
  `draw_solved_node`（`xun.hpp:2705`）直接 `return`，结果副盘卡之后的右栏内容
  （详情卡、图例）全部没画。
- **建议**：leaf 失败只跳过该节点并记一条诊断，不要中断兄弟与后续子树；否则
  一个装饰性 leaf 的小错会让整块界面消失，很难定位。

## libliui（已修）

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

## 窗口四角圆角 + 外框阴影（第 16 轮，已补）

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

## 巽为风（已修 · 第 44 轮）

### X-07 小窗口诊断刷屏（已验证，未解决；B-711/B-713 已提供字号能力，未采用）

- **现象**：1440×640 下一次报 80 条 `row children exceed available height`
  （`board.palace.N.rowM`）。符号字号固定（`TextRole::display`），宫格变矮就溢出。
- **建议**：诊断分级/聚合（同码同节点折叠）；考虑"文字随容器缩放"的约束或
  `min_font_size` 钳制。

## 本项目自身（已删除 / 已优化）

### P-11 `palace_at` 不能依赖盘外带常量（已验证；B-703 后已删除）

- 历史：命中映射最初用 `grid->box` 减去 `kBoardBand` 常量；外圈一加就错位。
  第 21 轮改用 `hit_transparent` 后，这套几何映射已删除，条目只作记录。

### P-17 覆盖型 leaf 也挡住符号命中（已验证；B-703 已修，兜底已删除）

- 旧现象：`board.marks` 盖住整个盘面，点击宫内符号时 `hit_test` 返回 marks，
  术语 key 取不到字段名。应用层按宫内 3×3 槽位几何反推（`term_key_at`）。
  第 21 轮随 X-02 一起删除，改为 `hit_transparent`。

### P-60 LAP 截图慢是客户端编码（已验证；B-712 已优化）

- 旧值：`lap` 的 `capture` 一步要 3.5–3.9 s，`cProfile` 显示大头在 `write_bgra_png`
  （纯 Python，2244×1434）与 17 MB base64 的 socket 读取；应用侧只重试了一次
  "not ready"（50 ms）。
- 所以自动化里判断窗口状态要用 `observe.snapshot`（0.2 s），截图只留一张做
  "能出图"的断言。
- **第 21 轮补充**：B-712 把透明窗口的 PNG 编码改为"整行快速交换 + 只对透明
  边带反预乘"；合成 2244×1434 基准约 2.03 s → 0.43 s，输出语义不变。本应用
  没有重新测绝对耗时，`observe.snapshot` 优先策略不变。
