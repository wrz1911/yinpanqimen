# HANDOVER 逐轮记录 · 第 44–59 轮（归档）

> 原 `docs/HANDOVER.md` §9–§24（第 44 轮至第 59 轮，2026-12-21）。这些轮次都已完成
> 并合并；当前状态、还没补的缺口与后端待办看 [../HANDOVER.md](../HANDOVER.md)。
> 编号与原文保持不变。

## 9. 第 44 轮交接（2026-12-21，`f355f18`）

此前因为 libliui 缺能力而搁置的项，B-703…B-734 之后都能做了，这一轮把它们落地。
接口与节点 id 都没有变，后端接手面不变。

| 项 | 做了什么 | 验证 |
|---|---|---|
| 小窗口字号自适应（原 X-07，已归档） | 紧凑布局里两字干用 `Style::text_scale = 0.9`；移星换斗 / 山向副盘缩略图 `Fill + aspect = 1`（不再固定 56px）；`--selftest` 诊断矩阵加 1100×720 与 1024×680 两档（共 13 项） | 六盘型 × {1440×900, 1100×720, 1024×680, `--sheet`} 全部 0 诊断；`--selftest` PASS（36 行 ok） |
| 胶囊按钮悬停过渡 | `make_chip` 用 `Style::fill_mix` + `amount_channel`（hug 宽度下也能淡入） | 自测 / 冒烟 |
| 盘型切换交叉淡化 | 数据变化时把旧盘（旋转后的显示盘）建一份 `board.prev.*` 副本叠在新盘上层，全树 `hit_transparent`、`interactive_id` 前缀返回空，`opacity_channel = "board.crossfade"` 从 1 降到 0（约 250 ms）；截图 / 自测模式不触发 | 过渡期间无诊断 / 无重复 id；冒烟 30 项 PASS |
| LAP `time.control` | LAP 开启后动画时钟改用 World 时间（加偏移与单调时钟连续）；暂停时帧里不自循环，host tick 在时间推进（step）或暂停切换时按需请求帧 | 暂停后注入悬停只多 1 帧；5 次 step 多 5 帧；恢复后动画继续 |
| AT-SPI | host 的 `atspi_application_name = "yinpanqimen"`，host 自动投影，无总线时降级；启动日志 `agency: … (atspi=available)` | 日志显示 available |
| `frame_generation` | `src/agency_frame_snapshot.hpp` 回填参考 provider 的 `frame_generation`，`render.snapshot` 结果带代次 | 编译 / 冒烟 |
| 工具栏外观 | 主题 / 存盘 / 导出 / 历史统一为 `Kind::ui` chip（id 不变） | 截图 |

后端接手时注意（本轮新增的几条）：

- **动画时钟**：无 agency 时是 `steady_clock`；LAP 开启后是 World 时间 + 偏移。
  `time.control pause` 会停掉所有过渡（包括交叉淡化），`resume` / `step` 再放行。
- **交叉淡化只在盘面数据变化时触发**（`request_key` 变了：盘型 / 时间 / 局数 /
  山向·穿壬·命理参数 / 姓名 / 性别 / 金口诀地分）。移星换斗（旋转）不换数据，不触发。
- **旧盘副本 id 前缀 `board.prev.`**，不要给它加交互，也不要投影到 World。
- **工具栏四个功能按钮都是 `Kind::ui` chip**，`UiRegistry` 回调注册在
  `src/leaves.cpp`（`button` / `chip` 两个）。
- `--selftest` 诊断矩阵现在是 13 项（选中宫 0..9 + 弹层 + 1100×720 + 1024×680）。

仍做不了（框架仍缺，见 [FRAMEWORK-NOTES.md](../FRAMEWORK-NOTES.md)）：弹层毛玻璃（无
backdrop 模糊）、求解器自动动画时钟、任意字体家族 / 每 glyph face。

## 10. 第 45 轮交接（2026-12-21，`de6035d` 节点缩放）

- libliui B-735 增加 `Style::scale` / `scale_channel`；绘制围绕节点中心做仿射
  缩放，布局、命中、World 不变；`scale_invalid` 回退 1。
