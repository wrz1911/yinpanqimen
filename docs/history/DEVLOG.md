# 开发过程记录

> 2026-12-21 一天内完成的前端验证应用，从空目录到接入 LAP。
> 这份记录写的是"AI 在这套架构里是怎么工作的"；逐条问题与定位在
> [`USAGE-NOTES.md`](USAGE-NOTES.md)，设计判断在 [`FRAMEWORK-NOTES.md`](FRAMEWORK-NOTES.md)。

## 工作方式

- **三种反馈通道**，每种抓到过不同类型的错：
  - `capture_next` 截图 → 肉眼（AI 看图）判断构图与层次；
  - `Engine::solve` 的诊断 → 溢出、零尺寸、未知 role；
  - LAP `observe.snapshot` + 自测断言 → 语义状态、交互链路。
- **纯函数 Scene**：`build_scene(view, chart)` 只写作者值；布局数值用 headless 探针
  `yinpanqimen_probe` 查（`fill` / `align` / `app` / `terms` / `history` 五种场景）。
- **单一入口**：鼠标、LAP action、command 都经 `dispatch_target` → `Intent` → sink。
- **稳定 id**：`nav.pan.*` / `board.palace.*` / `ctl.*` / `popup.*` 贯穿命中、意图、
  World 节点与自测。

## 逐轮

