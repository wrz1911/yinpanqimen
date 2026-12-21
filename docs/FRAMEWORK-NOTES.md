# 框架使用笔记与待完善清单

> 2026-12-21。依据 yinpanqimen 这一轮的实际使用（真实窗口、真实 libqimen 数据、
> 六种盘型、交互自测）写成。标注：**已验证** = 这一轮亲手用到并确认；
> **推测** = 读了源码/文档但没用过；**未验证** = 没跑过。
>
> **第 21 轮复验补记**：libliui 已补 `hit_transparent`、leaf 错误隔离、命中链、
> `text_align`、颜色 span、`layout_exempt`、`aspect`、`text_scale`、
> `shrink_text`、LAP 截图编码优化和捕获代次（B-703…B-714）；B-715 又公开了
> `Bezier` / `Spring` / `ease` 动画原语。下面每条加了
> 状态前缀；逐条提交与验证命令见
> [`history/LIBLIUI-2026-12-21.md`](history/LIBLIUI-2026-12-21.md)。

## 一、libliui

### 用着顺的地方（已验证）

- **硬基线让公开 API 很直接**。只有 Wayland/Vulkan/C++26 一条路，公开 Canvas 的 C
  入口覆盖了这次要的全部东西：`fill_rect` / `stroke_rect` / `fill_rect_gradient` /
  `draw_shadow` / `draw_arc` / `draw_hairline` / `draw_text` / `measure_text` /
  `text_metrics` / `push_clip`。custom leaf 里不需要碰任何内部头。
- **"能看图 + 能自测"的闭环在公开 API 里**：`capture_next` 拿整窗口帧，
  `inject_pointer` / `inject_key` 把输入送回同一个窗口回调。对做界面的人（尤其是
  AI）这两件事决定了能不能自我纠错。
- **文本开箱可用**：fontconfig 回退，中文、UTF-8 逐字测量都正常；headless text
  context 让巽为风可以不开窗口量文字。
- **主题语义色 + 五行色**：传统术数界面恰好需要 wood/fire/earth/metal/water，
  省掉了自己维护一套配色。
- **C ABI 边界干净**：Clang 编的 exe 链 Clang 编的 `.so`、再链 GCC 编的 `libqimen.a`，
  没有 ABI 摩擦。

### 摩擦与缺口

1. **Theme 不可写**（已验证；**B-716/B-720/B-727 已修，`--accent`/`--brand`/`--theme-file` 已采用**）。公开 API
   曾只有 create / high_contrast / color / metric；现在有 `with_color` /
   `libliui_ui_theme_with_color`，可复制内置主题并覆盖一个基础 token，派生
   token 仍由框架计算。22 个语义色之外想加一个品牌色仍不能新增 token，只能改
   已有基础 token；B-727 增加命名自定义色与主题文件，B-733 增加 ThemeSet
   （standard：contrast/dark/light）；任意命名主题文件 section 仍不做。
2. **字体族不可选**（已验证，**B-722/B-725 部分修**）。应用级 `--font-*`、Engine 同名 descriptor 和
   `Style::font_family`（default/alternate）已经可用；仍没有任意家族名或每
   glyph face，两个角色之外不能混用。
3. **巽为风与 `libliui::ui` 控件两套画法不互通**（已验证，**B-721/B-728 部分修**：leaf 可调 `ui::*`，`Kind::ui` 节点可进入 Scene 的布局/命中/World；button/chip 已可自动测量，其他控件仍显式）。`draw_plan` 只调
   Canvas 原语，不调 `ui::*`；反过来 ui 控件也进不了巽为风的节点模型。结果是
   指示条、色块、圆环这类小东西我在 leaf 里又实现了一遍。
4. **文档与实现有漂移**（已验证，**本轮未复核**）：`xun.hpp` 文件头注释曾写着"没有 image 节点、
   没有增量布局"，实现里都已有；`QIMEN-NATIVE-SLICE.md` 也早已过时。ABI 不冻结是
   明确决定，但"可查"要靠文档同步——对只读公开材料的 Agent，注释比实现旧会直接
   导致误判。
5. **GPU 资源生命周期的心智负担**（推测，未踩到）。这次只用了同步原语；一旦用
   `Gradient` / `Image` / `Layer` / `Material`，"句柄最后一次绘制后即可销毁、GPU 释放
   延迟到帧边界"的规则就要时刻记住，Fresh-Agent 验收里已经因此丢过设备。
6. **截图不含窗口装饰**（已验证）：`capture_next` 只有内容区，KWin 画的标题栏不在
   里面。看整体观感要另外用桌面截图。