- 应用按钮（chip / 工具按钮 / 窗口按钮）通过 `scale.press` 通道做 0.975 的
  按压缩放；`make_chip`、工具栏 ui chip 和按钮均接入。
- 本轮同时修正第 44 轮文档残留（README 阶段与旧计数、frame_generation 描述、
  DEVLOG 规模数字、HANDOVER 归档篇数）；第 47 轮后 history 采用记录为 25 篇。
- 验证：libliui `core.xun` / `core.xun_json` / `core.xun_draw`；应用
  `--selftest` 36 行 ok（13 项场景诊断）、`lap_smoke.py` 30 项 PASS。

## 11. 第 46 轮交接（2026-12-21，LAP host-only 与事件订阅）

- `AgencyRuntime::sync` 新增 host-only label：顶部左侧五条、右侧五条与四柱；
  名称包含值，description 标“顶部信息”或“四柱”；Agent 的 snapshot / act /
  event 过滤，AT-SPI 可见。
- 新增 `scripts/atspi_smoke.py`（GI Atspi）与 `scripts/lap_events.py`（直接
  socket 保留通知流）；后者验证 host-only 不进入 Agent 快照，并等待
  `observe.subscribe` 的 `node.changed` 通知。
- 验证：AT-SPI host-only smoke 通过，LAP event smoke 通过，默认 selftest
  36 行 ok，lap_smoke 30 项 PASS。


## 12. 第 47 轮交接（2026-12-21，本地存盘 / 历史 / 导出）

- `src/history.{hpp,cpp}` 新增 `HistoryStore`：version 1 JSON，一条一个文件，
  目录由 `--state-dir` 指定；默认 XDG_STATE_HOME 或 ~/.local/state。
- `ctl.action.save`、`ctl.action.history`、`ctl.action.export` 接入；历史弹层
  支持点击标题恢复、删除条目；恢复后主题按 `theme_text` 重建。
- 导出路径 `<state-dir>/exports/yinpanqimen-<时间>.png`；脚本
  `scripts/persistence_smoke.py` 覆盖保存→恢复→删除→导出。
- 验证：persistence smoke、默认 selftest 36 行 ok、lap_smoke 30 项 PASS。
- 边界：字体设置不进入快照；无排序 / 搜索 / 撤销；无服务端同步。

## 13. 第 48 轮交接（2026-12-21，HistorySource 与导出目录）

- 新增 `HistorySource` 抽象（`save` / `list` / `load` / `remove`），`HistoryStore`
  继承它；`main` 通过接口引用调用，服务端后端可替换实现。
- 新增 `--export-dir PATH`；默认 `<state-dir>/exports`。`scripts/persistence_smoke.py`
  使用独立导出目录验证。
- 验证：persistence smoke、默认 selftest 36 行 ok、lap_smoke 30 项 PASS。


## 14. 第 49 轮交接（2026-12-21，运行时字体切换）

- libliui B-736：`Application::set_fonts` 在运行中挂起 FontSpec，下一帧在
  `WaylandState::reconfigure_fonts` 中原位重建 Fonts、清 Shaper 缓存、重置 Atlas，
  保留 GPU / 窗口表面；`xun::Engine::set_fonts` 重建测量上下文。
- 应用快照增加五族 `font_*`；恢复时调用 live `set_fonts`，旧 version 1 文件缺字段
  按默认字体。`font_history_smoke.py` 覆盖跨进程保存 / 恢复。
- 验证：libliui `core.cpp_application`、`core.text_layout`、`core.xun*`、
  `core.abi_*`、`core.llm_api_index`；应用 `font_history_smoke.py`、selftest、lap smoke。

## 15. 第 50 轮交接（2026-12-21，HTTP + SQLite 服务端历史）

- `HttpHistorySource`（libcurl）实现 `HistorySource`；`--history-url URL` 切换后端；
  本机未传时仍用本地 JSON。
- `scripts/history_server.py` 是参考服务（Python stdlib + SQLite）：
  `GET/POST /v1/history`、`GET/DELETE /v1/history/<id>`；条目不可变、保存新建、
  删除硬删，服务端权威，客户端写穿、列表刷新即可见。
