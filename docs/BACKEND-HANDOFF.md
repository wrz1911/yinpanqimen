# 后端交接书：yinpanqimen（2026-12-21，第 67 轮）

> 给接手后端的人 / Agent。当前前端已经把所有"画"的活和前端能补的接口消费都做完了；
> 下面是你接下来要做的事、哪些约定不能破、怎么验证。
> 仓库：`~/jing/yinpanqimen`（GitHub `wrz1911/yinpanqimen`）。
> 第 68–70 轮后端完成 B3/C1/C2/C3 后，第 71 轮前端已接上 B3 列式表格与 C2 日期范围 UI
> （见下方「第 71 轮前端进展」）。第 74 轮 libliui B-740 修复 LayoutCache 动画通道缓存，
> 前端帧内 solve 恢复传 `&layout_cache`。
> 背景与细节：[HANDOVER.md](HANDOVER.md)、[DEVLOG.md](DEVLOG.md)、
> [QT-PARITY-AUDIT.md](QT-PARITY-AUDIT.md)、[AGENTS.md](../AGENTS.md)。

## 0. 一句话

前端已完成 Qt 差距扫描里的 **A 组 16 项 + B 组按用户决定 6 项**（A1–A16 全部落地，
B1/B2/B4/B5 已对齐、B6 保留我们的、B3 交后端）。剩下的待办都是后端 / 内容 / libliui
的事，**前端侧已无纯前端缺口**（只有两个可选项，见 §6）。

验证基线（第 77 轮实测）：

- `--selftest` **78 行 ok**（含 27 项场景诊断）
- `scripts/lap_smoke.py` **77 项 PASS**
- `probe golden` **18 cases × 3 档尺寸 0 诊断**；`probe popups` 通过
- `persistence / settings / last_state / xinpan_persist / font_history /
  remote_history / auth_history / async_history / offline_outbox / single_instance /
  tls_history / atspi / lap_events` 全过

## 1. 你要做的（按优先级）

> **第 68 轮后端进展**：P0 B3 已完成。libqimen 新增
> `include/qimen/analysis/mingli_table.h` / `build_mingli_table`；`MingLiSource::table`
> 已暴露；`LiuNianItem` / `BaZiLiuNianEntry` 补流年十神。前端后续按模型改列式表格即可。
>
> **第 69 轮后端进展**：C1 单实例已加（`state_dir/instance.sock`，第二实例发送
> activate 后退出，主实例调用窗口 `request_activation()`）；C2 日期范围过滤已加
> （`HistoryListQuery.from/to` 与 HTTP `?from=&to=`）；C3 的 `xuannv.txt` / `jinkou.txt`
> 已确认与 Qt 版内容一致并接入 `help:`。
>
> **第 70 轮后端进展**：C2 增 `updated_at` / `since` 增量过滤、服务端唯一签名
> upsert（`POST /v1/history?unique=1`）、HTTP 持久化 outbox（断线写入入队，下一次
> 请求 flush）与本地历史写锁。仍有限制：删除无 tombstone、outbox 无后台定时重试/
> 读取离线缓存回退、TLS 自动握手未测。
>
> **第 71 轮前端进展**：B3 列式表格已按 `MingLiTable` 渲染（命理页签「大运 · 流年」，
> 横向滚动 + 点大运列 / 流年复用 `ctl.mingli.drill.pick.*`；旧大运 / 流年网格已替换）；
> C2 日期范围 UI 已接（`ctl.history.date.from/to` 编辑 + `ctl.history.date.clear`，
> 校验 YYYY-MM-DD，写进 `HistoryListQuery.from/to`）；C1 单实例 / C3 文案无需前端改动，
> `single_instance_smoke` / `offline_outbox_smoke` 通过。前端侧已无待接项。
>
> **第 76 轮后端 / libliui 进展**：libqimen 新增 `MingLiPanel`（`include/qimen/analysis/mingli_panel.h`）
> 与 `build_mingli_panel`，输出主表 / 大运·流年 / 流月 / 流日 / 流时五张语义化富文本表；
> `MingLiSource::panel` 已暴露，`probe mingli` 输出 `panel_tables/cells/runs`。前端尚未按
> 该模型改右栏渲染。libliui 将轻量 Markdown 提升为公共 `libliui/ui/markdown.hpp`，
> 景在 B-743 直接使用公共头并删除旧包装；Markdown 仅用于说明文本，不替代
> `MingLiPanel` 的表格模型。
>
> **第 75 轮后端 / libliui 进展**：C2 删除写 tombstone 并在 `since` 响应返回 `removed`；
> `HttpHistorySource` outbox 增加 5s 后台重试，读写增加内存缓存回退（断线时列表 / 打开
> 历史仍可用），`CURL_CA_BUNDLE` / `SSL_CERT_FILE` 显式传给 libcurl；C1 第二实例转发
> `XDG_ACTIVATION_TOKEN`，最小化时也直接在主循环处理激活。libliui B-741 增加
> `Scene::advance_to(now)` / `Engine::solve_animated`，前端帧内 solve 已改用自动时钟。
> C1 在 KWin 实测：未最小化激活成功；最小化且无桌面启动 token 时不恢复（需合成器
> activation token），仍列为限制。

