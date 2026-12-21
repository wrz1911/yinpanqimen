# AGENTS 逐轮小节（第 64–77 轮）

> 归档自 `AGENTS.md` 的原「第 X 轮」各节。当前有效的能力边界、用户决定、踩坑与
> 要点在 [../../AGENTS.md](../../AGENTS.md)；逐轮交接记录在
> [HANDOVER-ROUNDS-60-77.md](HANDOVER-ROUNDS-60-77.md)。

## 第 64 轮（Qt 缺口前端收口：A1–A9 + A11）

- 历史弹层升级：存盘对话框（标题/备注，`ctl.history.save.*`，`save_unique` 去重 +
  50 条 trim）、收藏/备注（`ctl.history.fav.<id>` / `note.<id>`）、盘型筛选
  （`ctl.history.filter` 循环 PanType）、清空确认（范围跟筛选）、历史 JSON 导出/导入
  到 `<导出目录>/qimen-history.json`。
- 存档：设置弹层 `ctl.settings.archive.export/import`，固定文件 `chart.qimen`；
  导出仍保留 PNG（`ctl.action.export` 不变）。
- 宫位完整详解：`DetailPopup`（宫位 / 八神 / 九星 / 八门 / 干支 / 格局 页签，后三页
  带武称；右键宫位打开）；`TermEntry.blocks` 编号块渲染（在术语弹层与详解里共用；
  bold span 用 accent 近似）；`wu_cheng` 五表接上。
- 坤 2 取局：`XinPanSource::kun2_options` 进 `xinpan_kun2_options`，心盘坤 2 卡片出现
  两个选项（`ctl.xinpan.kun2.0/.1`），点选填地盘干/次干。
- 编辑态重构：`name_editing/name_buffer` + `history_search_editing/buffer` →
  统一 `text_focus` / `text_buffer`（name / history.search / history.save.title|note /
  history.note:<id>）。
- 测试适配：7 个 smoke 的存盘流程加了「对话框 → confirm」；settings_smoke 适配去重
  （同签名替换而不是 2 个文件）；golden 13 cases（新增 state.detail）；selftest 50 行
  （22 项场景诊断：新增 存盘对话框 / 宫位完整详解）。
- 验证：selftest / lap_smoke / persistence / remote / auth / async / settings /
  font_history / last_state / xinpan_persist / atspi / lap_events / probe golden+popups。

## 第 65 轮（B 组按用户决定收口）

- B1 图标：`ypq.icon.<mode>` 6 个叶子用 Canvas 基本图元拼 Qt 线稿；图标颜色走
  `style.text` 通道（`fill` 会被引擎先铺成方块）。
- B2：`side_tabs_for` / `default_side_tab` + `push_side_card`；`ctl.side.tab.<key>`、
  `ctl.side.collapse.<side.*>`；切盘型清页签 / 折叠 / 滚动。移星换斗 7 张缩略盘只在
  其页签里出现（lap_smoke 先切页签）。
- B4：主题加 `sihai.{xing,mu,xingmu,po,kong,ma}` 自定义色（light/dark 按 Qt 值；探针
  主题也加）；天/地盘干按四害、门迫 po、空亡 kong、驿马 ma；人八神水 / 地八神土 /
  四维字与玄女金（metal）/ 穿壬 accent；天门地户只给月将末字按五行着色；图例改 Qt 文案。
- B5（A12）：时间字段改「值 + ▾」chip（`ctl.field.<name>.pick`）→ 居中选项面板
  `time.picker` / `ctl.time.option.<n>`；`set_time_value` clamp；Esc / 遮罩关闭。
  `ctl.time.now` 与自选局 ‹ › 保留。
- 退出卡住修复：`stopping` 原子标记，所有退出路径先停 agency 泵再 `stop()`（否则
  16 ms 补投的 agency_tick 让 `process_posts` 排不空，quit 检查永远轮不到）。
- 验证：selftest 56 行（26 项诊断）；lap_smoke 52 项；probe golden 17 cases；10 个
  smoke 全过；golden --write 已提交。

## 第 66 轮（A 组前端剩余项收口）