- `scripts/remote_history_smoke.py` 覆盖保存两条 → 恢复 → 删除 → 服务端核对。
- 边界（第 51 轮起异步）：第 50 轮时同步请求在 UI 线程；无认证 / TLS / 离线队列 / 冲突合并。


## 16. 第 51 轮交接（2026-12-21，HTTP 历史异步化与设置面板）

- HTTP 历史操作进入单 `std::jthread` worker，完成通过 `Application::post` 回主线程；
  本地 JSON 路径保持同步。`history_activity` 驱动工具栏标签、弹层状态、重试按钮和
  notice；每次请求带 generation 校验。
- 设置弹层：主题循环；五族字体从系统字体列表选择（第 52 轮起改用 libliui 公共
  枚举 API，中文/歌词按 CJK 标记过滤）；恢复默认字体；历史后端只读显示。字体立即
  live 生效，快照继续记录五族字体。
- `FontSelection` 现在在 `ViewState::fonts`，`view.theme_name` 与 `options` 同步；
  字体切换需要请求一帧并重建 `LayoutCache`。
- 新增测试：`async_history_smoke.py`（慢服务/离线/中途关闭）、`settings_smoke.py`、
  `probe popups`（设置/历史/notice 双尺寸零诊断）。
- 边界：没有取消正在进行的网络请求；设置面板不改变启动参数中的目录或历史后端。
  第 52 轮后字体族枚举已收进 libliui，不再依赖 `fc-list`。


## 17. 第 52 轮交接（2026-12-21，公共字体枚举 API）

- libliui B-737：新增 `libliui_core_font_family`、flags、回调与
  `libliui_core_list_system_fonts`；C++ 包装 `core::list_system_fonts`。
- 应用设置面板删除宿主 `fc-list` 命令，直接使用公共枚举；中文/歌词用 `cjk` 标记
  过滤。`font.hpp` 已被 API 索引收录。
- 验证：libliui 8 项相关 ctest、ABI 符号/头/清单/API 索引；应用设置、字体与
  popups 探针。

## 18. 第 53 轮交接（2026-12-21，后端小修）

后端第 45–52 轮之后的四个小修（不改变接口与快照格式）：

| 项 | 做法 |
|---|---|
| 导出重名 | 导出次数排队（`pending_exports`），路径在帧末生成：同秒加 `-2` / `-3`…；捕获回调异步，已排队未落盘的路径用 `export_reserved` 也算占用；导出完成 / 失败进提示 |
| 提示自动消散 | 所有 `view.notice = …` 改为 `show_notice(text, error)`：3 秒后由计时线程 `post` 回主线程清掉，新提示用 generation 作废旧计时 |
| `valid_id` 对齐 | `history_http.cpp` 也拒绝 `.` / `..`（与本地 `history.cpp` 一致） |
| 后台状态复位 | `post_main` 失败（应用快退出）时把 `history_activity` 清回 `idle`，界面不再停在"存盘中 / 历史…" |

验证：`--selftest` PASS（36 行 ok）、`lap_smoke` 30 项 PASS、`probe history` /
`probe popups` 通过；LAP 实测提示 0.4 s 可见 / 3.7 s 后消失；预占同秒文件名后导出
落到带 `-3` 后缀的新文件。新的 smoke 脚本（persistence / font / remote / async /
settings / atspi / lap_events）按用户要求未重复运行。

## 19. 交回后端：仍未补的缺口（2026-12-21，第 53 轮后盘点）

按接手方分三组。验证入口与命令见 [README](../../README.md)。

### A. 后端业务（建议顺序）