> **第 77 轮前端进展**：B4 命理右栏面板已按 `MingLiPanel` 渲染（五张语义表 + notes；
> tone→主题色、size→TextRole、selected；密集表 36px 固定格 + 横向滚动
> `mingli.panel.scroll.<kind>`）；交互 id 沿用既有 `ctl.mingli.*` 语义，其它术语链接
> `ctl.mingli.panel.term.<t>.<r>.<c>.<b>.<k>`（dispatch 按值试 `shi_shen:`/`na_yin:`/
> `shen_sha:`/`stage:`/`gan:` 前缀）；旧卡片拼接与 `mingli_table` 已移除；未使用
> Markdown。`probe golden` 已按新结构重写（18 cases × 3 档 0 诊断）。

### P0 — B3：命理「大运 · 流年」列式表格模块（用户 2026-12-21 明确交后端）

Qt 版是列式表格：**列 = 大运**（小运 + 各步大运：起始年 / 干支 / 十神 / 年龄范围），
每列下面挂**流年**（年份 / 干支 / 岁数 / 十神 / 神煞），并带选中列 / 选中流年。
前端用 libliui 的 Scene 很难做这套列式数据组织和列式排版，用户决定由后端出模块。

请在 `libqimen` 的 `qimen::analysis` 里加列式模型，并通过 `MingLiSource`
（`src/backend.hpp`，后端 owned）暴露给前端。建议形状（可调整，但要一次给全）：

```cpp
struct MingLiTableYear {
    int year = 0;
    std::string gan_zhi;
    int age = 0;
    std::string ten_god;
    std::vector<std::pair<std::string, std::string>> shen_sha; // 名称, 吉凶
    bool selected = false;
};
struct MingLiTableColumn {
    int column = 0;       // 0 = 小运，1..9 = 第 n 步大运
    int start_year = 0;
    std::string gan_zhi;  // 大运干支
    int start_age = 0;
    int end_age = 0;
    std::vector<MingLiTableYear> years;
    bool selected = false;
};
struct MingLiTable {
    std::vector<MingLiTableColumn> columns;
    int selected_dayun = 0;
    int selected_year = 0;
};
```

- 数据来源可复用现有 `MingLiData` / `MingLiViewData`（大运、流年、流月、流日已经齐），
  只是按「列为大运、行/格为流年」重新组织。
- 前端第 71 轮已按模型改成列式表格（命理页签「大运 · 流年」；横向滚动；点大运列 /
  流年复用 `ctl.mingli.drill.pick.*`）；这部分已经交付。
- 验收：`MingLiSource` 有 `table(...)`（或等价）；用现有测试风格给单测；在
  `MingLiTable` 里选中态与大运/流年选择一致（和 `MingLiQuery` 的 `dayun/year` 对齐）。

