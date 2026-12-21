# 框架使用笔记与待完善清单

> 2026-12-21。依据 yinpanqimen 的实际使用（真实窗口、真实 libqimen 数据、
> 六种盘型、交互自测）写成。标注：**已验证** = 亲手用到并确认；
> **推测** = 读了源码/文档但没用过；**未验证** = 没跑过。
>
> 本页只留**仍然存在的缺口与教训**；已经修掉 / 已采用的不再列为缺口——完整对照
> 在 [`history/LIBLIUI-2026-12-21.md`](history/LIBLIUI-2026-12-21.md)，已修条目
> 原文在 [`history/USAGE-NOTES-RESOLVED.md`](history/USAGE-NOTES-RESOLVED.md)。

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

### 仍然欠缺的（已验证）

1. **字体族只有两个角色**。应用级 `--font-*`、Engine 同名 descriptor 与
   `Style::font_family`（default / alternate）已经可用；仍没有任意家族名或每
   glyph face，两个角色之外不能混用。
2. **GPU 资源生命周期的心智负担**（推测，未踩到）。这次只用了同步原语；一旦用
   `Gradient` / `Image` / `Layer` / `Material`，"句柄最后一次绘制后即可销毁、GPU 释放
   延迟到帧边界"的规则就要时刻记住，Fresh-Agent 验收里已经因此丢过设备。
3. **截图不含窗口装饰**。`capture_next` 只有内容区，KWin 画的标题栏不在里面；
   看整体观感要另外用桌面截图。

## 二、LAP（libliui Agency Protocol）

> 下面原本写于还没接 LAP 时；第 11 轮已经接入 World / action / command /
> input / render，第 19 轮补了冒烟，第 21 轮补了捕获代次与宿主契约文档。
> 旧论断保留，状态以标注为准。

### 认同的部分

- **一个 World、两扇门、describe 先行**：Agent 不靠截图猜坐标、不依赖系统无障碍树，
  这条原则是对的。"Agent 友好就是无障碍"把两个通常分开做的东西合成一套语义，
  是这个框架最有价值的判断。
- **与本项目的契合度很高**（已验证）：巽为风的节点 id 是稳定字符串，设计草案明确说
  "id 可映射到 World node id，映射是应用数据"。本项目的 `Intent` 与 LAP 的
  action/command 天然同构：`switch_pan` / `select_palace` 像 node action，
  `activate` 像 command。接上 LAP 的成本主要是"决定哪些 id 进 World"。

### 顾虑

1. **两套树要桥接**。LAP 的节点模型是控件树（role / name / value / bounds /
   actions），巽为风的 Scene 是值树（id / kind / role / layout / style）。粒度要应用
   自己定：把 650 个节点全投影进去没有意义，只投影可交互节点（nav / palace /
   ctl / win）又需要一层映射代码。设计草案说"布局永远只做投影，不进 World"——同意，
   框架侧没有现成的桥接件；本应用自己写了 `src/agency.cpp`。
2. **输入注入与真实输入同路径**（已验证，自测踩到）。`inject_pointer` 和真实
   鼠标走同一个回调，无法区分来源。自测第一次把悬停断言放在注入后隔一帧，被真实
   鼠标的 move 盖掉了；改成"注入后立刻断言"才稳定。LAP 的 `input.inject` 是同样的
   机制，Agent 自动化操作时也会遇到——宿主和 Agent 谁最后说话，语义上就是不确定的。
3. **视觉观察很贵**（文档数字）。逐帧 `capture_next` 旧值约 323 ms/帧；B-712 把透明
   窗口的 PNG 编码改成快速交换 + 只对透明边带反预乘（文档值约 2.03 s → 0.43 s），
   本应用未重测。所以只能"语义快照为主、截图做验证"——"好不好看"没法交给 Agent
   高频判断。

### 现在的 LAP 状态

- **已接**：稳定 id → World 节点（67 个，随视图变化）、`invoke` action、8 个 command、
  `input.inject`、`render.snapshot`；`scripts/lap_smoke.py` 30 项 PASS。
  `time.control` 驱动应用动画时钟（LAP 开启后动画用 World 时间；暂停时由宿主
  step 要帧）；AT-SPI 由 host 自动投影（无总线时自动降级）。
- **已接**：host-only 静态信息（顶部信息 / 四柱）与事件订阅；host-only 过滤与
  `observe.subscribe` 通知由 `atspi_smoke.py` / `lap_events.py` 验证。
- **文档已写清**：action handler 返回前同步 World、`time.control` 只驱动 World
  时间、缓存帧不保证是请求瞬间帧。本应用的 `src/agency_frame_snapshot.hpp` 已回填
  参考 provider 的 `frame_generation`，快照仍按旧办法（或比较代次）验证。