| 项 | 现状 | 要做什么 / 验收 |
|---|---|---|
| 命理流月 / 流日下钻 | 后端 `MingLiSource`（第 56 轮）+ 前端下钻界面（第 58 轮，§23）：大运 / 流年 / 流月 / 流日选择与列表 | 余下：流月的点选直跳（目前是 ‹ › 步进）与选中流时（视图数据里没有选中项） |
| 心盘 / 命理写回 | 会话级 `ChartSession` 已接（第 56 轮）；命理 request 随 `last.json`；心盘 overlay 尚未跨进程持久化 | 应用心盘 → 改时间/切盘型再回来已在会话内保留；跨启动心盘 overlay 仍待补（见 §23 备注） |
| 释义补全 | 已补中宫 `gong:5` 与 14 个长生组合别名；玄女说明仍抄自 Qt 项目 | 重写玄女说明；其余 content 键可按前端反馈继续补 |
| 历史服务生产化 | token / TLS / 分页 / 搜索已加（第 56 轮）；前端弹层搜索与分页第 58 轮已画（§23）；仍无多用户隔离、离线队列、冲突合并、增量同步 | 生产部署前的认证/并发/同步 |
| Mini 模式 | 后端契约（第 56 轮）+ 前端界面（第 58 轮，§23）；双击中宫 / 工具栏按钮切换、窗口 1200×680 与还原 | 待真实窗口端到端验证（见 §7） |
| 设置面板的设置项 | 主题、五族字体、请求参数、`export_dir`、`history_url` 已随 `last.json` 恢复（第 55–56 轮）；第 58 轮设置弹层补了导出目录 / 令牌状态的只读展示 | 其余设置项等需求；改 `export_dir` / `history_url` 仍走命令行或 `last.json` 手改 |

> 时间口径：用户决定**不做真太阳时 / 时区换算**；直接用输入的时辰（本地时间）。
> 第 55 轮完成请求参数/偏好跨启动恢复（§20）；第 56 轮完成下列各项的后端 MVP（§21）；本表保留仍待前端/生产化的部分。

### B. 前端自己（下次做）

| 项 | 现状 |
|---|---|
| Mini 模式界面 | 已完成（第 58 轮，§23） |
| 命理流月/流日下钻界面 | 已完成（第 58 轮，§23） |
| 历史弹层搜索 / 分页界面 | 已完成（第 58 轮，§23） |
| 设置面板入口 | 已完成只读展示（第 58 轮，§23） |
| 年 / 月 / 日 / 时 / 分下拉 | 只有 ‹ › 步进器与"此刻" |
| 寄宫第二字编辑 | 已完成（第 59 轮，§24）：`heaven_stem2` / `earth_stem2` 两个字段，10 干 + 空 |
| `Layout::shrink_text` | 未接；最小尺寸仍 1024×680（小窗口诊断已归零） |
| ui 控件 | 只接了 `button` / `chip` |
| headless 布局回归 | 已完成（第 59 轮，§24）：`yinpanqimen_probe golden`（12 个状态 × 3 档尺寸，节点 id 指纹 + 诊断，`tests/golden/layout.json`） |

### C. libliui / 巽为风（等框架）

| 项 | 影响 |
|---|---|
| 自动动画时钟 | 通道值仍由宿主每帧推进 |
| 任意字体家族 / 每 glyph face | 只有 default / alternate 两个角色 |
| 毛玻璃 | 没有 backdrop 模糊 |
| 诊断分级 / 聚合 | 缺少分级与聚合（小窗口已 0 诊断，泛用问题仍在） |



## 20. 第 55 轮交接（2026-12-21，请求参数 / 偏好跨启动恢复）

- 新增 `<state-dir>/last.json`，复用 `ViewSnapshot`（version 1）与快照编解码；
  `save_snapshot_file` / `load_snapshot_file` 原子写。
- 启动时无显式状态参数（`--pan` / `--time` / `--select` / `--ring` / `--theme` /
  `--theme-file` / `--accent` / `--brand` / `--font-*`）才恢复；坏文件或非法字段忽略；
  字体不可用回退默认。
- 正常退出（窗口关闭 / `--quit-after-ms`）写回；`--selftest` / `--screenshot` 不读不写。
- 测试：`scripts/last_state_smoke.py`；`lap_smoke` / `atspi_smoke` / `lap_events` 改用
  临时 `--state-dir` 隔离。
- 边界：只在正常退出保存；崩溃不保存；无多实例锁；无跨设备同步。