### P0 — B4：命理右栏格式化面板（2026-12-21，已落后端，**前端第 77 轮已接**）

Qt 版右栏「命理」页的 `MingLiView` 是五张带富文本格式的表；新前端不搬 Qt 控件，改为
libqimen 出**语义化文档模型**，前端按当前主题映射样式并画成 xun 节点。

- 类型与构建器：`~/jing/libqimen/include/qimen/analysis/mingli_panel.h` /
  `build_mingli_panel(chart, selection, current_year)`；五张表为
  `main / dayun / month / day / hour`；
- 富文本：`MingLiPanelRun` 带 `tone`（normal/muted/accent/gold/五行/吉凶）、`size`
  （body/small/tiny/large）、`bold`、`optional<MingLiLink>`；`MingLiPanelCell` 带
  `blocks`、`row_span/col_span`、`selected`、整格链接；`MingLiLinkKind` 为
  `term/dayun/year/month/day/hour`；`day` 的 value 是 `MingLiDayView::days` 下标；
- libqimen 不输出 Qt 类型、RGB 或像素；前端负责字号、颜色、标签列比例与表格密度；
- 应用侧已接 `MingLiSource::panel`，`probe mingli` 输出
  `panel_tables=5 panel_cells=205 panel_runs=372`（当前测试盘）；
- **前端第 77 轮已接**：右栏 `命理` 页已按此模型替掉旧卡片式拼接（五表 + notes；
  tone→主题色 / size→TextRole / selected；密集表横向滚动；交互沿用 `ctl.mingli.*`
  选择语义，其它术语链接 `ctl.mingli.panel.term.<t>.<r>.<c>.<b>.<k>`）；未用 Markdown；
- 公共 Markdown：libliui B-742 的 `libliui/ui/markdown.hpp` 可用于说明/帮助等普通文本，
  景已直接使用公共头，旧 `examples/jing/markdown.hpp` 已删除；当前 yinpanqimen 不依赖它。

### P1 — C1：单实例 / 桌面激活

现状：第 69 轮已加 `src/instance.{hpp,cpp}`：`state_dir/instance.sock` 首实例监听，
第二实例发送 `activate` 后退出；第 75 轮转发 `XDG_ACTIVATION_TOKEN`，主实例用
`window->request_activation(token)`；`--selftest` / `--screenshot` 不参与单实例。
KWin 实测未最小化激活成功；最小化且没有桌面启动 token 时 `request_activation` 不恢复
（Wayland 无 unminimize 请求），需从桌面/任务栏启动带来的 token。第二个实例的普通
命令行参数暂不转发。

### P1 — C2：历史服务生产化剩余项

第 62 轮已补：元数据（title/note/favorite）、盘型过滤、`update_meta` / `clear` /
历史 JSON 导入导出 / `.qimen` 存档、`save_unique` 去重 + 50 条 trim、HTTP PATCH/DELETE。
仍缺（按建议顺序）：

1. **日期范围过滤**：第 69 轮已加 `HistoryListQuery.from/to` 与 HTTP
   `GET /v1/history?from=&to=`（含首尾日期，YYYY-MM-DD）；前端第 71 轮已加历史弹层
   日期范围 UI（`ctl.history.date.from/to/clear`，校验 YYYY-MM-DD）。
2. **增量同步 / 冲突合并**：第 70 轮加 `updated_at` + `since` 查询；第 75 轮删除写
   `deleted_history` tombstone，`since` 响应返回 `removed`；同一签名由服务端
   `unique=1` 原子替换并保留 favorite / 空 note 回退。仍无真正的多端字段级合并。
3. **离线队列**：第 70 轮 `HttpHistorySource` 持久化 outbox；第 75 轮增加后台 5s
   重试与内存读缓存回退（列表 / 打开历史断线可用）。写失败仍返回调用方。
