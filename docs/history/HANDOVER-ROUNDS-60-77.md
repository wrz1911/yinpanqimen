# HANDOVER 逐轮记录（第 60–77 轮）

> 归档自 `docs/HANDOVER.md` 的原 §9–§23（第 60–77 轮）。当前状态看
> [../HANDOVER.md](../HANDOVER.md) 与 [../BACKEND-HANDOFF.md](../BACKEND-HANDOFF.md)。

## 9. 第 60 轮交接（2026-12-21，交回后端）

> 第 61 轮已完成下面第 2/3 项（心盘 overlay 跨启动、命理完整日期/流时选中），
> 详见 §10。

第 44–59 轮（含后端第 45–56 轮的 MVP 与前端第 58–59 轮的 UI）的逐轮记录已归档到
[history/HANDOVER-ROUNDS-44-59.md(HANDOVER-ROUNDS-44-59.md)，AGENTS 的逐轮
小节在 [history/AGENTS-ROUNDS-44-59.md(AGENTS-ROUNDS-44-59.md)，已经实现的
Mini 契约在 [history/MINI-MODE.md(MINI-MODE.md)。这一轮只做归档与交接，没有
代码改动。

当前状态（第 59 轮，`ed1b6f6`）：

- `--selftest` 48 行 ok（20 项场景诊断）；`scripts/lap_smoke.py` 44 项 PASS；
  `persistence / font_history / remote_history / auth_history / async_history /
  settings / last_state / atspi / lap_events` 冒烟通过。
- `yinpanqimen_probe`：`mingli / xinpan / history / popups / golden` 通过
  （golden 12 个状态 × 3 档尺寸、0 诊断）；六盘型 × 1440×900 / 1100×720 /
  1024×680 / `--sheet` 诊断 0。
- 没有改任何接口；`ChartSource` / `TermSource` / `IntentSink` 与第 44 轮一致。

### 交给后端（按建议顺序；细节与验收见 §4、§6）

| # | 项 | 现在 | 要做什么 |
|---|---|---|---|
| 1 | 历史服务生产化 | 本地 `HistoryStore` + HTTP + SQLite 参考服务；元数据、分页、搜索、日期、增量、唯一签名、tombstone、outbox、离线缓存、写锁已接；TLS 自签 smoke 通过 | 仍缺真正多端字段级合并 / 多写者读一致性（多用户隔离不做——单人应用） |
| 2 | 心盘 overlay 跨启动 | 会话级 `ChartSession`；命理 request 随 `last.json` | 已应用的心盘写进 `last.json`（或后端会话），跨启动恢复 |
| 3 | 命理数据补全 | `MingLiSource` 已给大运 / 流年 / 流月 / 流日 / 流时；前端下钻已画 | `MingLiHourView` 加选中项；流日按完整日期（y/m/d）而非只日号 |
| 4 | 释义补全 | 中宫 `gong:5` 与 14 个长生别名已补 | 重写玄女说明；其余 content 键按前端反馈补 |
| 5 | Mini 模式 | 后端契约 + 前端界面都已就位；LAP 注入 double_click 已验证切换；用户 2026-12-21 真实合成器手测通过 | （手测项关闭）可选：右键菜单 / 命令入口 |
| 6 | 时间口径 | — | 已否决真太阳时 / 时区，按时辰；不要再排进待办 |

### 前端剩余（下一轮，不是后端任务）

`Layout::shrink_text`；更多 `Kind::ui` 控件；Mini 的右键菜单 / 命令入口（可选）。
（时间下拉 / 历史日期 UI 已在第 65 / 71 轮完成；Mini 真实手测已由用户确认。）

### libliui / 巽为风剩余

任意字体家族 / 每 glyph face；毛玻璃；诊断分级 / 聚合。



## 10. 第 61 轮完成（2026-12-21，后端收口）

- **心盘 overlay 跨启动**：`last.json` 保存当前请求的 `xinpan` 操作序列
  （单宫 cell / 推算全盘 fill），启动取盘后按序重放；`ChartSession` 同步 remember；
  清空时同步删除。新增 `scripts/xinpan_persist_smoke.py`。
- **命理下钻数据**：libqimen 新增 `MingLiSelection` 与
  `MingLiDayView::selected_day_index`、`MingLiHourView::selected_hour`；
  前端流日按完整索引点选，流时点选；旧的“只第一次可点”规避已移除。
- 验证：libqimen 3 项 ctest；app selftest、lap_smoke、last_state_smoke、
  xinpan_persist_smoke；probe mingli/xinpan/history/golden。golden 的节点指纹已按
  新增 picking 节点更新。
- 边界：心盘 overlay 目前只保存当前请求的一份记录；推算全盘的跨启动重放只在
  probe 中覆盖 JSON 往返，真实 LAP 手测待补。


## 11. 第 62 轮完成（2026-12-21，Qt 差距 1~4 项接口）

- **TermSource**：新增 geju / shi_shen / na_yin / shen_sha / wu_cheng 键；`TermEntry` 增
  `blocks`（段落/编号/间隔）；`help:jinkou` 资源；宫位详情加格局行与 `geju:` 点击。
- **历史服务**：`HistoryEntry` 增 note/favorite/pan_type；`ViewSnapshot` 增 note/favorite；
  `HistoryListQuery` 增 pan_type；新增 `update_meta` / `clear` / `export_json` /
  `import_json` / `save_unique` / `trim`；`archive_json` / `parse_archive`；
  本地与 HTTP 均接，HTTP 参考服务增元数据列、`pan_type` 过滤、`PATCH`、集合 `DELETE`。
- **心盘 / 金口诀**：新增 `XinPanSource`（`kun2_options` / `fill`）；金口诀按 Qt 口径
  改成时盘 + 心盘（刻盘不再附带）；金口诀卡片补四柱、旺衰、干支、神煞、换将口径与
  `help:jinkou`；新增稳定 id `ctl.jinkou.jiang` / `ctl.jinkou.help`。
- **命理展示**：命理卡补四柱神煞、司令、胎/命/身宫纳音；四柱详情已含神煞。
- **验证**：libqimen 无改动；app selftest（48 行）、lap_smoke、last_state_smoke、
  persistence_smoke、remote_history_smoke、auth_history_smoke、xinpan_persist_smoke；
  probe terms/history/xinpan/mingli/golden。golden 12 状态 × 3 尺寸更新（刻盘少金口诀、
  时盘多金口诀与命理字段）。
- 边界：历史元数据/存档/Dedupe **接口**已给，前端 UI 未画；TermEntry.blocks 暂未渲染；
  金口诀换将切换已通过 LAP 手点验证，帮助弹层仅验证出现。

## 12. 第 64 轮交接（2026-12-21，前端：Qt 差距 A1–A9 + A11 收口）

第 63 轮扫描（[QT-PARITY-AUDIT.md](QT-PARITY-AUDIT.md) §7）推荐的 A1–A9 + A11 已全部在前端
落地，接口沿用第 56 / 62 轮已留好的（`TermSource`、`HistorySource`、`XinPanSource`）：

- **历史弹层**：存盘先弹对话框（标题 / 备注；`save_unique` 同签名去重 + 50 条 trim）；
  行内 ★ 收藏、备注编辑、按盘型筛选、清空（范围跟筛选、二次确认）、历史 JSON 导出/导入
  （`<导出目录>/qimen-history.json`）。
- **存档**：设置弹层导出 / 导入当前盘 `.qimen`（`<导出目录>/chart.qimen`）；PNG 导出
  （`ctl.action.export`）保持不变。
- **宫位完整详解**：`DetailPopup` 六页签（宫位 / 八神 / 九星 / 八门 / 干支 / 格局；后几页带
  武称），右键宫位或「宫位详解 / 格局详解」打开；`TermEntry.blocks` 编号块排版在术语
  弹层与详解共用（libliui 无字重，粗体用强调色近似）。
- **坤 2 取局**：心盘坤 2 卡片显示 `XinPanSource::kun2_options` 的两个选项，点选填地盘干 /
  次干。
- **编辑态**：`text_focus` / `text_buffer` 统一姓名、历史搜索、存盘对话框与备注编辑。
- **验证**：`--selftest` 50 行 ok（22 项场景诊断）、`lap_smoke` 44 项、7 个历史相关 smoke
  （已按存盘对话框流程适配）、`probe golden` 13 cases × 3 档尺寸 0 诊断、`popups`；LAP
  手测存盘/收藏/备注/筛选/清空/导出导入/存档/详解/右键/坤 2。
- **仍未做**：A10 命理术语点击，A12 年/月/日/时/分下拉、A13 快捷键、A14 关于/路径、A15
  窗口尺寸、A16 流月节气；B 组视觉差异待用户取舍；C1 单实例、C2 历史服务生产化、C3 玄女
  文案归后端。

## 13. 第 65 轮交接（2026-12-21，B 组按用户决定收口）

用户 2026-12-21 对 B 组 6 项给出决定，均已落地：

- **B1 左栏盘型图标**：6 个 20 单位网格线稿图标（时盘钟表、刻盘沙漏、心盘窗格、
  山向山形、穿壬两条线 + 圈、命理人像），用 Canvas 基本图元（旋转细矩形 / 圆环 /
  弧）在 `leaves.cpp` 画（`ypq.icon.*`）；选中色走 text 通道插值（不能用 fill，
  否则引擎会先铺方块）；紧凑左栏也显示 12px 图标。
- **B2 右栏页签 + 卡片折叠**：`side_tabs_for(pan)` / `default_side_tab(pan)`；
  页签 `ctl.side.tab.<detail|rotation|sub|jinkou|mingli>`；默认页：时/刻/心/穿壬 →
  详情，山向 → 向角度选局，命理 → 命理；命理页签顺序（命理 / 移星换斗 / 详情）与
  Qt 一致；`push_side_card` 把卡片标题改成「▼/▶ + 标题」并折叠内容（`ctl.side.collapse.
  <side.*>`），折叠卡片默认无。切换盘型清空页签 / 折叠 / 滚动；切换页签重置滚动。
- **B4 盘面配色按 Qt 口径**：主题里加命名自定义色 `sihai.{xing,mu,xingmu,po,kong,ma}`
  （light/dark 两套，值取 Qt）；天/地盘干逐字按四害着色（无四害用正文色）、八门
  门迫用 `sihai.po`、空亡圈 `sihai.kong`、驿马 `sihai.ma`；人八神水色、地八神土色、
  四维字与玄女外圈金色（metal 近似 Qt gold）、穿壬外圈 accent；天门地户外圈只给
  月将末字（地支）按五行着色、建除保持弱色；图例改成「四害 + Qt 图例说明」。五行
  色只留在信息条/四柱/外圈地支与三宫通气。
- **B5 顶部时间下拉**（同时完成 A12）：年/月/日/时/分改为「值 + ▾」chip
  （`ctl.field.<name>.pick`），点开居中选项面板（`time.picker` + `ctl.time.option.
  <n>`，网格 4 列滚动，年 1900–2100）；改年/月后自动 clamp 日；Esc / 遮罩 / 关闭
  关面板；「此刻」与自选局 ‹ › 保留。`palette::interactive_id` 为 `ctl.field.*.pick`
  放行。
- **B3 命理列式表格**：交后端（见 §4 第 6 条）。
- **B6 主题选项**：保留我们的浅色 / 深色 / contrast + 自定义色，不跟 Qt 三选。
- **附带修复**：长 LAP 会话（命理下钻后 capture + win.close）退出卡住——根因是
  `agency_pump` 每 16 ms 投递 `agency_tick`，主循环 `on_wakeup` 里 `process_posts`
  一直排不空，永远轮不到 quit 检查。修法：`std::atomic<bool> stopping`，所有退出
  路径（窗口关闭 / 合成器关闭 / 截图回调 / `--quit-after-ms` / 自测退出）先
  `stopping.store(true)` 停泵再 `stop()`。已用 `lap_smoke` 全部通过验证。
- **验证**：`--selftest` 56 行 ok（26 项场景诊断：新增 时间下拉 / 右栏页签 ×2 /
  折叠卡片）；`lap_smoke` 52 项 PASS（新增页签切换、折叠展开、移星换斗页断言）；
  `probe golden` 17 cases × 3 档尺寸 0 诊断（新增 state.side_rotation /
  state.side_jinkou / state.side_collapsed / state.time_picker）；`probe popups`
  通过；persistence / settings / last_state / xinpan_persist / font / remote / auth /
  async / atspi / lap_events 全部通过。
- **仍未做**：A10 命理术语点击、A13 快捷键、A14 关于/路径、A15 窗口尺寸恢复、A16
  流月节气；C1 单实例、C2 历史服务生产化、C3 玄女文案。

## 14. 第 66 轮交接（2026-12-21，A 组前端剩余项收口）

第 63 轮扫描的 A 组前端可做项全部完成（A1–A11 前批、A12 随 B5、本批 A10/A13/A14/A15/
A16）：

- **A10**：命理四柱的十神 / 纳音与胎元/命宫/身宫纳音、各柱神煞改成 chip，点开
  `shi_shen:` / `na_yin:` / `shen_sha:` 术语弹层。
- **A13**：←/↑ 上一时辰、→/↓ 下一时辰（刻盘一刻 10 分钟，命理改出生时间）；Ctrl+S
  存盘（开存盘对话框）；Ctrl+H 历史；Esc 退出 Mini 或关最上层弹层。编辑框 / 时间下拉
  优先；弹层打开时不步进时间。
- **A14**：设置里显示配置文件（`last.json`）与历史文件路径；「关于」弹层（应用 / 界面 /
  数据来源 / 路径 / 说明，弹层叠在设置上，Esc 先关关于）。
- **A15**：窗口尺寸走前端自有 `<state-dir>/window.json`（正常尺寸，非最大化 / Mini /
  自测 / 截图 / `--size` 显式时不覆盖），不改 ViewSnapshot、不影响历史去重。
- **A16**：命理流月列表补节气名 + 日期（列数 3→2）。
- **根因修复（重要）**：agency 泵每 16 ms 无条件 `post(agency_tick)`，tick 慢于 16ms 时
  libliui Loop 的 `process_posts` 排不空 → 主循环被饿死（帧、窗口 resize / 状态事件都没
  了）：现象是术语淡出不收、Mini 还原不动、最大化不动、退出卡住（上一轮 `stopping` 只是
  退出兜底）。现在泵里用 `agency_tick_pending` 保证同一时刻最多挂一个 tick，主循环空转
  消除；`lap_smoke` 64 项全过。
- **验证**：`--selftest` 72 行 ok（27 项场景诊断）；`lap_smoke` 64 项 PASS（新增 命理十神
  术语、设置/关于 共 12 项）；`probe golden` 18 cases × 3 档 0 诊断（新增 state.about）；
  `probe popups`；persistence / settings / last_state / xinpan_persist / font / remote /
  auth / async / atspi / lap_events 全过；LAP 手测窗口尺寸 `window.json`（1200x700）恢复
  与退出回写。
- **仍未做**：C1 单实例 / 桌面激活、C2 历史服务生产化、C3 玄女文案；B3 列式表格等后端
  `MingLiTable`；D 组 libliui 4 项（自动动画时钟 / 任意字体族 / 毛玻璃 / 更多 ui 控件）；
  `Layout::shrink_text` 字号自适应；Mini 右键入口与真实合成器手测。



## 15. 第 68 轮完成（2026-12-21，B3 命理列式表格）

- `libqimen` 新增 `qimen::analysis::MingLiTable` / `MingLiTableColumn` /
  `MingLiTableYear` 与 `build_mingli_table(chart, selection, current_year)`；
  `MingLiSelection` 与 `MingLiViewData` 的选中状态对齐。
- `ChartData::LiuNianItem` 增 `ten_god`；`BaZiLiuNianEntry` 增 `si_shen`，由日干/流年
  天干计算；`chart_data_factory` 填入。
- app `MingLiSource` 新增 `table(chart, query)`；`QimenMingLiSource` 直接调 libqimen。
- probe `mingli` 输出列数 / 流年数 / 选中列年 / 十神覆盖。
- 验证：libqimen 3 项 ctest；app `probe mingli`（table_columns=10、table_years=96、
  ten_god=1）；现有 app 构建通过。
- 前端尚未改成列式表格（按交接约定）；C1/C2/C3 未动。


## 16. 第 69 轮完成（2026-12-21，C1 + C2 日期过滤 + C3 内容对齐）

- **C1 单实例**：`src/instance.{hpp,cpp}`；`state_dir/instance.sock` 首实例监听，
  后续实例发送 `activate` 后退出；主实例在帧回调取走请求并调用
  `window->request_activation()`。`--selftest` / `--screenshot` 不参与单实例。
  新增 `scripts/single_instance_smoke.py`。未转发第二个实例的命令行参数。
- **C2 日期过滤**：`HistoryListQuery.from/to`（含首尾日期，YYYY-MM-DD）；
  `HistorySource::list_page` 本地过滤；HTTP `GET /v1/history?from=&to=`；服务端
  `substr(saved_at,1,10)` 比较；`auth_history_smoke` 覆盖空范围。离线队列 / 冲突合并 /
  增量和本地并发容错仍未做。
- **C3 内容**：`assets/help/xuannv.txt` 与 Qt 版仅来源注释差异；`jinkou.txt` 第 62 轮
  已复制；`TermSource::help:` 两键均可读。按用户决定以 Qt 原文为准，不再标记为待重写。
- 验证：app 构建、selftest、single_instance_smoke、auth_history_smoke、probe mingli/
  history/xinpan/golden；libqimen 3 项 ctest。


## 17. 第 70 轮完成（2026-12-21，C2 历史生产化增量）

- `HistoryEntry` / `ViewSnapshot` 增 `updated_at`；`HistoryListQuery` 增 `since`；
  本地与 HTTP 服务端按 `updated_at > since` 过滤（HTTP `?since=`，SQLite
  `updated_at` 列）；`history_server.py` 自动迁移旧表。
- HTTP `POST /v1/history?unique=1` 携带签名：服务端事务内删除同签名旧行、合并
  favorite（OR）与空 note 回退，再插入；客户端 `save_unique` 改走该端点。
- `HttpHistorySource` 增加持久化 outbox（`state-dir/history-outbox.json`）：传输失败
  的 save / save_unique / update_meta / remove / clear 入队；下一次 list/load/写操作
  先 flush。`scripts/offline_outbox_smoke.py` 覆盖停服保存 → 重启 → 打开历史重放。
- 本地 `HistoryStore` 写路径（save / update_meta / remove）加 `flock` 文件锁；原子
  rename 保持；损坏 JSON 继续跳过。
- 验证：libqimen ctest；app 构建；selftest；offline_outbox_smoke / auth_history_smoke /
  async_history_smoke / remote_history_smoke / persistence_smoke / last_state_smoke /
  single_instance_smoke；probe history / mingli / golden。
- 未做：删除 tombstone 与真正增量合并、outbox 后台定时重试与读取离线回退、第二实例
  参数转发、TLS 证书自动握手测试；多用户不做。

## 18. 第 71 轮完成（2026-12-21，前端接后端第 68–70 轮更新）

后端第 68–70 轮（libqimen 列式表、C1 单实例、C2 日期/增量/唯一签名/outbox/锁、C3 文案）
落地后，前端把两件该接的接上：

- **B3 命理列式表格**：`ViewState.mingli_table`（`MingLiSource::table`，随 `mingli_drill`
  查询一起在 rebuild 里算）；`push_mingli_table` 在命理页签渲染「大运 · 流年」：
  列 = 小运 + 各步大运（列宽 86px、含起始年 / 干支 / 十神 / 年龄范围 + 列内流年
  年 / 干支 / 年龄 / 十神 / 神煞），横向滚动（`Kind::scroll` horizontal，
  `view.mingli_table_scroll` 由滚轮在表上驱动，换盘 / 切盘型 / 恢复快照归零）；
  点大运列 `ctl.mingli.drill.pick.dayun.<n>`、点流年 `ctl.mingli.drill.pick.year.<列>.<年>`
  （同一流年可能同时落在小运与大运列，id 带列号，pick 解析同时定位大运列）；
  旧的大运 / 流年网格与神煞文本行被列式表替换；下钻步进器与流月 / 流日 / 流时保留。
- **C2 历史日期范围 UI**：历史弹层增 `history.date.row`，`ctl.history.date.from` /
  `ctl.history.date.to` 点后进入文本编辑（统一 `text_focus` 机制，Enter 提交 / Esc 取消，
  校验 YYYY-MM-DD，失败提示且不改原值）；`ctl.history.date.clear` 清除；
  `HistoryListQuery.from/to` 随查询发（本地 + HTTP）；重开/关闭历史弹层与 apply_snapshot
  清空日期。
- **C1 单实例**：后端 `instance.{hpp,cpp}` 已接进 main（首实例监听
  `state_dir/instance.sock`，第二实例发 activate 后退出，主实例 `request_activation()`），
  前端无需改动；`scripts/single_instance_smoke.py` 通过。
- **C3 文案**：后端确认 `assets/help/xuannv.txt` / `jinkou.txt` 与 Qt 一致并接 `help:`；
  前端无需改动。
- **验证**：`--selftest` 78 行 ok（27 项场景诊断，新增 日期编辑 6 条与列式表节点检查）；
  `lap_smoke` 77 项 PASS（新增列式表节点、日期过滤编辑 / 提交 / 清除共 13 项）；
  `probe golden` 18 cases × 3 档 0 诊断；`probe popups/mingli/terms/history/xinpan` 通过；
  persistence / settings / last_state / xinpan_persist / font_history / remote_history /
  auth_history / async_history / offline_outbox / single_instance / atspi / lap_events
  全过。
- **仍未做**：C2 删除 tombstone / outbox 后台重试 / 读取离线回退 / TLS 自动握手测试；
  C1 第二实例参数转发与真实合成器手测；D 组 libliui 4 项；`Layout::shrink_text`；
  Mini 右键入口（真实合成器手测已由用户确认通过）。

## 19. 第 72 轮：修盘面发灰 + Mini 手测确认（2026-12-21）

- **盘面整体发灰（实测复现）**：真实启动（动画模式）下，`board.fade` 等节点带
  `opacity_channel`，场景不重建、只更新 `scene.animations` 通道值；但帧内 solve 复用了
  长期 `xun::LayoutCache`，而缓存键只含 Style 的**静态**字段与通道名、不含通道**值**，
  于是 solve 返回第一次算到的 `ResolvedStyle`（`board.fade` 卡在 opacity≈0.885）→
  盘面一直蒙着 surface 色。修法：帧内与 `refresh_world` 的 `engine->solve` 不再传
  `layout_cache`（实测 solve 1.02 ms vs 1.0 ms，可接受）；通道动画（淡入、hover/press
  填色、弹层淡出、交叉淡化）随之恢复正常。`--screenshot` / 自测原本没走动画路径所以
  看不出来。libliui 侧缺口见 FRAMEWORK-NOTES（缓存键与动画通道）。
- **Mini 真实合成器手测**：用户 2026-12-21 在真实合成器上测过双击中宫 / 切换 / 还原，
  没有问题 → 该手测项从待办与「没验证过的」移除；README / 其它文档里的 Mini 手测措辞
  同步更新（只剩可选的右键菜单 / 命令入口）。
- **验证**：selftest 78 行 ok（27 诊断）；lap_smoke 77 项 PASS；probe golden 18 cases
  × 3 档 0 诊断；popups / mingli / history / xinpan 通过；12 个 smoke 全过；真实启动
  LAP 截图盘面像素 min L=21（修复前 104、整块发灰），`--stats` 无缓存帧耗时约 1 ms。
- **给 libliui / 巽为风侧的交接**：根因定位、复现步骤、建议修法与验收建议已写进
  [BACKEND-HANDOFF.md](../BACKEND-HANDOFF.md) §3.6（前端当前用 `nullptr` 规避）。



## 20. 第 74 轮完成（2026-12-21，libliui B-740 修复 + 前端恢复缓存）

- 前端反馈：真实启动盘面发灰，根因是 `xun::LayoutCache` 只把动画通道名写入 key，
  Scene 不重建、只推进 `scene.animations` 时命中旧 `ResolvedStyle`。
- libliui 侧（`1e21018`，B-740）：`cache_key` 现在纳入节点 / 状态样式 / role recipe
  引用的 `opacity_channel`、`scale_channel`、`*_mix.amount_channel`、
  `Layout::scroll_*_channel` 当前值，并标记 `env.animations` 存在性；新增 `core.xun`
  回归（同 Scene 同 cache 只改通道值）。
- 前端侧：`src/main.cpp` 两处 `engine->solve` 恢复传 `&layout_cache`；缓存声明补
  B-740 注释。libliui 全量 160 项测试通过；app selftest / lap_smoke / probe golden
  通过；`--stats` 616 entries / 210 hits；真实启动 LAP 截图盘面 min L≈8。
- libliui 文档：B-740 已记入 DECISIONS / TESTING §324 / IMPLEMENTATION-STATUS；
  FRAMEWORK-NOTES 的 LayoutCache 缺口标记为已修。


## 21. 第 75 轮完成（2026-12-21，C2 剩余 + libliui B-741 自动时钟 + 验证）

- **C2 删除 tombstone**：`history_server.py` 新增 `deleted_history`，单删 / 按盘型清空 /
  unique 替换与 trim 都写 tombstone；`GET /v1/history?since=` 响应增加 `removed`；
  `HistoryListPage` 增加 `removed`。
- **outbox 后台重试**：`HttpHistorySource` 增加 5s 周期的 `std::jthread`；每次看到磁盘
  outbox 就尝试 flush；后台与前台操作由递归互斥串行化。`offline_outbox_smoke` 改为
  重启服务后不触发历史请求，等后台自己 flush。
- **离线读缓存**：成功 list / list_page / load / save / meta 操作写入内存缓存；断线时
  list / list_page 用缓存过滤分页，load 用快照缓存；`async_history_smoke` 改为验证
  缓存回退（不再要求 retry 按钮）。写失败仍返回调用方。
- **C1 token**：第二实例转发 `XDG_ACTIVATION_TOKEN`；主实例用该 token 请求激活；
  激活请求现在也在主循环任务里直接处理（最小化时也能收到）。KWin 实测：未最小化
  激活成功；最小化且无桌面 token 时 KWin 不恢复（Wayland 无 unminimize 请求）。
- **libliui B-741**：`Scene::advance_to(now)` / `advance_now()` / `animating()`；
  `Engine::solve_animated(..., now)` / `solve_animated_now`；前端帧内 solve 改用
  `solve_animated`，`scene.advance(dt)` 改为 `scene.advance_to(now)` 并跨 rebuild 保留
  时钟状态。
- **TLS**：`tls_history_smoke.py` 用自签 CA 验证服务端握手、错误 CA 拒绝、应用通过
  `CURL_CA_BUNDLE` 存盘；libcurl 显式设置 `CURLOPT_CAINFO`。
- **ASan/UBSan**：`build-asan` 下 `--selftest`、`probe golden`、`probe history` 通过
  （`ASAN_OPTIONS=detect_leaks=0`；Wayland 会话）。
- **验证**：libliui 全量 160 项 ctest；app selftest / lap / golden；offline_outbox /
  auth_history / async_history / remote_history / persistence / last_state /
  single_instance / tls_history smoke；`probe history/mingli`。


## 22. 第 76 轮完成（2026-12-21，B4 命理右栏面板模型 + 公共 Markdown）

- **libqimen B4**：新增 `include/qimen/analysis/mingli_panel.h` / `src/analysis/mingli_panel.cpp`
  与 `build_mingli_panel`；输出主表、大运 · 流年、流月、流日、流时五张语义化富文本表，
  运行级 `tone/size/bold/link`、单元格级 `blocks/selected/link/row_span/col_span`，以及
  `notes`；不依赖 Qt/颜色/像素，不使用 Markdown。
- **app**：`MingLiSource::panel` / `QimenMingLiSource::panel`；`probe mingli` 输出
  `panel_tables=5 panel_cells=205 panel_runs=372`。前端第 77 轮已按 panel 渲染（见 §23）。
- **libliui B-742**：轻量 Markdown 从 `examples/jing` 提升为公共
  `include/libliui/ui/markdown.hpp`，`libliui::ui::markdown::Options` 支持通用选项与可选
  代码复制链接；景随后在 B-743 直接使用公共头并删除 `examples/jing/markdown.hpp`
  旧包装（本地 helper 保留 `jing-copy-code:` 注入）。公共实现不硬编码景行为；支持范围
  仍为轻量 Markdown。
- **验证**：libqimen ctest 3 项（含 ABI 文档与面板单测）；app 构建 / probe mingli；
  libliui `jing.markdown` 与全量测试；公共 API 测试覆盖无应用链接及自定义复制链接。

## 23. 第 77 轮完成（2026-12-21，前端接 B4 命理右栏面板 `MingLiPanel`）

后端第 76 轮把命理右栏的数据组织成五张语义化富文本表（`MingLiPanel`：主表 / 大运·流年 /
流月 / 流日 / 流时 + notes）。前端把右栏「命理」页改成按该模型渲染：

- **状态**：`ViewState.mingli_panel`（`MingLiSource::panel`，随 `mingli_drill` 查询在
  rebuild 里算；去掉 `mingli_table` / `mingli_table_scroll`）；`mingli_panel_scroll[5]`
  按表种类（主 / 大运 / 流月 / 流日 / 流时）记横向滚动偏移，换盘 / 切盘型 /
  恢复快照归零。
- **渲染**（`src/scene.cpp::push_mingli_panel`）：tone→主题色（normal→text、
  muted→text_dim、accent、gold→metal、五行→wood/fire/earth/metal/water、good→wood、
  bad→danger、selected 的 normal/gold/muted→accent）；size→TextRole（large→heading、
  body→label、small→caption、tiny→micro）；bold 无字重、row_span/col_span 当前全 1
  未处理；主表（≤6 列）等宽网格铺满；密集表（>6 列）固定 36px 单元格，包在
  `Kind::scroll` horizontal 里（`mingli.panel.scroll.<kind>`，滚轮在表上横向滚）；
  notes 渲染在主表之后；表格单元格内文本可折行。
- **交互 id**（沿用既有语义，测试与旧文档 id 保留）：主表 十神 / 纳音 / 神煞 →
  `ctl.mingli.shi_shen.<at>` / `ctl.mingli.na_yin.<at>` / `ctl.mingli.shensha.<at>.<k>`；
  大运 / 流年 / 流月 / 流日 / 流时 → `ctl.mingli.drill.pick.<kind>.<value>`（大运同值
  重复格只首个可点；流年用单年参数 `year.<年>`）；其它术语链接（地势、大运干支十神）→
  `ctl.mingli.panel.term.<t>.<r>.<c>.<b>.<k>`，dispatch 按面板 link 值依次试
  `shi_shen:` / `na_yin:` / `shen_sha:` / `stage:` / `gan:` 前缀（stage 再试首字）打开
  术语弹层。
- **右栏结构**：命理卡片保留 姓名 / 性别 / 生肖 + 出生时间步进器 + 命理下钻步进器
  （大运 / 流年 / 流月 / 流日 的 prev / next），旧的四柱块 / 胎元命宫身宫行 / 旺相司令行 /
  起运说明 / 旧大运流年网格 / 旧流月流日流时网格都被 `MingLiPanel` 五表替换。
  姓名 / 性别 → 工具栏 `ctl.gender` / `ctl.name` 照旧。
- **验证**：`--selftest` 78 行 ok（27 项场景诊断，命理下钻三档尺寸 0 诊断）；
  `lap_smoke` 77 项 PASS（`ctl.mingli.` 计数排除 `ctl.mingli.panel.`）；
  `probe golden` 18 cases × 3 档 0 诊断（已按面板结构重写 golden）；`probe popups / mingli /
  terms / history / xinpan` 通过；13 个 smoke（含 tls_history）全过；真实启动 LAP 截图
  确认命理面板五表渲染、横向滚轮换列（指针下命中节点随滚动换列）。