## 21. 第 56 轮交接（2026-12-21，后端 1~6 项 MVP）

- 命理：`MingLiSource` / `QimenMingLiSource`；probe `mingli`。
- 心盘写回：`ChartSession` 会话缓存；命理 request 随 last.json；probe `xinpan`。
- 释义：libqimen 补中宫与 14 个长生组合别名。
- 历史服务：token/TLS/分页/搜索；客户端 Bearer + 分页；`auth_history_smoke.py`。
- Mini：`mini_mode.hpp` 契约 + `docs/MINI-MODE.md`。
- 设置：`export_dir` / `history_url` 持久化；token 不落盘；详见 §19 更新。
- 边界：前端 UI、跨启动心盘 overlay、玄女文案重写、多用户/离线/冲突合并仍待后续。

## 22. 第 57 轮交接（2026-12-21，快照字段校验补强）

- `last.json` 与历史恢复原来只校验 `ring_mode` / `selected_palace` / `theme_name`；
  手改或损坏的快照里 `rotation` 越界会让 `rotated_chart` 算出负下标。第 57 轮把
  校验抽成 `snapshot_fields_valid()`（`src/main.cpp`）并同时用于两处：
  `rotation` 0..7、`jinkou_difen` -1..11，以及 `request.time` / `mingli_time` 的
  合法日期与时分秒（`std::chrono::year_month_day`）。
- 验证：`--selftest` PASS；把 `last.json` 的 `rotation` 改成 99 后启动，日志是
  `last state ignored: invalid fields`，正常用一个干净状态起来，没有崩溃。
- 其余文档（§19 剩余项、§20 / §21 后端记录）已由后端在第 55–56 轮更新；真太阳时 /
  时区已按用户决定移出缺口（只保留"不做"的口径记录）。

## 23. 第 58 轮交接（2026-12-21，前端：命理下钻 / Mini / 历史搜索分页 / 设置入口）

后端第 55–56 轮给出接口后，第 58 轮把前端 UI 补上（没改后端接口，只扩了
`HistorySource` 一个带查询的 `list_page`）：

| 项 | 做法 | 验证 |
|---|---|---|
| 命理下钻 | `ViewState::mingli_drill`（大运 -1 自动 / 0 小运 / 1..9、流年 / 流月 / 流日 0 = 未选）+ `mingli_drill_view`；`rebuild()` 里调 `QimenMingLiSource`；右栏命理卡片底部加「命理下钻」：4 个 ‹ › 选择行 + 流年（含神煞）/ 流月 / 流日 / 流时列表（选中项 accent 色）。换盘或换出生时间时下钻回到自动 | selftest 诊断矩阵 3 档尺寸（命理下钻）+ LAP 实测 act `ctl.mingli.drill.*` 与滚动截图 |
| Mini 模式 | `ViewState::mini`；`build_scene` 按 `mini_mode_contract()` 隐藏左右栏；工具栏 `ctl.mini`（紧凑布局是减法，但 Mini 且宽 ≥1180 时保留“完整”出口）；双击中宫 `board.palace.5` 切换；进入时窗口缩到 1200×680、退出恢复原尺寸（截图 / 自测不动窗口） | selftest 诊断矩阵（Mini 1440×900 / 1200×680 / 1024×680）+ selftest 脚本点 `ctl.mini` 两次 + LAP 实测 World 里 nav/side 节点消失与回来、窗口像素尺寸 2244×1434 → 1884×1104 → 2244×1434 |
| 历史搜索 / 分页 | `HistoryListQuery { query, limit, offset }` + `HistoryListPage { entries, total }` + `HistorySource::list_page()`（默认按 `list()` 过滤标题并切片；`HttpHistorySource` 走服务端 `?q=&limit=&offset=`）；弹层加搜索框（点击编辑，Enter 提交 / Esc 取消）与分页条（`kHistoryPageSize = 8`）；删除后页码越界自动收拢 | LAP 实测保存 10 条：第 1 页 8 条、第 2 页 2 条、上一页回 8 条；`persistence / remote / auth / async` smoke 重跑通过 |
| 设置入口 | 设置弹层加「导出目录」「令牌」两行只读展示（`--export-dir` / `--history-url` 仍走命令行与 last.json） | `probe popups` 0 诊断 + 截图 |
| 紧凑布局高度阈值 | `compact()` 从"宽 < 1180"扩为"宽 < 1180 或高 < 740"——Mini 默认 1200×680 靠高度走紧凑，否则盘面三行放不下 | 各盘型 × 1440×900 / 1100×720 / 1024×680 / `--sheet` 均 0 诊断 |