4. **本地目录并发 / 损坏容忍度**：第 70 轮写路径加 `flock`；原子 rename；损坏 JSON
   跳过。仍非完整多写者读一致性方案。
5. 参考服务：`scripts/history_server.py`（HTTP + SQLite）；`HistorySource` 接口在
   `src/history.hpp`（后端 owned）。

**多用户隔离 / 多租户明确不做**（用户决定：单人排盘程序，2026-12-21）。

### P2 — C3：玄女说明与其余释义键

- 第 69 轮按用户决定采用 Qt 原文：`assets/help/xuannv.txt` 与 `jinkou.txt` 已核对，
  不再标记为待重写；如需自写文案可后续替换，不影响接口。
- `TermSource` 其余 content 键按前端反馈补（`shi_shen:` / `na_yin:` / `shen_sha:` /
  `wu_cheng:*` / `geju:` / `gong:` / `stage:` / `help:` 都已在前端接上）。
- 这条偏内容层，谁有空谁做；前端不需要改代码（除非内容需要新结构，走 `TermEntry.blocks`）。

## 2. 明确不做（用户决定，别再排进待办）

| 项 | 决定 |
|---|---|
| 真太阳时 / 时区换算 | **不做**，按输入的时辰 / 本地时间（`request.time`） |
| 多用户 / 多租户 | **不做**，单人排盘程序 |
| 主题选项改用 Qt 三选（跟随系统 / 象牙白 / 暗夜黑） | **不做**，保留前端现有浅色 / 深色 / contrast + `--accent`/`--brand`/`--theme-file` |
| B 组其余已定事项 | B1 图标对齐 Qt、B2 页签 + 折叠用前端实现、B4 配色按 Qt 口径、B5 时间下拉（A12 随之完成） |

## 3. 接口与约定（前端已接入的部分，改动请同步）

后端 owned 文件：`src/backend.hpp`、`src/history.hpp/.cpp`、`src/history_http.hpp/.cpp`、
`src/terms.hpp/.cpp`（以及 `~/jing/libqimen`）。前端 owned：`src/main.cpp`、`src/scene.cpp`、
`src/view.hpp`、`src/leaves.cpp`、`src/palette.hpp` 等。**新增字段请保持旧数据可读**
（`last.json` / 历史记录 / `.qimen` 存档都按 `ViewSnapshot version = 1` 解析）。
现有 smoke 脚本在 `scripts/`，改接口后请以它们为回归基线。

### 3.1 ViewSnapshot 与文件布局

- `<state-dir>/last.json`：最近一次状态（`save_snapshot_file` / `load_snapshot_file`）；
  正常退出或关闭窗口时写；显式 CLI 状态参数时跳过恢复。
- `<state-dir>/history/*.json`：本地历史（`HistoryStore`，`default_state_dir()` 定默认目录）。
- `<state-dir>/exports/`：默认导出目录（或 `--export-dir`）。
- `<state-dir>/window.json`：**前端自有**（2026-12-21 第 66 轮，A15）——两整数文本
  `宽 高`（正常窗口尺寸；不放进 `ViewSnapshot`、不参与历史去重；`--size` / 自测 / 截图
  不读不写）。不需要后端处理。
- 固定文件名：历史导出 `<导出目录>/qimen-history.json`、当前盘存档
  `<导出目录>/chart.qimen`（没有文件选择框，提示里会带路径）。
- 历史去重：`history_signature(snapshot)` 只看请求 + 选项 + 心盘 overlay，**与窗口尺寸 /
  主题 / 字体无关**；前端「存盘」按钮走 `save_unique`（同签名替换、保留 note/favorite、
  上限 50）。存盘对话框（标题 / 备注）在 `HistorySaveDraft`，标题留空用自动标题。
- overlay：`ViewSnapshot.xinpan`（`XinPanOverlay`）+ 第 61 轮的跨启动重放（`last.json`）。

### 3.2 HistorySource（`src/history.hpp`）