- A10：命理四柱的十神 / 纳音 / 神煞（以及胎元/命宫/身宫纳音）改成 chip，点开
  TermSource 术语弹层（`ctl.mingli.shi_shen.<at>`、`ctl.mingli.na_yin.<at|taiyuan|
  minggong|shengong>`、`ctl.mingli.shensha.<at>.<k>`；dispatch 前于通用 ctl.mingli.*）。
- A13：快捷键——←/↑ 上一时辰、→/↓ 下一时辰（刻盘 10 分钟、命理改出生时间 120 分钟，
  用 mktime/localtime 进位）、Ctrl+S 存盘（开对话框）、Ctrl+H 历史、Esc 退出 Mini 或
  关最上层弹层；时间下拉 / 编辑框优先，弹层打开时不走时间步进。
- A14：设置里显示配置文件（last.json）/ 历史文件路径；`ctl.settings.about` 打开
  `AboutPopup`（应用/界面/数据来源/路径/说明；弹层叠在设置上，Esc 先关关于）；
  `ctl.about.close` / 遮罩关闭。
- A15：窗口尺寸恢复走 `<state-dir>/window.json`（两整数文本；normal 尺寸，非最大化；
  `--size` / 自测 / 截图不恢复；mini 不进 normal 尺寸）。
- A16：命理流月列表单元格补「节气名 + 月/日」，列数 3→2。
- 根因修复：agency 泵每 16ms 无条件 post `agency_tick`，tick 慢于 16ms 时主循环
  `process_posts` 排不空会饿死帧/窗口事件（表现为术语淡出不完成、Mini 还原失败、
  最大化不动——在命理盘 World 节点变多后复现）。改成**同一时刻最多挂一个 tick**
  （`agency_tick_pending` exchange）。之前的退出卡住（`stopping`）同源，一并保留。
- 验证：selftest 72 行（27 项诊断）；lap_smoke 64 项；probe golden 18 cases；
  10 个 smoke 全过；LAP 手测窗口尺寸 1200x700 经 window.json 恢复、退出回写。

## 第 68 轮（后端 B3：命理列式表格）

- libqimen：新增 `analysis/mingli_table.h`（`MingLiTable` / `MingLiTableColumn` /
  `MingLiTableYear` / `build_mingli_table`）；列 = 小运 + 最多 9 步大运，每列挂流年、
  年龄、十神、神煞，带选中列/年；`LiuNianItem` / `BaZiLiuNianEntry` 补流年十神。
- app：`MingLiSource::table(chart, query)`；`QimenMingLiSource` 转发；
  `probe mingli` 检查表格列数/流年数/十神/选中态。
- 前端尚未改成列式表格；C1/C2/C3 未动。

## 第 69 轮（C1 单实例 + C2 日期过滤 + C3 内容对齐）

- C1：`src/instance.{hpp,cpp}`，`state_dir/instance.sock` 单实例；第二实例发送
  `activate` 后退出，主实例用 `window->request_activation()`；`--selftest` /
  `--screenshot` 不参与；新增 `scripts/single_instance_smoke.py`。
- C2：`HistoryListQuery::from/to`（YYYY-MM-DD，含首尾）；本地 `list_page` 与
  HTTP `?from=&to=` / SQLite `substr(saved_at,1,10)` 同步。离线队列、冲突合并、
  增量同步、本地并发容错仍待做。
- C3：`xuannv.txt` 与 Qt 版仅注释不同，`jinkou.txt` 已在资源；按用户决定采用 Qt
  原文，`help:` 两键均可读。

## 第 70 轮（C2 历史生产化增量）

- `HistoryEntry`/`ViewSnapshot` 增 `updated_at`；`HistoryListQuery.since` 走本地 / HTTP /
  SQLite 增量过滤；`history_server.py` 自动补列。
- HTTP 唯一签名 upsert：`POST /v1/history?unique=1`，保留 favorite、空 note 回退，
  客户端 `save_unique` 使用；新增 `offline_outbox_smoke.py`。