测试数字：`--selftest` 47 行 ok（20 项场景诊断：选中宫 0..9 + 术语弹层 + 小窗口 2 档 +
命理下钻 3 档 + Mini 3 档 + 历史弹层搜索分页）；`lap_smoke.py` 36 项 PASS（新增命理下钻
流年改变、Mini 隐藏/还原左右栏）。

还没做的（留给下一轮）：真实双击中宫的最小化验证、Mini 的无障碍文案、历史弹层的日期
范围过滤、心盘 overlay 跨启动持久化（后端）、玄女说明重写（后端）、年/月/日/时/分下拉、
寄宫第二字编辑、`shrink_text`、headless golden JSON。

## 24. 第 59 轮交接（2026-12-21，前端：寄宫第二字、下钻点选、双击中宫验证、golden）

| 项 | 做法 | 验证 |
|---|---|---|
| 寄宫第二字 | 心盘草稿加载时把 `data.heaven_stem` / `earth_stem` 的两字干拆成第一 / 第二字；编辑器 5 字段 → 7 字段（`heaven_stem2` / `earth_stem2`，显示"天盘次干 / 地盘次干"）；`edit_xinpan` 对 stem2 走「10 干 + 空」循环，写回仍由 `apply_xinpan_cell` 拼 `heaven_text()` | selftest 点 `ctl.xinpan.heaven_stem2.next` 后期望草稿第二字非空；golden 的 `state.xinpan` 含 7 字段且 0 诊断 |
| 命理下钻点选直跳 | 大运 / 流年 / 流月 / 流日列表的格子变成可点节点：`ctl.mingli.drill.pick.<dayun\|year\|month\|day>.<value>`；另加"大运"列表（小运 + 各步）。流日按节气跨月时同一日号会出现两次 → 只给第一次出现的那格跳转 id（`std::set<int> seen_days`），避免 `duplicate node id` | `lap_smoke`：点流月 6 月 → 流日列表出现；点流日 15 日 → 值变；selftest 诊断矩阵 3 档仍 0 |
| 双击中宫 | 无障碍描述：`board.palace.5` 的 World description 加「单击选中，双击切换 Mini」；`input.inject` 的 `double_click` 字段走与真实输入同一条 `inject_pointer` 路径 | `lap_smoke`：注入 `double_click` 到中宫 → nav/side 节点消失；再双击 → 回来（共 4 项） |
| headless golden | `yinpanqimen_probe golden [--write] [PATH]`：6 盘型 + 6 个状态（Mini / 术语弹层 / 历史搜索分页 / 设置 / 提示 / 心盘编辑器）× 3 档尺寸，输出每个状态的**节点数、节点 id 指纹（FNV-1a）、诊断清单**；默认比 `tests/golden/layout.json`，`--write` 更新。探针主题补上 `brand` 自定义色（与 app 一致），否则选中框的 `fx.sel` 会报 custom token 缺失 | `golden` 通过（12 case × 3 尺寸、0 诊断）；`probe popups` 0 诊断；六盘型 × 3 档尺寸 app 诊断 0 |

测试数字：`--selftest` 48 行 ok（20 项场景诊断）；`lap_smoke.py` 44 项 PASS。

还没做的（下一轮）：年 / 月 / 日 / 时 / 分下拉、`Layout::shrink_text`、更多 ui 控件、
历史日期范围过滤（需要服务端 `from/to`）、流时选中（`MingLiHourView` 没有选中项）、
心盘 overlay 跨启动持久化（后端）、玄女说明重写（后端）。