前端已用：`save` / `save_unique` / `list` / `list_page(HistoryListQuery{query,limit,
offset,pan_type})` / `load` / `remove` / `update_meta(id, HistoryMeta{title,note,favorite})` /
`clear(optional<PanType>)` / `export_json()` / `import_json(text)` / `trim(50)` /
`history_signature` / `archive_json` / `parse_archive` / `default_state_dir`。

- HTTP 后端（`HttpHistorySource`）是同步阻塞接口；前端一律放 `history_worker` 线程 +
  `history_generation` 作废机制，主线程不直接调。
- 本地 `HistoryStore` 走同步路径；远端走 worker。
- 过滤 `pan_type` 用 `HistoryListQuery::pan_type`（前端盘型筛选循环 全部→六盘型→全部）。
- 清空范围跟筛选（`clear(pan)`），前端有二次确认行。

### 3.3 TermSource（`src/terms.hpp`）与 `TermEntry`

前端已用键：`shen:`、`xing:`、`men:`、`gan:`、`gong:`、`stage:`、`geju:`、
`shi_shen:`、`na_yin:`、`shen_sha:`、`wu_cheng:{shen,xing,men,gan_ke_ying,san_qi}:<name>`、
`help:xuannv` / `help:jinkou`。`TermEntry.blocks`（numbered / paragraph / gap）在术语
弹层和宫位完整详解里都按编号块渲染；`TermSpan.bold` 前端用强调色近似（libliui 无字重）。
`help:` 读 `assets/help/<name>.txt`（编译期 `YINPANQIMEN_HELP_DIR`）。

### 3.4 MingLiSource / MingLiViewData（前端已用字段）

- `MingLiQuery{dayun, year, month, day, day_index, hour}`；`MingLiSource::view(chart, query)`。
- 命理卡用 `ChartData::ming_li`（`MingLiData`）：`name/gender/zodiac`、`ten_gods[4]`、
  `hidden_stems[4]`、`na_yin[4]`、`stage[4]`、`self_sit[4]`、`kong[4]`、`pillar_shen_sha[4]`、
  `shen_sha`、`tai_yuan(+_na_yin)`、`ming_gong(+_na_yin)`、`shen_gong(+_na_yin)`、
  `wang_xiang`、`si_ling`、`qi_yun_desc`、`da_yun`、`liu_nian`。
- 下钻用 `MingLiViewData`：`dayun.{dayuns,visual_yun,selected_year,years[],qi_yun_note}`、
  `month->{months[] (solar_m, gz, jie, jie_m, jie_d), selected_month}`、
  `day->{days[] (m, d, gz), selected_day_index}`、`hour`（选中项 / 流时）。
- 十神 / 纳音 / 神煞点击走术语弹层（`shi_shen:` / `na_yin:` / `shen_sha:`，A10 第 66 轮已接）；
  键已留好，内容你补。

### 3.5 XinPanSource

- `kun2_options(bool is_yin)` 返回两选项（`2局 → 戊X` / `5局 → X戊`），前端在坤 2 布盘
  卡片里画两个 chip（`ctl.xinpan.kun2.0/.1`），点选填 `earth_stem` / `earth_stem2`。
- `fill(XinPanFillInput)` 用于「推算全盘」；`remember` / `forget` / `fetch` 与 overlay
  持久化沿用第 61 轮实现。

### 3.6 libliui 已修：LayoutCache 与动画通道（B-740，2026-12-21）

**修复状态**：libliui `1e21018`（B-740）已把节点 / 状态样式 / role recipe 引用的
`opacity_channel`、`scale_channel`、`*_mix.amount_channel`、`Layout::scroll_*_channel`
当前值纳入 `cache_key`，并保留 `env.animations` 存在性标记；新增 `core.xun` 回归。
前端第 74 轮已恢复帧内 solve 与 `refresh_world` 传 `&layout_cache`；
`--stats` 实测 616 entries / 210 hits，真实启动盘面 min L≈8（不发灰）。
以下保留第 72 轮排障记录。