- `HttpHistorySource` 持久化 outbox（`state-dir/history-outbox.json`）：传输失败写
  入队；下一次 list/load/写操作先 flush；失败仍向调用方报错。
- 本地 `HistoryStore` 写路径加 `flock`；原子 rename 与损坏 JSON 跳过保留。
- 仍未做：删除 tombstone/真正增量合并、outbox 后台定时重试与读取离线回退、单实例
  参数转发、TLS 自动握手测试。

## 第 71 轮（接后端第 68–70 轮）

- B3 前端接列式表：`ViewState.mingli_table`（`MingLiSource::table`，rebuild 里随下钻
  查询一起算；selftest/golden 探针也要给 `MingLiTable`）；`push_mingli_table` 列式渲染，
  每列 86px 宽、`Kind::scroll` horizontal、`view.mingli_table_scroll`（滚轮在表上横向滚，
  换盘 / 切盘型 / 恢复快照归零）；点大运列 / 流年复用 `ctl.mingli.drill.pick.*`，
  **流年 id 带列号** `pick.year.<列>.<年>`（同一流年可能落在小运与大运两列 → 否则
  duplicate node id）；pick 解析同时把 `drill.dayun` 定位到该列。旧大运 / 流年网格删除，
  流月 / 流日 / 流时与步进器保留。
- C2 日期范围 UI：`history.date.row` + `ctl.history.date.from/to`（text_focus 编辑）、
  `ctl.history.date.clear`；`HistoryListQuery.from/to`；Enter 校验 YYYY-MM-DD，失败提示
  不改值；Esc 取消；重开 / 关闭 / apply_snapshot 清空。
- C1 单实例 / C3 文案后端已就绪，前端未改（single_instance_smoke / offline_outbox_smoke 过）。
- 验证：selftest 78 行（27 诊断）；lap_smoke 77 项；probe golden 18 cases；12 个 smoke 过。

## 第 72 轮（修盘面发灰 + Mini 手测确认）

- 盘面发灰根因：真实启动（动画模式）下 `board.fade` 等节点的 `opacity_channel` 只更新
  `scene.animations`、不重建 Scene；帧内 `engine->solve(..., &layout_cache)` 复用长期
  `xun::LayoutCache`，缓存 key 只含 Style 静态字段与通道名、不含通道**值** → solve 返回
  冻结的 `ResolvedStyle`（实测 `board.fade` opacity 卡在 0.885）→ 整块盘面蒙 surface 色。
  `--screenshot` / `--selftest` 走 `animate=false` 路径看不出来。
- 修法：帧内 solve 与 `refresh_world` 的 solve 都传 `nullptr` cache（solve ≈1.0 ms）；
  通道动画（淡入、hover/press fill_mix、弹层淡出、交叉淡化、nav select）恢复视觉生效。
  **别再在帧内 solve 传长期 LayoutCache**，除非 libliui 把通道值纳入缓存 key。
- Mini 真实合成器手测：用户确认通过，文档移除该待办（只剩右键菜单 / 命令入口）。
- 验证：selftest 78 行（27 诊断）；lap_smoke 77 项；probe golden 18 cases；12 个 smoke；
  真实启动 LAP 截图盘面 min L=21（修前 104）。
- 给 libliui 侧的定位 / 复现 / 修法 / 验收已写到 `docs/BACKEND-HANDOFF.md` §3.6。

## 第 74 轮（libliui B-740 + 前端恢复 LayoutCache）

- 前端反馈盘面发灰：`LayoutCache` key 只含 Style 静态字段与通道名，Scene 不重建
  只推进 animations 时复用旧 `ResolvedStyle`。
- libliui `1e21018` B-740：key 纳入节点 / 状态样式 / role recipe 引用的
  `opacity/scale/mix amount/scroll` 通道当前值 + animations 存在性；`core.xun` 回归。
- 前端两处 `engine->solve` 恢复传 `&layout_cache`；`--stats` 有命中，真实启动盘面
  min L≈8；selftest / lap_smoke / probe golden 通过。

## 第 75 轮（C2 剩余 + libliui B-741 自动时钟 + 验证）