## 三、巽为风

### 真正有价值的地方（已验证）

- **纯值 + headless**。`build_scene(view, chart)` 是纯函数，Scene 只写作者值、不写
  坐标；`solve` 不需要窗口/GPU，诊断带 `required` / `available` 与 `suggestions`。
  小窗口下它一次报出几十条溢出警告并指到具体节点（`board.palace.6.row2` 等），
  这是手写 Rect 做不到的。对"AI 写界面"这是范式差异，不是功能差异。
- **稳定 id + `hit_test`**。输入 → 意图不需要坐标，节点 id 可以同时给后端、给
  World、给测试用。
- **约束模型小而可预测**。Hug / Fixed / 加权 Fill、三档对齐、固定列 grid、
  显式 scroll 偏移。没有 CSS 的历史包袱，规则写得清楚。
- **状态是显式输入**。hover / selected 走 `State` + `StateStyle`，没有 `:hover`
  和隐式绑定，前端能自己驱动自己的视觉状态。

### 仍然不足（按痛感）

1. **Style 字段仍少**（已验证）：阴影、渐变、字重、字距、虚线边框仍没有；文字对齐、
   `text_scale`、ColorMix、rich runs 已提供。视觉自由仍主要靠 leaf。
2. **自动动画时钟**（B-741 已修）：Scene 通道（B-730 / B-731）仍可由宿主
   `advance(dt)` 推进；B-741 新增 `advance_to(now)` / `Engine::solve_animated(..., now)`，
   Scene 自己算帧差，宿主仍决定帧泵时机。
3. **诊断会刷屏**（已验证）：小窗口下几十条 warning，缺少分级与聚合。
4. **未验证**：`xun_json` 的 `run_tool` headless 流程（本应用一直直接用 C++）。

## 四、从前端角度还缺什么

> B 组（2026-12-21 用户决定）：B1 图标 / B2 页签 + 折叠 / B4 配色按 Qt；B5 时间下拉；
> B6 主题保留我们的；B3 命理列式表格交后端。


### A. 这个前端自己就能补的

**还没做**

| 缺口 | 说明 |
|---|---|
| 字号自适应（`shrink_text`） | `Style::text_scale` 已在紧凑布局里用（两字干 0.9）；`Layout::shrink_text` 仍未接，最小尺寸仍是 1024×680 |
| ui 控件 | 只接了 `button` / `chip` 两个（功能按钮统一为 ui chip），其余仍走 Scene 风格 |
| Mini 的入口补充 | 右键菜单 / 命令入口未加；真实合成器 / 鼠标手测已由用户 2026-12-21 确认通过 |

**已经做了（只列，不再算缺口）**：六种盘型与九宫、顶部信息区、盘外带、术语释义与
宫位详解、心盘布盘编辑器（含寄宫第二字）、三宫通气、长生注音、天门地户 / 玄女 /
神将外圈、金口诀、山向副盘、移星换斗、命理下钻（大运 / 流年 / 流月 / 流日 / 流时）、
命理与穿壬右栏及参数、玄女说明、盘面工具列、主题（浅色 / 深色 / contrast +
`--accent` / `--brand` / `--theme-file`）、字体（`--font-*` / `--font-alt`）、
圆角窗口与外框阴影、过渡动画（通道化帧泵）、紧凑布局（宽 < 1180 或高 < 740）、
Mini 模式、设置弹层、历史弹层（搜索 + 分页）、存盘 / 导出 / 历史（本地 + HTTP）、
跨启动恢复（`last.json`）、命理下钻点选、`yinpanqimen_probe golden`、历史元数据 /
  筛选 / 日期范围 / 清空 / 导入导出 / 存档、宫位完整详解（页签 + 武称 + blocks 排版）、坤 2 取局、
  左栏盘型线稿图标、右栏页签（详情 / 移星换斗 / 向角度选局 / 金口诀 / 命理）与卡片
  折叠、Qt 配色口径（四害 `sihai.*` / 人八神水 / 地八神土 / 玄女与四维字金）、
  顶部时间下拉（年 1900–2100，含选项面板）、命理十神 / 纳音 / 神煞术语点击、
  快捷键（方向键步进 / Ctrl+S / Ctrl+H / Esc）、关于弹层与配置路径、窗口尺寸
  跨启动恢复（`window.json`）、流月列表节气名 + 日期、命理「大运·流年」列式表格
  （`MingLiTable`，横向滚动，已在第 77 轮被面板替换）、命理右栏面板（`MingLiPanel`
  五表：主表 / 大运·流年 / 流月 / 流日 / 流时；tone→主题色、size→TextRole；密集表
  固定 36px 单元格 + 横向滚动）。

