# AGENTS 逐轮小节 · 第 44–59 轮（归档）

> 原 `AGENTS.md` 的逐轮小节（第 44 轮至第 59 轮，2026-12-21），已全部完成；当前
> 项目记忆看 [../../AGENTS.md](../../AGENTS.md)，逐轮交接看
> [HANDOVER-ROUNDS-44-59.md](HANDOVER-ROUNDS-44-59.md)。编号与原文不变
> （原文件里第 57–59 轮的小节也一并归档在下面）。

## 第 44 轮（因能力补齐而解锁的项）

- 小窗口字号：紧凑布局两字干 `Style::text_scale = 0.9`；缩略图 `Fill + aspect = 1`；
  1100×720 / 1024×680 诊断归零（selftest 诊断矩阵也覆盖这两档）。
- 胶囊悬停：`Style::fill_mix` + `amount_channel`（hug 宽度下也能过渡）。
- 盘型切换交叉淡化：旧盘（旋转后的显示盘）建一份 `board.prev.*` 副本，全树
  `hit_transparent`、id 前缀不参与命中与 World 投影，上层 `opacity_channel = "board.crossfade"`
  从 1 降到 0（约 250 ms）；截图 / 自测模式不触发。
- 工具栏四个功能按钮统一为 `Kind::ui` chip（主题 / 存盘 / 导出 / 历史）。
- LAP：`time.control` 驱动应用动画时钟（LAP 开启后用 World 时间 + 偏移保持连续；
  暂停时靠宿主 step 要帧）；`atspi_application_name` 交给 host 自动投影（无总线降级）；
  `src/agency_frame_snapshot.hpp` 回填 `frame_generation`。
- 仍做不了的：弹层毛玻璃（无 backdrop 模糊）、自动动画时钟、任意字体家族。

## 第 45 轮（节点级缩放与文档同步）

- B-735 与采用记录见 [`docs/history/LIBLIUI-2026-12-21-NODE-SCALE.md`](LIBLIUI-2026-12-21-NODE-SCALE.md)。
- libliui B-735 `Style::scale` / `scale_channel`；绘制围绕 box 中心缩放，布局/
  命中/World 不变，无效值报 `scale_invalid` 并回退 1。
- 应用的 chip / 工具按钮 / 窗口按钮通过 `scale.press` 通道做 0.975 按压缩放。
- 修正第 44 轮文档残留（README 阶段与旧计数、frame_generation 描述、DEVLOG
  规模数字、HANDOVER 归档篇数）。

## 第 46 轮（LAP host-only 与事件订阅验证）

- `AgencyRuntime::sync` 把顶部信息（公历 / 农历 / 节气 / 局数 / 月将 / 旬首 /
  值符 / 值使 / 马星 / 空亡）与四柱投影成 host-only label，名称包含值；
  Agent snapshot / act / event 过滤，AT-SPI 可见。
- `scripts/atspi_smoke.py` 用 GI Atspi 验证这些 label；`scripts/lap_events.py`
  验证 host-only 不进入 snapshot，且 `observe.subscribe` 收到 `node.changed`。
- 验证：AT-SPI smoke、LAP event smoke、selftest 36 行、lap_smoke 30 项通过。

## 第 47 轮（本地存盘 / 历史 / 导出）

- `HistoryStore`（`src/history.hpp` / `.cpp`）把 `ViewState::request` 全字段、
  `jinkou_difen`、rotation、ring_mode、显示开关、选中宫、side_scroll、主题名与
  `theme_text` 存成 version 1 JSON；`--state-dir` 控制目录。
- `ctl.action.save` 写快照；`ctl.action.history` 打开历史弹层（恢复 / 删除）；
  `ctl.action.export` 用 `Window::capture_next` 写 PNG；恢复时主题按 `theme_text`
  重建，不依赖原主题文件路径。
- 新增 `scripts/persistence_smoke.py`：保存两条 → 恢复刻盘 → 删除时盘 → 导出。

## 第 48 轮（HistorySource 与导出目录）

- `HistorySource` 抽象 save/list/load/remove；`HistoryStore` 实现它，主程序通过
  接口引用调用，为服务端后端留接缝。