- C2：history server 删除写 tombstone，`?since=` 返回 `removed`；`HttpHistorySource`
  增加 5s 后台 outbox 重试、内存读缓存回退（list/list_page/load）；TLS CA 环境变量
  显式传给 libcurl；`async_history_smoke` 改为缓存回退语义。
- C1：第二实例转发 `XDG_ACTIVATION_TOKEN`，最小化时激活请求在主循环直接处理；
  KWin 实测未最小化可激活，最小化无桌面 token 不恢复（Wayland 无 unminimize）。
- libliui B-741：`Scene::advance_to(now)` / `Engine::solve_animated`，前端改用自动时钟；
  libliui 全量 160 项测试通过。
- 验证：offline_outbox（含后台 flush）、auth_history、async_history、remote_history、
  persistence、last_state、single_instance、tls_history；app selftest / lap / golden；
  `build-asan` 下 selftest / probe golden / probe history 通过（detect_leaks=0）。

## 第 76 轮（B4 命理面板模型 + 公共 Markdown）

- libqimen 新增 `MingLiPanel` / `build_mingli_panel`：主表、大运 · 流年、流月、流日、流时；
  输出语义化 run（tone/size/bold/link）、单元格（blocks/selected/link/span）与 notes；
  `MingLiSource::panel` 已在 app 暴露，`probe mingli` 输出 `panel_tables/cells/runs`。
- 前端尚未用 `MingLiPanel`；不要用 Markdown 代替命理表格。
- libliui B-742：实现移到 `include/libliui/ui/markdown.hpp`（公共 `libliui::ui::markdown`），
  景随后在 B-743 直接使用公共头并删除 `examples/jing/markdown.hpp` 旧包装；公共 `Options` 控制
  indent/after/body role+color/code copy link/label。轻量 Markdown 仍不支持斜体/HTML/
  引用式链接/转义。

## 第 77 轮（前端接 B4 命理右栏面板 MingLiPanel）

- 状态：`ViewState.mingli_panel`（`MingLiSource::panel`，rebuild 里随下钻查询算）；
  `std::array<float,5> mingli_panel_scroll` 按表种类（主=0 / 大运=1 / 流月=2 / 流日=3 /
  流时=4）记横向滚动；去掉 `mingli_table` / `mingli_table_scroll` / `push_mingli_table`。
- 渲染：`push_mingli_panel`（src/scene.cpp）：tone→主题色（gold→metal、good→wood、
  bad→danger、selected 的 normal/gold/muted→accent）；size→TextRole（large→heading、
  body→label（13px，四字神煞才放得进主表列宽）、small→caption、tiny→micro）；bold 无
  字重不单独表达；row_span/col_span 当前全 1 未处理；≤6 列等宽网格铺满，>6 列固定
  36px 单元格 + `Kind::scroll` horizontal（`mingli.panel.scroll.<kind>`，滚轮在表上横向
  滚，否则右栏纵向滚）；notes 在主表之后；文本可在单元格内折行。
- 交互 id：主表十神/纳音/神煞沿用 `ctl.mingli.shi_shen/na_yin/shensha.*`；大运/流年/
  流月/流日/流时沿用 `ctl.mingli.drill.pick.<kind>.<value>`（大运同值重复格只首个可点；
  流年用单年 `year.<年>`）；其它术语链接 `ctl.mingli.panel.term.<t>.<r>.<c>.<b>.<k>`，
  dispatch 按 link 值依次试 `shi_shen:`/`na_yin:`/`shen_sha:`/`stage:`/`gan:`（stage 再试
  首字）。lap_smoke 的 `ctl.mingli.` 计数要排除 `ctl.mingli.panel.`。
- 右栏结构：保留 姓名/性别/生肖 + 出生时间步进器 + 下钻步进器；旧四柱/胎元/旺相/起运/
  旧大运流年/旧流月流日流时网格全删，由五表替换。
- 验证：selftest 78 行（27 诊断）；lap_smoke 77 项；probe golden 18 cases（重写）；
  popups/mingli/terms/history/xinpan；13 个 smoke（含 tls_history）。