**现象（已复现）**：真实启动（动画模式）后九宫盘面整块蒙灰、符号变浅；`--screenshot` /
`--selftest`（`animate=false`）看不出来；LAP 实时截图能复现。

**根因定位（libliui，`~/jing/libliui` 提交 `457fa73`）**：

- `include/libliui/xun.hpp` 的 `measure`（约 3611 起）在 `env.cache != nullptr` 时用
  `cache_key(env, node)`（约 1491）查 `LayoutCache`；命中直接返回旧的 `Measure`
  （含 `ResolvedStyle`），不重新解析动画通道。
- `cache_append_style`（约 1287）只把 **Style 静态字段** 与 **通道名**
  （`opacity_channel` / `scale_channel` / `text_mix|fill_mix|border_mix.amount_channel`）
  写进 key，**不写通道当前值**；而 `resolve_style`（约 1971 起）在 solve 时用
  `scene.animations` 的当前值覆盖 `ResolvedStyle.opacity / text / fill / scale`。
- 因此：Scene 不重建、只更新 `scene.animations` 通道值（动画帧）时，缓存命中节点永远
  拿到第一次算出的样式。本仓库真实启动里 `board.fade` 的 solved opacity 卡在 0.885
  （应为 0）→ 盘面被 surface 色整块盖住。受影响的还有 hover/press 的 `fill_mix`、
  弹层淡出 `popup.fade`、交叉淡化 `board.crossfade`、导航选中过渡等所有通道动画。
  （`--stats` 里 `layout_cache` 统计之前显示 505 entries / 10 hits / 505 misses。）

**复现方式**：

1. 前端当前已规避：`src/main.cpp` 帧内 solve（约 3868 行）与 `refresh_world`
   （约 3551 行）都传 `nullptr`。把这两处临时改回 `&layout_cache`，重新构建并真实启动
   （`--state-dir X --agency X/a.sock`），用 LAP 在启动 2.5 s 后 `capture`：盘面发灰
   （盘面亮度 min ≈ 104；修复后 ≈ 21），`scene.animations["board.fade"]` 已为 0 但
   solved 节点 opacity 仍是 0.885。
2. 直接看代码：`cache_key` 中不出现 `animations` 或通道值；`measure` 命中时复用旧
   `Measure.style`。

**前端曾用规避（9b05e73，第 72 轮）**：帧内 solve 不传长期 `LayoutCache`；
第 74 轮在 libliui B-740 修复后恢复传 cache（本仓库 `src/main.cpp` 两处 solve）。

**建议 libliui 修法（任一）**：

- `cache_key` 把节点 Style 引用到的动画通道**当前值**纳入 key（`scene.animations` 里
  查 `opacity_channel`、`scale_channel`、`*_mix.amount_channel` 等的 value）；
- 或缓存只保存布局（测量尺寸 / 位置），`ResolvedStyle` 每次 solve 重新解析；
- 或给 `solve` 提供「不使用缓存」的显式选项 / 动画帧自动绕过缓存。

**验收**：libliui `core.xun` 已加回归（同一 Scene、同一 cache，只改通道值，第二次
solve 的 `ResolvedStyle.opacity` 跟随当前值）；前端恢复传 `&layout_cache` 后
`--stats` 缓存有命中、真实启动盘面不发灰；selftest / lap_smoke / probe golden 通过。

## 4. 验证与复现

```sh
cd ~/jing/yinpanqimen
cmake --build build -j 8
export WAYLAND_DISPLAY=wayland-1 XDG_RUNTIME_DIR=/run/user/1000
./build/yinpanqimen --selftest --quit-after-ms 30000    # 期望 selftest PASS（78 行 ok / 27 诊断）
python3 scripts/lap_smoke.py                            # 期望 77 项 PASS
./build/yinpanqimen_probe golden                        # 18 cases × 3 档，0 诊断
./build/yinpanqimen_probe popups                        # 0 诊断
./build/yinpanqimen_probe terms                         # TermSource 键
for s in persistence settings last_state xinpan_persist font_history \
         remote_history auth_history async_history offline_outbox tls_history \
         atspi lap_events; do
  python3 scripts/${s}_smoke.py
done
```