- 新增 `--export-dir PATH`；默认 `<state-dir>/exports`；persistence smoke 使用自定义
  导出目录验证。

## 第 49 轮（运行时字体切换）

- libliui B-736：`Application::set_fonts` 在运行中挂起 FontSpec，下一帧在
  `WaylandState::reconfigure_fonts` 中原位重建 Fonts、清 Shaper 缓存、重置 Atlas；
  `xun::Engine::set_fonts` 重建测量上下文；旧 `LayoutCache` 必须丢弃。
- 应用快照增加五族 `font_*`；恢复时调用 live `set_fonts`，旧 version 1 文件缺字段
  按默认字体。`scripts/font_history_smoke.py` 跨进程保存 / 恢复验证。
- 验证：libliui `core.cpp_application`、`core.text_layout`、`core.xun*`、`core.abi_*`、
  `core.llm_api_index`；应用 font smoke、selftest、lap smoke。

## 第 56 轮（后端 1~6 项 MVP）

- 新增 `MingLiSource`（命理下钻数据接口）、`ChartSession`（心盘写回缓存）；
  libqimen 补中宫释义 + 14 个长生别名。
- 历史服务加 token / TLS / 分页 / 搜索；客户端支持 Bearer 与分页；
  新增 `auth_history_smoke.py`。
- 新增 `mini_mode.hpp` 契约与 `docs/MINI-MODE.md`；设置项持久化
  `export_dir` / `history_url`（token 不持久化，环境变量可用）。
- probe 增加 `mingli` / `xinpan`；前端 UI 不在本轮。

## 第 55 轮（请求参数 / 偏好跨启动恢复）

- 新增 `<state-dir>/last.json`，复用 `ViewSnapshot`；启动时仅在无显式状态参数时读取，
  退出时写入；`--selftest` / `--screenshot` 跳过读写。
- 恢复排盘请求、金口诀地分、rotation、ring_mode、显示开关、选中宫、side_scroll、
  主题名 / theme_text、五族字体；坏文件/非法字段忽略，字体不可用回退默认。
- 新增 `scripts/last_state_smoke.py` 并给 lap/atspi/events smoke 加临时状态目录。

## 第 52 轮（公共字体枚举 API）

- libliui B-737：`libliui_core_list_system_fonts` 回调式枚举 + `core::list_system_fonts`
  C++ 包装；返回 family/path/index 与 CJK/MONO/SERIF flags。
- 应用删除 `popen("fc-list ...")`，设置面板直接使用公共 API；中文字体列表按
  `family.cjk` 过滤。
- 验证：libliui `core.text_layout` 字体枚举断言、ABI/API 索引；应用设置/字体冒烟。

## 第 51 轮（HTTP 异步化与设置面板）

- HTTP 历史 `list/save/load/remove` 放进单个 `std::jthread`，结果通过
  `Application::post` 回主线程；`history_activity` 驱动工具栏与弹层状态，
  失败显示重试按钮与 notice；每次请求带 generation。
- 新增设置弹层 `ctl.action.settings`：主题循环、五族字体系统列表选择（初版用
  `fc-list`，第 52 轮改由 libliui 公共枚举 API 提供）、恢复默认字体、历史后端显示；
  字体立即走 live `set_fonts` 并记录进快照。
- `FontSelection` 移入 `ViewState::fonts`；`view.theme_name` 同步主题选择。
- 新增 `async_history_smoke.py`、`settings_smoke.py` 与 `probe popups`。

## 第 50 轮（HTTP + SQLite 服务端历史）

- `HttpHistorySource`（libcurl）实现 `HistorySource`；`--history-url URL` 切换后端；
  不传时仍用本地 JSON。
- `scripts/history_server.py`：`GET/POST /v1/history`、`GET/DELETE /v1/history/<id>`；
  服务端权威、条目不可变、保存新建、删除硬删；客户端写穿，列表刷新可见。