| 轮 | 做了什么 | 验证方式 | 关键发现 |
|---|---|---|---|
| 1 | 装 tyme / libqimen 到项目内前缀；CMake 只读引用 libliui；空 Scene 窗口 + PNG 截图 | 真实窗口截图 | Clang 链 GCC 构建的 libqimen 可行；libliui 无安装、无 build-tree package |
| 2 | 三栏骨架 + 顶部信息区（四柱五行色） | 截图 | 四柱居中问题用探针排除（是量错，不是 Fill 的问题） |
| 3 | 九宫：grid 3×3、宫内三行三列、暗干带、驿马 | 6 盘型截图 | 圆角让格线断开；grid 的 fill 画到 padding 上 |
| 4 | 右栏信息 / 功能区 + 最小状态层 + `--selftest` | 自测 8 项 | 覆盖型 leaf 挡命中；inject 与真实输入同路径 |
| 5 | 主题、缩放、截图链路稳定化 | 连续自测 | 宫内文字不随容器缩放（之后每加一层功能都重配预算） |
| 6 | 顶部时间 / 自选局 / 参数控件、长生注音、外圈十二位 | 自测 10 项 | 竖排外圈位只放得下 3 字 |
| 7 | 顶栏（参考 Qt）+ 三栏卡片化（参考 lyren 层次） | 截图 | lyren 的 `bg → surface → fill` + `surface_edge` 直接对应 libliui 的 22 色 |
| 8 | 术语释义弹层、心盘布盘编辑器 | 自测 15 项 | 浮层不能进主 Scene（没有"不参与布局"的节点）；content 表键是全名 |
| 9 | 玄女环、金口诀、山向副盘缩略图 | 截图 + 自测 | leaf 返回错误会中断整棵树绘制 |
| 10 | 动画（参考 lyren motion：弹簧 + 缓动曲线）、紧凑布局 | 自测 17 项 | 背景 leaf 不能当 row 的子节点；Style 表达不了插值 |
| 11 | LAP 接入：World 节点、action、8 个 command、input、render | `scripts/lap` probe / run / session | 4 段 id 被截断（快照暴露）；`command` 参数是 `args` |
| 12 | 盘面工具列（天门地户 / 长生 / 神将 / 玄女 / 八神） | LAP 逐个 act + 快照 | `render.snapshot` 滞后一拍；开关状态要投影到 World |
| 13 | 三宫通气、命理右栏、穿壬右栏 | 截图 + 自测 | 角标不能单独占一行 |
| 14 | 详情词释义、宫位详解入口、主题切换；弹层投影到 World | LAP act + 快照 | 动作后要同步刷新 World，否则快照滞后 |
| 15 | 移星换斗、命理出生时间与姓名、穿壬起课参数、玄女说明 | LAP act / input.inject / 快照 | 回调要在 create 前装配；key 名要宿主解析 |
| 16 | 窗口四角圆角 + 外框阴影的可行性探针；`--sheet` 衬页近似；调研 lyren 的实现 | 帧探针 + 桌面截图 + 读 lyren / libliui 源码 | 窗口 surface 目前无法透明（L-08，根因是 `src/core/window.cpp:854` 的不透明清屏）；CSD 缺 move / show_menu |
| 17 | 按 lyren 补 libliui 的 `move` / `show_menu` / `set_transparent`；应用默认 CSD：圆角、阴影，窗口按钮并入工具栏最右（最小化 / 最大化 / 关闭） | 帧探针像素 + LAP act + 捕获尺寸 | 底色填充也要带圆角；去掉单独标题栏后行高预算恢复 |
| 18 | 观感：强调色只留给选中、圆角统一、通用悬停 / 按下 / 选中弹簧反馈、术语弹层淡入 + 上移 | 截图 + LAP 注入指针悬停 + 自测 | `faint` 是 42% 文字色不是淡底；弹簧收敛到非零时不能丢条目 |
| 19 | 性能测量（接 LayoutCache）、右栏滚动平滑、LAP 冒烟脚本；修命理步进器未接分发、输入后 World 滞后、configure 后不出帧 | `probe bench` + `--stats` + `scripts/lap_smoke.py` + 自测 | `act` 返回 ok ≠ 生效；LAP 截图慢在客户端 PNG 编码；实例别共用 socket 路径 |
| 20 | 交接：写 `docs/HANDOVER.md`；README 按 libliui 的风格重写；C++26 硬基线（CMake + `src/baseline.hpp` 守卫 + 依赖脚本） | 故意用 `-std=c++20` 验证守卫报错；全量构建 + 自测 + 冒烟 | Clang 在 C++23 下也把 `__cpp_static_assert` 报成 C++26 的值，守卫只能用 `__cplusplus` |
| 21 | 复验 libliui B-703…B-714；采用 `hit_transparent` 并删除 `palace_at` / `term_key_at`；回填 README / AGENTS / HANDOVER / FRAMEWORK-NOTES / USAGE-NOTES 的状态 | libliui Debug 11 项相关测试；yinpanqimen 重建 + `--selftest`（70 帧）+ `lap_smoke.py`（30 项） | 旧坑需要分"框架已修 / 应用已采用 / 应用未采用"三种状态，不能笼统写"已修"；LAP 动作后同步、time.control、缓存帧 freshness 是宿主责任 |
| 22 | 采用 libliui B-715 公开动画原语：`src/motion.hpp` 转发 `libliui/ui/motion.hpp`，保留本应用 `pace` | `ui.core_state`（Debug/Release）+ 应用重建 + `--selftest` + `lap_smoke` | 公开曲线/弹簧不等于 Scene 动画值通道；颜色插值、宿主帧泵仍待解决 |
| 23 | 采用 libliui B-716 主题颜色覆盖：`--accent #RRGGBB` 通过 `Theme::with_color` 派生 accent | libliui `ui.theme_c`/`ui.theme_cpp`/ABI/API 索引；应用普通与自定义 accent 自测、LAP 冒烟、截图 | Theme 只能覆盖基础 token；派生 token 与主题文件仍不可写；字体族等剩余缺口未动 |
| 24 | 采用 libliui B-717 rich runs：顶部四柱改成单文本节点 + 逐 span 五行色；宫内干因术语命中 id 保留逐字节点 | libliui `core.xun`/`core.xun_json`/ABI/API；应用重建 + `--selftest` + `lap_smoke` + 截图 | 逐 span role 已可用于排版；省略号/shrink 仍回退基础样式；术语命中 id 阻止宫内干合并 |
| 25 | 采用 libliui B-718 rich runs 边界：省略号显示 span、shrink_text 逐 span 缩放，移除 limitation | libliui `core.xun`/`core.xun_json` + 应用重建 + `--selftest` + `lap_smoke` | 应用无代码改动；rich runs 的显示与自动缩小边界补齐，limitations 恢复 2 条 |
| 26 | 采用 libliui B-719 ColorMix：导航文字从两层 overlay 改成单 text 节点 + text_mix | libliui `core.xun`/`core.xun_json` + 应用 selftest / lap smoke / 截图 | 颜色插值可声明；Scene 仍没有自动动画值通道，宿主仍逐帧重建 |
| 27 | 采用 libliui B-720 Theme 全 token 覆盖：派生颜色与度量 token 可写 | libliui `ui.theme_c`/`ui.theme_cpp`/ABI/API + 应用重建/自测/冒烟 | 应用暂无新使用点；全 token 覆盖由框架提供，主题文件/新 token 仍未做 |
| 28 | 采用 libliui B-721 Canvas 桥接：hairline leaf 改用 ui::Canvas::draw_separator | libliui `core.xun_draw` + 应用重建 / selftest / lap smoke | leaf 内可用 ui::*；ui 控件仍未进入 Scene/World，font/自动动画/LAP host 仍待 |
| 29 | 采用 libliui B-722 字体族入口：`--font-*` 同时设置窗口与 Engine | libliui core/ABI/API + 应用默认/自定义字体 selftest / lap smoke / 截图 | 应用级四族可用；每节点 face、字重轴、字体文件仍未做 |
| 30 | 采用 text_align（工具/窗口按钮）与 aspect（弹层卡片）；B-723 修正 custom 诊断并复核头注释 | libliui `core.xun` + 应用重建/selftest/lap smoke/截图 | X-03/X-06/X-08/X-09 已采用/已修；X-05/X-12/X-14 等仍待 |
| 31 | 术语弹层改用主 Scene 的 layout_exempt 子节点，去掉独立 popup Scene/Plan | 应用重建/selftest/lap smoke/普通与 sheet 弹层截图 | X-12 已采用；非 sheet 视觉一致，sheet 弹层改在衬页内；X-05/X-14 等仍待 |
| 32 | 采用 libliui B-724 grid fill 内容盒修正 | libliui `core.xun_draw` + 应用重建/selftest/lap smoke/截图 | X-05 已修；应用无需改 Scene，marks 仍画外带；X-14 等仍待 |
| 33 | 采用 libliui B-725 alternate 字体族与按节点 font_family | libliui core/ABI/API + 应用默认/alt selftest、lap smoke、截图 | 盘面角色可单独用宋/楷；仍只有 default/alternate 两个字体角色 |
| 34 | 采用 libliui B-726 AnimatedValue 目标/值通道 | libliui `ui.core_state` + 应用重建/selftest/lap smoke | 应用动画面板改用统一 target/value；Scene 仍由宿主逐帧重建 |
| 35 | 采用 libliui B-727 Theme 自定义 token 与主题文件 | libliui theme C/C++/xun + 应用 --brand/--theme-file selftest/lap smoke/截图 | 命名自定义色与主题文件可用；多套命名主题仍不做 |
| 36 | 采用 libliui B-728 UI 控件节点：历史按钮改 Kind::ui + UiRegistry | libliui xun/xun_draw/xun_json + 应用 selftest/lap smoke/截图 | ui 控件进入 Scene/World；尺寸显式，UI 自动测量未接；X-14 自动时钟仍待 |
| 37 | 采用 libliui B-729：UI button 自动测量 | libliui xun/ABI/API + 应用 selftest/lap smoke/截图 | 历史按钮 Hug 宽由 ui::measure_button 得出；其他 UI 控件仍显式 |
| 38 | 采用 libliui B-730 Scene 动画值通道 | libliui xun/xun_json + 应用 selftest/lap smoke/截图 | board.fade、nav.select.* 走 Scene 通道；宿主仍推进/重建，无自动时钟 |
| 39 | 采用 libliui B-731 AnimatedValue 默认响应与 Scene 推进 | libliui motion/xun/ABI/API + 应用 selftest/lap smoke | NavAnim/NodeAnim 单参 advance；Scene::advance 待应用持久化；无自动时钟 |
| 40 | 持久化导航 Scene 通道；修正选中宫重复 ID | 应用重建/selftest/lap smoke/选中截图 | nav.select.* 跨重建保留并 Scene::advance 后回写；选中宫 0 diagnostics |
| 41 | 采用 libliui B-732 UI chip 自动测量 | libliui xun/ABI/API + 应用 selftest/lap smoke/截图 | 存盘按钮改 UI chip，宽度 Hug；其他 UI 控件仍显式 |
| 42 | 采用 libliui B-733 ThemeSet 多套命名主题 | libliui ui.theme_cpp + 应用 contrast selftest/lap smoke/截图 | --theme contrast 可选；ThemeSet 无常量主题文件与 C API |
| 43 | 动画帧泵 P0：board/fx/popup/nav/scroll 通道化；P1 诊断矩阵 | libliui xun/xun_json/ABI/API + 应用 stats/selftest/lap smoke/截图 | 纯动画帧 rebuilds 1/0 needs（12 帧启动）；selftest 65/7 needs；诊断矩阵 11 项通过 |
| 44 | 因能力补齐解锁：小窗口字号（text_scale + aspect）、胶囊 fill_mix 悬停、盘型交叉淡化、LAP World 时钟 / time.control、AT-SPI、frame_generation 回填、工具栏四个 ui chip 统一 | 诊断矩阵（含 1100×720 / 1024×680）+ LAP time.control 暂停 / step + 冒烟 | tick 为 World 时间变化常要帧 → 只在该动画或暂停切换时要帧；交叉淡化旧盘用 `board.prev.*` 前缀且不参与命中 / World |
| 45 | 采用 libliui B-735 节点级缩放（`Style::scale` / `scale_channel`），按钮按压 0.975 缩放；修正第 44 轮文档残留 | libliui xun/xun_json/xun_draw + 应用 selftest/lap smoke/截图 | 缩放只作用于绘制，布局/命中/World 不变；仍无弹层毛玻璃、自动时钟、任意字体家族 |
| 46 | LAP host-only 静态信息与事件订阅验证 | AT-SPI smoke + LAP event smoke + selftest/lap smoke | 顶部信息 / 四柱 host-only；Agent snapshot 过滤；observe.subscribe 收到 node.changed |
| 47 | 本地存盘 / 历史 / 导出最小实现 | persistence smoke + selftest/lap smoke | version 1 JSON、历史弹层恢复/删除、导出 PNG；第 47 轮时字体设置尚未进入快照（第 49 轮补上） |
| 48 | HistorySource 接口与导出目录选项 | persistence smoke（自定义 --export-dir）+ selftest/lap smoke | save/list/load/remove 可替换；历史目录与导出目录分离 |
| 49 | libliui 运行时字体切换；应用字体快照/历史恢复 | libliui core.cpp_application/core.text_layout/core.xun*/abi/API + 应用 font_history_smoke/selftest/lap | Fonts 原位重建；Engine 测量上下文必须同步；LayoutCache 丢弃；旧快照缺字体字段按默认 |
| 50 | HTTP + SQLite 服务端历史（HttpHistorySource + 参考服务） | remote_history_smoke + persistence smoke + selftest/lap | 服务端权威、条目不可变、写穿；第 51 轮改为异步，无认证/TLS/离线合并 |
| 51 | HTTP 历史异步化 + 设置面板/字体选择器 | async_history_smoke + settings_smoke + probe popups + 原冒烟 | 单 worker + Application::post；history_activity/generation/重试；设置面板初版用 fc-list 字体列表，live set_fonts |
| 52 | 公共字体族枚举 API（B-737）并替换应用 fc-list | libliui 字体/ABI/API 索引 + 应用 settings/font smoke | 回调借用字符串；CJK/MONO/SERIF flags；应用不再依赖外部命令 |
| 53 | 后端小修：导出排队与重名避让（路径帧末生成 + 预留表）、提示 3 秒自动消散（`show_notice` + 计时线程 + generation）、`history_http` 的 `valid_id` 对齐 `.`/`..`、`post_main` 失败复位 `history_activity`；导出结果进提示 | selftest / lap smoke / probe history / probe popups + LAP 实测（提示自动消失、同秒预占文件名得 `-3`） | 捕获回调是异步的，只查文件存在会在同帧排队时重名 → 加 `export_reserved`；`show_notice` 定义处曾被批量替换误改要留意 |
| 54 | 缺口盘点并交回后端：HANDOVER 新增缺口盘点一节（当时 §19，现归档到 history/HANDOVER-ROUNDS-44-59.md；后端 8 项 / 前端 6 项 / libliui 4 项；真太阳时后由用户明确剔除，余 7 项），修正 FRAMEWORK-NOTES 里"设置面板未画"的过期行 | 文档核对（源码 + README + FRAMEWORK-NOTES + HANDOVER）+ 链接检查 | 未改代码；新 smoke（persistence / font / remote / async / settings / atspi / lap_events）未重跑 |
| 55 | 请求参数 / 偏好跨启动恢复：`last.json` + 启动读取 + 退出写入；显式 CLI 状态参数跳过恢复；字体不可用回退 | selftest / lap / persistence / font / remote / settings / async / last_state smoke + atspi / events | 只在正常退出保存；`--selftest` / `--screenshot` 跳过；测试脚本改用临时状态目录避免污染 |
| 56 | 后端 1~6 项 MVP：MingLiSource、ChartSession 心盘写回、libqimen 释义补全、历史 token/TLS/分页/搜索、Mini 契约、export/history-url 设置持久化 | libqimen unit；app selftest/lap/probes/mingli/xinpan + auth/remote/last_state smoke | 前端 UI 与跨启动心盘 overlay 未做；token 不落盘 |
| 57 | 快照字段校验补强（`snapshot_fields_valid`：rotation 0..7 / jinkou -1..11 / 时间合法）；核对后端第 55–56 轮（last.json 恢复、MingLiSource、ChartSession、历史服务 token/TLS/分页/搜索、Mini 契约、libqimen 释义） | 源码核对 + selftest + probe mingli / xinpan + 坏 rotation 的 last.json 启动测试 | 后端新 smoke（last_state / auth_history 等）未重跑；`make_theme` 的 `saved_theme_applied` 块缩进待整理（不影响逻辑） |
| 58 | 前端拿到后端接口后补 UI：命理下钻（MingLiSource + 大运/流年/流月/流日/流时）、Mini 模式（契约隐藏左右栏 + 双击中宫 + 窗口 1200×680 还原）、历史弹层搜索/分页（HistorySource::list_page）、设置弹层导出目录/令牌只读展示；紧凑布局加高度阈值（<740） | selftest 47 行（20 项场景诊断）+ lap_smoke 36 项 + persistence/remote/auth/async/settings smoke + LAP 手动（下钻 act、Mini World 节点、历史分页搜索） | Mini 1200×680 起初纵向溢出 → compact 加高度阈值；Mini 1024 工具栏溢出 → 紧凑宽下只留双击入口 |
| 59 | 寄宫第二字（心盘编辑器 7 字段）；命理下钻列表点选直跳（含大运列表、跨月日号去重）；双击中宫端到端（LAP 注入 double_click + 无障碍描述）；headless golden 探针（节点指纹 + 诊断） | selftest 48 行 + lap_smoke 44 项 + probe golden/popups + 六盘型诊断 0 | 流日按节气跨月重复日号导致 pick id 重复 → 只给第一次出现加跳转 id；探针主题缺 brand 自定义色 → 选中框报 custom token 缺失，已补 |
| 60 | 文档归档与交回后端：HANDOVER 的 §9–§24 移入 history/HANDOVER-ROUNDS-44-59.md，AGENTS 逐轮小节移入 history/AGENTS-ROUNDS-44-59.md，MINI-MODE.md 移入 history/；HANDOVER 重写 §4 / §7 / §9（交回后端） | 文档核对 + 链接检查（无代码改动） | 归档后主文档只留当前状态与仍有有效的坑表 |
| 61 | 心盘 overlay 跨启动（last.json 存操作序列，启动取盘后重放；清空同步清 overlay）；libqimen 命理视图加 `MingLiSelection`、`selected_day_index`、`selected_hour`；前端流日改完整索引、流时可点 | libqimen unit；app selftest / lap_smoke / last_state_smoke / 新 xinpan_persist_smoke；probe mingli/xinpan/history/golden；golden 指纹更新 | overlay 目前只保存当前请求的一份记录；fill 的跨启动重放只由 probe JSON 往返覆盖，未在真实 LAP 中单测；流日重复日号的旧限制已移除 |
| 62 | Qt 差距 1~4 项接口：TermSource 全量（geju/武称/十神/纳音/神煞/结构块/help:jinkou）；历史元数据/过滤/清空/导入导出/存档/去重/trim + HTTP PATCH/DELETE；XinPanSource + 坤2取局；金口诀时盘+心盘、细项、换将/说明；命理四柱神煞/司令/纳音展示 | libqimen unit；app selftest / lap / persistence / remote / auth / last_state / xinpan_persist；probe terms/history/xinpan/mingli/popup/golden；金口诀切换/说明 LAP 手点 | 历史 UI 未画；TermEntry.blocks 未渲染；玄女说明未重写；金口诀口径按 Qt 改为时盘+心盘 |
| 63 | 前端复扫 Qt 版：用 qimen_app --screenshot 预览六盘型 + 选中 4，读 board_widget / detail_documents / main_window 的绘制与交互；清点缺口写入 QT-PARITY-AUDIT §7（A 前端可做 16 项 / B 视觉行为差异 6 项 / C 后端 2+释义 / D libliui 4） | Qt 预览 7 张 + 新版 7 张对照 + 代码核对（未改功能） | B 组（图标 / 页签 / 列式表 / 着色口径 / 控件形态 / 主题选项）需用户先定是否对齐 |
| 64 | 前端 Qt 缺口收口 A1–A9 + A11：存盘对话框（标题/备注、去重）、收藏/备注/筛选/清空、历史 JSON 与 .qimen 存档导入导出、宫位完整详解页签 + 武称 + blocks 排版（右键宫位入口）、坤 2 取局；文本编辑统一 text_focus/text_buffer | 7 个 smoke 适配对话框流程；settings_smoke 适配去重；selftest 50 行（22 项诊断）；lap_smoke 44 项；probe golden 13 cases / popups；LAP 手测各新控件 | 历史/存档导入导出走导出目录固定文件名（无文件选择框）；libliui 无字重，粗体用 accent 近似；A10 / A12–A16 仍待排 |
| 65 | B 组按用户决定收口：左栏 6 个线稿图标（Canvas 叶子）、右栏页签（详情/移星换斗/向角度选局/金口诀/命理）+ 卡片 ▼/▶ 折叠、Qt 着色口径（四害自定义色 sihai.* / 人八神水 / 地八神土 / 玄女与四维字金 / 外圈地支五行 / 图例）、顶部时间下拉（A12，年 1900–2100）；B3 列式表格交后端；修长 LAP 会话退出卡住（agency 泵停止标记） | selftest 56 行（26 项诊断）；lap_smoke 52 项；probe golden 17 cases / popups；10 个 smoke 全过；LAP 手测/截图 | 时间下拉是居中弹层不是 popover；B3 待后端 MingLiTable；A10/A13–A16 仍待排 |
| 66 | A 组前端剩余项：命理十神/纳音/神煞术语点击（A10）、快捷键（A13：方向键步进/Ctrl+S/Ctrl+H/Esc 退出 Mini 与关弹层）、关于弹层 + 配置/历史路径（A14）、窗口尺寸跨启动 window.json（A15）、流月列表节气名+日期（A16）；根因修复 agency 泵饿死主循环（tick 单飞 pending） | selftest 72 行（27 项诊断）；lap_smoke 64 项；probe golden 18 cases / popups；10 个 smoke；窗口尺寸 LAP 手测 | 窗口尺寸文件是前端自有 window.json（不改后端快照）；Ctrl 组合键只由 LAP 注入验证，真实合成器按键未手测 |
| 67 | 新增 `docs/BACKEND-HANDOFF.md` 后端交接书（状态基线、按优先级的后端待办 B3/C1/C2/C3、接口约定、验证命令、明确不做、已知限制与坑）；README / HANDOVER §0 §8 / AGENTS 文档地图挂链 | 文档核对 + 链接检查（无代码改动） | 交接书是当前快照；后端待办的细节以 HANDOVER §4 与 QT-PARITY-AUDIT 为准 |
| 68 | B3 后端：libqimen `MingLiTable` 列式模型（列 = 小运+大运，列内流年/年龄/十神/神煞/选中态）+ `build_mingli_table`；`LiuNianItem` / `BaZiLiuNianEntry` 补十神；`MingLiSource::table`；probe mingli 输出表格统计 | libqimen ctest 3 项；app 构建 + probe mingli；B3 相关单测 | 前端尚未按 `MingLiTable` 改列式展示；C1/C2/C3 未动 |
| 69 | C1 单实例激活（state_dir/instance.sock，第二实例退出，主实例 request_activation）；C2 历史日期范围过滤 from/to（本地 + HTTP）；C3 核对 Qt 玄女/金口诀帮助内容并标记为按用户决定采用 | app 构建 / selftest / 新 single_instance_smoke / auth_history_smoke / probe mingli/history/xinpan/golden；libqimen ctest | 单实例不转发第二实例参数；C2 离线队列/冲突合并/增量/本地并发容错未做；C3 不再重写文案 |
| 70 | C2 历史生产化增量：updated_at + since 增量过滤（本地/HTTP/SQLite）；服务端按签名原子 upsert（unique=1，保留 favorite、空 note 回退）；HttpHistorySource 持久化 outbox（断线写入入队，下次请求 flush）；本地历史写路径 flock；新增 offline_outbox_smoke | app 构建 / selftest / offline_outbox_smoke / auth_history_smoke / async_history_smoke / remote_history_smoke / persistence_smoke / last_state_smoke / single_instance_smoke / probe history/mingli/golden；libqimen ctest | 增量无删除 tombstone；outbox 无后台定时重试、读取不回落缓存；单实例参数不转发；TLS 自动握手未测 |
| 71 | 前端接后端第 68–70 轮：命理「大运·流年」按 MingLiTable 改列式表格（横向滚动、点大运列/流年复用 drill.pick，年份 id 带列号；替换旧大运/流年网格）；历史弹层日期范围筛选 UI（from/to 编辑校验 + 清除，HistoryListQuery.from/to）；确认 C1 单实例 / C3 文案无需前端改动 | app selftest 78 行（27 诊断）/ lap_smoke 77 项 / probe golden 18 cases / popups / mingli / terms / history / xinpan / 12 个 smoke（含 offline_outbox、single_instance）/ libqimen ctest（后端） | 列式表横向滚动靠滚轮、无滚动条；增量 since/outbox 前端未加额外 UI（后端自动） |
| 72 | 修盘面发灰：帧内 solve 不再复用 LayoutCache（缓存键不含动画通道值，ResolvedStyle 被冻在首帧 opacity；hover/press/淡入/淡出随之恢复）；Mini 真实合成器手测由用户确认通过，文档移除该待办 | selftest 78 行（27 诊断）/ lap_smoke 77 项 / probe golden 18 cases / popups / mingli / history / xinpan / 12 个 smoke；真实启动 LAP 截图盘面 min L=21（修复前 104）、--stats 帧耗时约 1ms | libliui LayoutCache 与通道缓存问题记在 FRAMEWORK-NOTES，未改 libliui |
| 73 | 交接记录写明 libliui LayoutCache 与动画通道问题（BACKEND-HANDOFF §3.6：根因行号、复现步骤、前端规避、建议修法与验收；HANDOVER §6 坑表加一行） | 文档核对 + 链接检查（无代码改动） | 待 libliui / 巽为风侧修复缓存键后，前端可再评估恢复传 layout_cache |
| 74 | libliui B-740 修复 LayoutCache：cache_key 纳入节点 / 状态样式 / role recipe 引用的动画通道当前值；前端恢复帧内 solve / refresh_world 传 layout_cache；补 B-740 文档与 core.xun 回归 | libliui 全量 160 项 ctest；app selftest / lap_smoke / probe golden；--stats 616 entries / 210 hits；真实启动截图盘面 min L≈8 | 动画通道多时会按节点引用值失效缓存；仍有自动动画时钟等 D 组缺口 |
| 75 | 后端 C2 收尾：删除 tombstone + since.removed；outbox 5s 后台重试 + 离线读缓存回退；C1 转发 XDG 激活 token 并在最小化时主循环处理；libliui B-741 自动动画时钟并由前端接入；TLS smoke + CA 环境变量；ASan/UBSan 自测/探针 | libliui 160 项 ctest；app selftest/lap/golden；offline_outbox/auth/async/remote/persistence/last_state/single_instance/tls smoke；ASan selftest + probe golden/history | C1 最小化且无桌面 token 时 KWin 不恢复；多端字段级合并/多写者读一致性未做；ASan 关了 leak 检测 |
| 76 | libqimen B4：`MingLiPanel` 五表语义化富文本模型（tone/size/bold/link/选中/跨度）+ `build_mingli_panel`；app `MingLiSource::panel` 与 probe 统计；libliui B-742：景的轻量 Markdown 提升为公共 `libliui/ui/markdown.hpp`；B-743 景直接使用公共头并删除 `examples/jing/markdown.hpp` 旧包装 | libqimen ctest（ABI + 面板单测）；app 构建/probe mingli；libliui jing.markdown 与全量测试 | 前端尚未按 `MingLiPanel` 重画右栏；公共 Markdown 仍为轻量支持范围（无斜体/HTML/引用式链接/转义），只适合说明文本 |
| 77 | 前端接 B4：右栏命理页按 MingLiPanel 五表渲染（主表/大运·流年/流月/流日/流时 + notes；tone→主题色、size→TextRole、selected；密集表 36px 固定格 + 横向滚动 mingli.panel.scroll.<kind>；交互沿用既有 ctl.mingli.* 语义，其它术语 `ctl.mingli.panel.term.<t>.<r>.<c>.<b>.<k>` 由 dispatch 按值试术语前缀；去掉旧卡片拼接与 mingli_table） | selftest 78 行（27 诊断）/ lap_smoke 77 项 / probe golden 18 cases（已重写，0 诊断）/ popups·mingli·terms·history·xinpan / 13 个 smoke（含 tls_history）/ 真实启动截图核对五表与横向滚动 | bold 无字重未单独表达；row_span/col_span 当前全 1 未处理；libliui 无粗体字重 |
| 78 | 文档整理：已完成 / 历史文档归档到 `docs/history/`（DEVLOG / QT-PARITY-AUDIT / FRAMEWORK-NOTES / USAGE-NOTES 移入；HANDOVER 原 §9–§23 → HANDOVER-ROUNDS-60-77.md；AGENTS 第 64–77 轮 → AGENTS-ROUNDS-60-77.md）；BACKEND-HANDOFF 重写为全栈交接书（后端同时接手前端：待办归属 / 代码地图 / 改动流程 / 接口约定 / 验证 / 坑 / 文档地图）；历史文件相对链接维护 | 文档整理 + 全仓相对链接检查；无代码改动 | 上一级只留 README / AGENTS / HANDOVER / BACKEND-HANDOFF |
| 79 | 前端接入 `Layout::shrink_text`：新增 `bounded_label`，用于固定高度工具按钮 / 胶囊 / 窗口按钮文字（高度不足时自动缩小）；保留 `text_scale` 小窗口方案与最小尺寸 1024×680；确认 Mini 只保留工具栏按钮 / 左键双击中宫，不加右键菜单 | app 构建 / selftest / lap_smoke / probe golden | `shrink_text` 仅按高度收缩；900×600 的宽度溢出仍在（最小尺寸未放宽） |
| 80 | 命理右栏表格加框线：`push_mingli_panel` 的每个单元格（主表 / 大运·流年 / 流月 / 流日 / 流时，含空格）加 `ThemeColor::line` 1px 边框；保留语义 tone/size/选中态 | app 构建 / selftest / lap_smoke / probe golden / 1440×900 命理页截图核对 | 框线为单元格四边框线，未做跨行列合并（当前模型全 1） |
| 81 | 命理入口对齐 Qt：出生时间从右栏删除，改为主界面顶栏时间字段（命理态读写 `mingli_time`，时间下拉/此刻/方向键同一来源）；移除右栏「命理下钻」独立步进器与旧计时 helper，大运 / 流年 / 流月 / 流日 / 流时全部走下方表格点选；右栏保留姓名 / 性别 / 生肖与 MingLiPanel 五表框线 | app 构建 / selftest 79 行（27 诊断）/ lap_smoke 76 项 / probe golden 18 cases（`--write` 更新，命理节点 1076→1002）/ popups / mingli / 1440×900 命理页截图 | 顶栏时间字段在命理态换成出生时间，非命理盘不变；`ctl.mingli.drill.*` 步进分发留作兼容但已无 UI 节点 |
| 82 | 命理右栏表格改 Excel 式连续网格：去掉逐格 1px border 与 2/4px 格间距；grid 用 `line` 底色 + 1px gap + 外框线，单元格铺 `fill` 底色并加内边距，主表与密集表行列线连续 | app 构建 / selftest / lap_smoke / probe golden / popups / mingli / 1440×900 命理页截图 | 仍不做 row_span/col_span 合并；内边距会略增加表格高度 |
| 83 | 人八神 / 地八神默认关闭（`ViewState` / `ViewSnapshot` 同步）；加 `deity_defaults_v2` 兼容标记：旧 last / 历史快照缺失时迁移为关，新存盘后保留用户选择；修保存主题路径：旧 `theme_text` 缺 `custom.sihai.*` / `custom.brand` 时补默认四害色与 brand，已有自定义色保留 | app 构建 / selftest 80 行（27 诊断）/ lap_smoke 76 项 / probe golden·popups·mingli·history / 13 个 smoke / 临时旧快照验证四害色恢复、旧标记迁移、新标记保留 | 四害色丢失根因是 `saved_theme_applied` 分支跳过了 sihai/brand 默认注入；`show_life_stage` 默认未改 |
| 84 | 按验证矩阵全量复跑并补齐旧失败：紧凑两字干 `text_scale` 0.9→0.85（1024×680 左槽 50px 放不下 52px）；selftest 四柱断言改为对齐盘面 grid 中心（e263703 新语义）；`lap_smoke.py` 移星换斗页签断言改静态 7 副盘（无 `ctl.rot.*`）；golden 18 cases 重写；`BACKEND-HANDOFF.md` 验证矩阵把 `lap_events.py` 从 `${s}_smoke.py` 循环拆出 | 构建 / selftest PASS（99 行 ok，29 诊断）/ lap_smoke 74 项 / probe 10 模式 / 13 个 smoke / LAP 手动观察 rotation 页签快照 | 1024 溢出根因是 8cffd97 对称 4/2/4 权重后紧凑左槽变窄；旧 selftest 断言早于 e263703 |
| 85 | 心盘编辑器改 Qt 式按钮布局（参考 yinpanqimen-qt XinPanDialog）：八神 / 九星 / 八门 / 天盘干 / 地盘干五组按钮行，每行 8–9 个等宽 chip（`ctl.xinpan.<field>.<选项下标>`，选中 accent 描边），点按钮直接选值（`edit_xinpan` value = 选项下标）；选干清空寄宫次干（天盘次干 / 地盘次干两行移除，同 JS/Qt）；卡片 480→560；palette `interactive_id` 放行新 id；`dispatch_target` 解析按钮 id；`selftest` 心盘断言改为点「冲」/「天盘干壬」；`xinpan_persist_smoke.py` 改点 `ctl.xinpan.star.2` | 构建 / selftest PASS（99 行 ok，29 诊断）/ 心盘 1440×900 截图 0 诊断 / probe golden 18 cases --write（0 诊断，state.xinpan 545/609 节点）/ xinpan_persist_smoke 通过；按用户「默认先不跑全量测试」未跑 lap_smoke 与 13 smoke | 心盘弹层字段数缺口关闭（与 Qt 五组对齐）；按用户选择保留五组（不做次干手编）|