改了布局 / 弹层结构后：`./build/yinpanqimen_probe golden --write` 更新
`tests/golden/layout.json`（探针主题已带 `brand` + `sihai.*` 自定义色，新增自定义色请同步）。
`probe` 模式：`align app bench popups golden mingli xinpan terms history`。
历史后端参考服务：`python3 scripts/history_server.py`（HTTP + SQLite）。

## 5. 环境与构建

- Arch Linux / Wayland（`WAYLAND_DISPLAY=wayland-1`、`XDG_RUNTIME_DIR=/run/user/1000`
  需在每条 shell 里 export）；systemd 管理服务。
- C++26 硬基线（`src/baseline.hpp` 强制包含；Clang 23，`-O3 -march=native`）；
  libliui 巽为风在 `~/jing/libliui`（未安装，CMake 手工 imported target，只读引用）；
  libqimen 在 `~/jing/libqimen`（`scripts/build-deps.sh` 可重建成 `_prefix`）。
- HTTP 历史后端需要系统 libcurl（`find_package(CURL REQUIRED)`）。
- Qt 参考版在 `~/jing/yinpanqimen-qt`（`build/app/qimen_app`，Wayland 原生；可用来对照）。

## 6. 已知限制 / 未验证（前端侧）

- 快捷键 Ctrl+S / Ctrl+H 由 LAP 注入验证过；**真实合成器上的 Ctrl 组合键与方向键未手测**
  （方向键需无弹层 / 非编辑态；编辑框与时间下拉优先吞键）。
- Mini 的右键菜单 / 命令入口未加；真实合成器 / 鼠标手测已由用户 2026-12-21 确认通过（LAP 也注入过）。
- `Layout::shrink_text` 字号自适应未接（libliui 侧能力确认后前端可加，最小尺寸仍 1024×680）。
- 历史 / 存档导入导出是固定文件名（`qimen-history.json` / `chart.qimen`），没有文件选择框。
- 时间字段是「值 + ▾」chip，选项面板是居中弹层（不是贴字段的 popover）。
- D 组 libliui 缺口（需框架侧）：任意字体族 / 每 glyph face、毛玻璃、更多 ui 控件；
  自动动画时钟已在 B-741 补齐（前端第 75 轮接入）。
- 坑（前车之鉴，详见 HANDOVER §6）：`act` 返回 ok ≠ 生效；LAP 截图可能滞后（以
  `observe.snapshot` 为准）；多实例别共用 `--agency` socket；LAP 下动画时钟是 World 时间；
  **agency 泵此前每 16ms 无脑 `post(agency_tick)` 会饿死主循环（帧 / 窗口事件 / 退出）——
  第 66 轮改成同一时刻最多挂一个 tick（`agency_tick_pending`）+ 退出先 `stopping` 停泵**，
  改这块代码时别退回旧写法。

## 7. 文档地图

| 文档 | 内容 |
|---|---|
| [README.md](../README.md) | 界面、构建、节点 id、LAP、验证入口 |
| [HANDOVER.md](HANDOVER.md) | 交接心得：边界、坑、后端待办、逐轮交接（§13 第 65 轮、§14 第 66 轮） |
| [DEVLOG.md](DEVLOG.md) | 每轮做了什么 / 怎么验证 / 踩到什么（到第 66 轮） |
| [QT-PARITY-AUDIT.md](QT-PARITY-AUDIT.md) | Qt 对照与 A/B/C/D 缺口状态（§10 为第 66 轮） |
| [FRAMEWORK-NOTES.md](FRAMEWORK-NOTES.md) | 巽为风 / LAP 能力边界与缺口清单 |
| [USAGE-NOTES.md](USAGE-NOTES.md) | 仍然有效的问题与结论 |
| [AGENTS.md](../AGENTS.md) | 项目记忆：用户决定、环境、踩坑 |