## 二、LAP（libliui Agency Protocol）

> 下面原本写于还没接 LAP 时；第 11 轮已经接入 World / action / command /
> input / render，第 19 轮补了 LAP 冒烟，第 21 轮补了捕获代次与宿主契约文档。
> 旧论断保留作历史，状态以标注为准。

### 认同的部分

- **一个 World、两扇门、describe 先行**：Agent 不靠截图猜坐标、不依赖系统无障碍树，
  这条原则是对的。"Agent 友好就是无障碍"把两个通常分开做的东西合成一套语义，
  是这个框架最有价值的判断。
- **与本项目的契合度很高**（推测）：巽为风的节点 id 是稳定字符串，设计草案明确说
  "id 可映射到 World node id，映射是应用数据"。本项目的 `Intent` 与 LAP 的
  action/command 天然同构：`switch_pan` / `select_palace` 像 node action，
  `activate` 像 command。接上 LAP 的成本主要是"决定哪些 id 进 World"。

### 顾虑

1. **两套树要桥接**。LAP 的节点模型是控件树（role / name / value / bounds /
   actions），巽为风的 Scene 是值树（id / kind / role / layout / style）。粒度要应用
   自己定：把 300 个节点全投影进去没有意义，只投影可交互节点（nav / palace /
   action）又需要一层映射代码。设计草案说"布局永远只做投影，不进 World"——同意，
   但桥接层目前没有现成件。
2. **输入注入与真实输入同路径**（已验证，本项目自测踩到）。`inject_pointer` 和真实
   鼠标走同一个回调，无法区分来源。自测第一次把悬停断言放在注入后隔一帧，被真实
   鼠标的 move 盖掉了；改成"注入后立刻断言"才稳定。LAP 的 `input.inject` 是同样的
   机制，Agent 自动化操作时也会遇到——宿主和 Agent 谁最后说话，语义上就是不确定的。
3. **视觉观察很贵**（文档数字，未复测）。逐帧 `capture_next` 在本机约 323 ms/帧，
   所以只能"语义快照为主、截图做验证"。这强化了 LAP 的设计取向，但也意味着
   "好不好看"没法交给 Agent 高频判断。

### 第 21 轮后的 LAP 状态

- **已接**：稳定 id → World 节点（约 67 个节点，随视图变化）；`invoke` action、
  8 个 command、`input.inject`、`render.snapshot`；`scripts/lap_smoke.py` 30 项 PASS。
- **未接**：`time.control`（应用动画仍用 `steady_clock`）、AT-SPI、host-only 节点、
  事件订阅。这是宿主/应用侧待接，不是巽为风节点布局问题。
- **文档已写清**：action handler 返回前同步 World、`time.control` 只驱动 World
  时间、缓存帧不保证是请求瞬间帧。参考 provider 增加 `frame_generation`；本应用
  复制的那份 `src/agency_frame_snapshot.hpp` 还没回填，快照仍需按旧办法双重验证。

## 三、巽为风

### 真正有价值的地方（已验证）

- **纯值 + headless**。`build_scene(view, chart)` 是纯函数，Scene 只写作者值、不写
  坐标；`solve` 不需要窗口/GPU，诊断带 `required` / `available` 与 `suggestions`。
  小窗口下它一次报出 80 条溢出警告并指到具体节点（`board.palace.6.row2` 等），
  这是手写 Rect 做不到的。对"AI 写界面"这是范式差异，不是功能差异。
- **稳定 id + `hit_test`**。输入 → 意图不需要坐标，节点 id 可以同时给后端、给
  World、给测试用。
- **约束模型小而可预测**。Hug / Fixed / 加权 Fill、三档对齐、固定列 grid、
  显式 scroll 偏移。没有 CSS 的历史包袱，规则写得清楚。
- **状态是显式输入**。hover / selected 走 `State` + `StateStyle`，没有 `:hover`
  和隐式绑定，前端能自己驱动自己的视觉状态。

### 不足（按这次用到的痛感排序）

1. **没有 text-align**（已验证；**B-706 已修，应用未采用**）。旧实现文字永远从内容区左上角开始。居中标题、居中数字
   都要外面套一层容器用 `align_x`；宫内"左中右"要 3 个等宽 column。这是出现频率
   最高的绕路。
2. **一个 text 节点一种样式，没有 rich runs**（已验证；**B-709 颜色 span + B-717 逐 span TextRole + B-718 省略号/shrink 已修，顶部四柱已采用**）。设计草案里有，实现里
   `Node` 只有 `std::string text`。盘面逐字着色只能一个字一个节点——9 宫 × 多个
   符号，节点数因此翻倍。