### B. 需要 libliui / 巽为风补的

| 缺口 | 影响 |
|---|---|
| 自动动画时钟 | **已修**：libliui B-741 提供 `Scene::advance_to(now)` / `Engine::solve_animated(..., now)`；前端第 75 轮接入自动时钟（宿主仍决定帧泵时机） |
| 任意字体家族 / 每 glyph face | 只有 default / alternate 两个角色 |
| 毛玻璃 | 没有 backdrop 模糊；节点级缩放已在第 45 轮通过 `Style::scale` 接入按压缩放 |
| LayoutCache 与动画通道 | **已修**：libliui B-740 将引用通道的当前值纳入 key（opacity / mix / scale / scroll）；前端第 74 轮恢复传长期 cache，真实启动不再发灰 |

### C. 需要后端补的

| 项 | 现状 |
|---|---|
| 历史服务生产化剩余 | 本地 `HistoryStore` 与 HTTP + SQLite `HttpHistorySource`；元数据 / 筛选 / 分页 / 导入导出 / 存档 / 去重 / 50 条 / 日期过滤 / `updated_at`+`since` / 唯一签名 upsert / tombstone / outbox+后台重试+离线读缓存 / 写锁已做；TLS 自签握手 smoke 通过。剩余：真正多端字段级合并、多写者读一致性。**多用户隔离不做**（单人排盘应用） |
| C1 单实例 | 第 69 轮已做 `state_dir/instance.sock` + `request_activation`；第 75 轮转发 `XDG_ACTIVATION_TOKEN`，KWin 实测未最小化激活成功；最小化需桌面启动 token，普通命令行参数转发仍缺 |
| C3 玄女/金口诀内容 | 用户 2026-12-21 决定采用 Qt 原文，`xuannv.txt` / `jinkou.txt` 已接入 `help:`；不再列为重写待办 |
| 命理列式表格（B3） | 已完成：后端 `MingLiTable` + `MingLiSource::table`（第 68 轮）；前端第 71 轮改列式表（横向滚动，点列/流年复用 drill.pick）；旧网格已替换 |
| Mini 模式 | 后端契约 + 前端界面完成；LAP 注入与用户真实合成器手测均通过；只剩可选右键菜单 / 命令入口 |

### D. 未验证项

`xun_json` 工具面（一直直接用 C++）、触屏 / 数位板输入、scale ≠ 1.5 的会话、
真实 IME、最小化 / 拖动 / 窗口菜单、ASan/UBSan 未重测。
（第 44 轮起 `LayoutCache` / solve 耗时、LAP `time.control`、AT-SPI、交叉淡化与
小窗口诊断已在默认会话验证。）
（`LayoutCache` 与 solve 耗时已在第 19 轮补测：P-55；LAP 第 11 轮接入、第 19 轮
冒烟、第 43 轮复验 30 项 PASS。）


## 运行时字体（第 49 轮）

- B-736 后 `Application::set_fonts` 可在事件循环/窗口运行中调用；新字体在下一帧应用。
- 字体对象原位重建，窗口/GPU 表面不重建；调用方需请求一帧、重建 Engine 测量上下文并丢弃
  `LayoutCache`。
- 依据：egui 运行时刷新字体图集会替换 `/Fonts` 图像与纹理；HarfBuzz/FreeType 场景下
  换 face 后必须清 shaping/raster 缓存，否则会复用旧 glyph/atlas。libliui 的
  `Fonts::reconfigure` + `Shaper::clear_cache` + `Atlas` 重置对应这三层缓存。


## 异步历史与设置面板（第 51 轮）

- `HistorySource` 的抽象让本地 JSON / HTTP 后端共用同一套历史 UI；HTTP 请求放到单个
  worker，`Application::post` 回主线程，Scene 仍是纯值重建。
- 这套接法把“网络等待”隔离在宿主的 worker 层，`ViewState` 只保存接口状态
  （activity/message/notice）；`ctl.history.retry` 走同一条动作分发。
- 设置面板的五族字体在第 52 轮前来自宿主 `fc-list`；B-737 已公开
  `libliui_core_list_system_fonts` / `core::list_system_fonts`，应用改为直接调用，
  不再依赖外部命令。
- 运行时字体 + 即时设置已验证 B-736 的下一帧语义：窗口/GPU 表面不重建，Engine 与
  LayoutCache 由宿主同步刷新；这是后续设置面板、Mini 模式继续扩展的基础。