## 现在的规模

- 源码（src + tools）约 15700 行；Scene 时盘 1440×900 490 个 solved 节点（golden 数据，右栏只画当前页签，各盘型按页签不同），World 节点随盘型与页签约 60–300。
- 自测 78 行 ok（含 27 项场景诊断）；LAP 冒烟 77 项、8 个 command；使用心得
  [USAGE-NOTES.md](USAGE-NOTES.md) 74 条仍在有效期（另有 18 条已修条目与第 21–43 轮
  记录在 [history/](README.md)）。

## 如果框架补齐

以下绕路会消失，Scene 代码大约能瘦一半（已经补上的标在括号里）：

- 装饰 / 背景节点（不参与布局与命中）→ 去掉宫内 3 列容器、overlay 包背景、盘外标记
  的命中映射（`layout_exempt` + `hit_transparent` 已提供；命中映射已删除，其他
  结构尚未重构）；
- `text-align` + `rich runs` → 去掉逐字拆节点与两层叠字（B-717 rich runs 已采用
  顶部四柱；`text_align` 已采用（工具 / 窗口按钮）；宫内干因术语命中 id 仍拆节点）；
- 浮层 / 叠加层入口 → 术语弹层不用单独一个 Scene（`layout_exempt` 已提供；
  第 31 轮已采用单 Scene）；
- 动画值通道 → 过渡不用每帧重建 Scene（B-730/B-731 通道已提供并采用，第 43 轮；
  仍没有求解器自动时钟）；
- leaf 失败不中断整棵树 → 装饰性错误不会让整块界面消失（B-704 已修，应用侧
  不再需要处理）。