3. **custom leaf 要两轴显式尺寸**（已验证；**B-708 补 layout_exempt，应用未采用**）。卡片背景这种"包住内容"的装饰做不了
   （高度 Hug 报 `custom_leaf_needs_size`）。右栏的卡片最后改用 column + Style 自带
   的 fill/border，放弃了阴影。**装饰层与内容尺寸解耦**是常见需求，建议给 leaf 一个
   "跟随父尺寸 / 不参与布局"的模式。
4. **覆盖型 leaf 挡住命中**（已验证；**B-703 已修，应用已采用**）。`board.marks` 画盘外暗干，必须覆盖整个盘面，
   `hit_test` 因此先撞到它，宫位点不中；应用层按几何映射回宫号才解决。建议给节点
   一个"不参与命中"或"命中区域"的声明。
5. **没有 aspect-ratio / 比例约束**（已验证；**B-710 已修，应用未采用**）。九宫要正方形只能让 viewport 参与
   Scene 构建，或者整个盘面交给 leaf 自己算。这次用 grid fill×fill，单元格不是
   正方形。
6. **Style 字段太少**（已验证）：无阴影、渐变、字重、字距、虚线边框。视觉自由全靠
   leaf，而 leaf 拿不到主题之外的东西，等于把"法由框架、形由应用"压到只剩 leaf。
7. **没有过渡**（已验证；**已修**：B-715 曲线/弹簧、B-719 ColorMix、B-726 AnimatedValue、B-730 Scene 通道、B-731 默认响应；自动时钟仍未做）：
   状态切换是瞬时的，hover/选中过渡要应用自己做帧泵。
8. **诊断会刷屏**（已验证）：小窗口下 80 条 warning，缺少分级与聚合。
9. **未验证**（第 21 轮也未重测）：`LayoutCache` 的实际效果；约 300 节点全量 solve 的耗时；`xun_json`
   的 `run_tool` headless 流程（这次直接用 C++，没走 JSON 工具面）。

## 四、从前端角度还缺什么

### A. 这个前端自己就能补的（不依赖框架）

| 缺口 | 说明 |
|---|---|
| ~~时间与自选局输入~~ | 已做：‹ › 步进一小时、"此刻"、自选局循环（`ctl.time.*` / `ctl.ju.*`）；年/月/日/时/分下拉仍未做 |
| ~~盘型专属参数~~ | 已做：山向向度/年份、命理性别、穿壬时家/贵人（`ctl.*`）；命理出生时间/姓名、穿壬用神/年命仍未做 |
| ~~心盘布盘编辑器~~ | 已做：选中宫后右栏出现五字段步进 + 应用 / 推算全盘 / 清除（`edit_xinpan` / `apply_xinpan`）；寄宫第二字仍不能编 |
| ~~术语释义~~ | 已做：点击宫内符号或详情值弹释义（`show_term` / `dismiss_term` + `TermSource`），弹层投影到 World；宫位详解入口（`ctl.detail.gong`）、主题切换（`ctl.theme`） |
| ~~穿壬外圈画到盘上~~ | 已做：天门地户十二位与穿壬十二位画在盘外圈（竖排位取前 3 字） |
| ~~长生状态~~ | 已做：天盘干/地盘干上方的十二长生注音；玄女环、金口诀仍未画 |
| ~~玄女环~~ | 已做：顶栏"外圈"切换天门地户 / 玄女十二字环（`ctl.ring`） |
| ~~金口诀~~ | 已做：右栏当前课四位 + 五动三动 + 十二课点选（`set_jinkou`） |
| ~~山向副盘~~ | 已做：13 张缩略图点选（`select_subchart`）；移星换斗副盘仍未做 |
| 副盘缩略图 | 移星换斗 7 张、山向 13 张 |
| 术语释义 | `content::*` 已有文本，详情里点击弹释义 |
| ~~动画~~ | 已做：左栏选中 / 悬停弹簧过渡（底色、阴影、指示条、文字强调层）、盘面切换淡入；宫位选中过渡仍未做 |
| ~~三宫通气~~ | 已做：选中宫标"本"，先天宫 / 后天宫标"先" / "后"并换边框色 |
| ~~命理右栏~~ | 已做：四柱十神 / 藏干 / 纳音 / 地势 / 自坐 / 空亡表，胎元命宫身宫旺相，起运描述，大运与流年表 |
| ~~穿壬右栏~~ | 已做：三传 + 外圈十二位（支 / 干 / 天将 / 建除） |
| ~~移星换斗~~ | 已做：7 张"顺转 N 宫"缩略图点选（`set_rotation`），盘面 / 详情 / 术语都读旋转后的盘 |
| ~~命理输入~~ | 已做：出生时间步进（`ctl.mingli.*`）、姓名文本编辑（`edit_name`，含 IME 锚点） |
| ~~穿壬起课参数~~ | 已做：用神 / 贵人取法 / 年命 / 时家刻家 / 自选局循环（`cycle_cr`） |
| ~~玄女说明~~ | 已做：工具列玄女按钮右键弹说明（`help:xuannv`） |
| ~~盘面工具列~~ | 已做：天门地户 / 长生状态 / 清除布盘 / 神将年·月·日·时 / 玄女十六诀 / 地八神 / 人八神，外圈互锁（`toggle_display`） |
| ~~响应式~~ | 已做：窄于 1180 进入紧凑布局（左栏收成数字、右栏收窄、盘面去掉外圈 / 暗干 / 长生）；最小窗口 1024×680 |