- `scripts/remote_history_smoke.py` 覆盖保存两条 → 恢复 → 删除 → 服务端核对。
- 边界（第 51 轮起异步）：第 50 轮时 UI 线程同步请求；无认证 / TLS / 离线队列 / 冲突合并。

## 第 53 轮（后端小修）

- 导出：`pending_exports` 排队，路径在帧末 `export_path()` 生成；同秒重名加 `-2/-3…`，
  已排队未落盘的路径用 `export_reserved` 占位（捕获回调异步，只查文件存在不够）；
  导出结果走 `pending_notice` 显示。
- 提示：统一 `show_notice(text, error)`，3 秒后计时线程 `post` 回主线程清除，新提示用
  `notice_generation` 作废旧计时。
- `history_http.cpp` 的 `valid_id` 也拒 `.` / `..`；`post_main` 失败复位
  `history_activity`。
- 验证：selftest / lap_smoke / probe history / probe popups；LAP 实测提示 3 s 消失、
  预占同秒文件名后导出得 `-3` 后缀。

## 第 57 轮（快照字段校验）

- `last.json` 与历史恢复共用 `snapshot_fields_valid()`（`src/main.cpp`）：
  `ring_mode` 0..5、`selected_palace` 0..9、`rotation` 0..7、`jinkou_difen` -1..11、
  主题名三选一、`request.time` / `mingli_time` 合法日期与时分秒。
- 起因：越界 `rotation` 会让 `rotated_chart` 的 `(dst - rotation + 8) % 8` 为负、
  下标越界；坏快照现在启动时 `last state ignored: invalid fields`。
- 时间口径：不做真太阳时 / 时区（用户已否决，按输入时辰）。

## 第 58 轮（前端补 UI：命理下钻 / Mini / 历史搜索分页 / 设置入口）

- 命理下钻：`ViewState::mingli_drill` + `mingli_drill_view`；右栏命理卡片用
  `push_mingli_drill()`（`ctl.mingli.drill.<dayun|year|month|day>.(prev|next)`）。
  换盘 / 换出生时间重置为自动；流时视图没有选中项。
- Mini：`ViewState::mini` + `mini_mode.hpp` 契约；`panel.nav` / `panel.side` 按
  `mini_mode_contract` 隐藏；工具栏 `ctl.mini`（紧凑是减法，Mini 且宽 ≥1180 才留
  "完整"）；双击中宫 `board.palace.5` 切换；进入缩到 1200×680、退出恢复（截图 /
  自测不动窗口）。
- 紧凑布局阈值：`compact()` = 宽 < 1180 **或 高 < 740**（Mini 的 1200×680 靠高度走
  紧凑，否则盘面三行溢出 31 vs 54）。
- 历史：`HistoryListQuery/HistoryListPage/list_page`（本地默认按 list() 过滤 + 切片，
  HTTP 走 `?q=&limit=&offset=`）；弹层 `ctl.history.search`（点编辑，Enter/Esc）+
  `ctl.history.page.prev/.next`，每页 8；页码越界自动收拢。
- 设置弹层只读展示导出目录 / 令牌状态。
- 验证：selftest 47 行（20 项诊断）、lap_smoke 36 项、persistence/remote/auth/async/
  settings smoke 通过。

## 第 59 轮（寄宫第二字 / 下钻点选 / 双击验证 / golden）

- 寄宫第二字：`XinPanCell::heaven_stem2` / `earth_stem2`；草稿加载时把
  `data.*_stem` 拆两字；编辑器 7 字段；`edit_xinpan` 对 stem2 走「10 干 + 空」。
- 命理下钻点选：`ctl.mingli.drill.pick.<dayun|year|month|day>.<value>`；流日跨月
  重复日号只给第一次出现加 id（否则 duplicate node id）。
- Mini：`board.palace.5` description 带双击提示；LAP 注入 double_click 验证切换。
- golden：`yinpanqimen_probe golden [--write] [PATH]`（12 状态 × 3 档尺寸，节点数 +
  id 指纹 + 诊断，`tests/golden/layout.json`）；探针主题要补 `brand` 自定义色。
- 验证：selftest 48 行（20 项诊断）、lap_smoke 44 项、probe golden/popups 通过。