### B. 需要 libliui / 巽为风补的

| 缺口 | 影响 |
|---|---|
| 字体族公开入口（未修） | 盘面符号与标题的字体气质；目前只能系统默认黑体 |
| Theme 可写 token（B-716/B-720/B-727/B-733 已修，`--accent`/`--brand`/`--theme-file` 已采用） | 全部 22 个颜色 token、10 个度量、命名自定义色、主题文件和 ThemeSet（contrast/dark/light）；任意命名主题文件 section 仍不做 |
| 巽为风：rich runs / text-align（text_align B-706、rich runs B-717 已修） | 逐 span role/颜色可用于富文本；省略号与 shrink_text 也保留 span 样式 |
| 巽为风：装饰节点（不参与布局 / 命中）（B-708 已修，未采用） | 卡片背景、盘外标记、氛围层 |
| 巽为风：浮层 / 叠加层入口（B-708 已修，弹层未采用） | 弹层、抽屉、拖动指示器现在要宿主自己叠一层 Scene（X-12） |
| 巽为风：leaf 失败不要中断整棵树（B-704 已修） | 一个装饰 leaf 的小错会让后续子树全部不画（X-13） |
| 巽为风：动画 / 插值原语（B-715 公开 Bezier/Spring/ease；B-719 支持 Style ColorMix；B-730 有 Scene 通道） | 宿主推进通道；只有显式状态变化才重建 Scene；颜色插值可声明 mix，opacity/amount 可按通道名取值；hug 宽度仍受父轴限制 |
| ~~libliui：透明窗口输出~~ | 已补 `set_transparent`（L-08）；圆角窗口 + 外框阴影已实现 |
| ~~libliui：`scripts/lap` 的截图编码~~ | B-712 优化透明窗口边带反预乘；自动化里仍优先 `observe.snapshot`，截图只留一张 |
| ~~libliui：CSD 的移动 / 窗口菜单入口~~ | 已补 `move()` / `show_menu()`；`minimize()` / `toggle_maximize()` 本来就有。缩放（resize）仍只有边距自带的 resize_border |
| 巽为风：aspect-ratio（B-710 已修，未采用） | 九宫正方形、缩略图 |
| 巽为风：leaf 与 `ui::*` 控件互通（B-721/B-728 部分修） | leaf 内可调 `ui::*`；`Kind::ui` 已进入 Scene/World；button/chip 自动测量已接，其他控件仍显式 |
| 巽为风：过渡 / 动画原语（B-715 公开曲线/弹簧；B-719 支持 ColorMix；B-726/B-730 值通道；自动节点动画/时钟仍未修） | hover、选中、切换 |
| ~~LAP 接入~~ | 已做：稳定 id → World 节点（约 67 个）、`invoke` action、8 个 command、`input.inject`、`render.snapshot`；`time.control` / AT-SPI 未接 |
| headless 布局回归 | golden JSON（固定 Scene + viewport → box/诊断），不开窗口就能回归 |

### C. 需要后端补的

历史 / 存盘 / 导出、时间步进与真太阳时（libqimen 不带时区）、心盘与命理的写回、
命理大运流年表。

### D. 早期未验证项（第 21 轮更新）

`LayoutCache`、solve 耗时、`xun_json` 工具面、触摸与数位板输入、1.5 之外的
缩放倍率、ASan/UBSan 仍未在复验中重测。`LAP` 已在第 11 轮接入、第 19 轮冒烟、
第 21 轮复验（30 项 PASS）；这不再是未验证项。
