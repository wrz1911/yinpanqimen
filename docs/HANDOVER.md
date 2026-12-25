# 交接心得：yinpanqimen（前端 → 后端；后端同时接手前端）

> **2026-12-25 定位说明**：本文是历史交接心得，文中的“前端 / 后端”仅指界面层与
> 领域库职责。yinpanqimen 现在是基于主线 libliui 的完整应用程序，界面与 libqimen
> 已经连接；正式定位见 [`../README.md`](../README.md)，分层见 libliui 的
> `docs/APP-LAYERING.md`。

> 2026-12-22 的当前 UI 状态、山向 13 盘静态副盘与心盘弹层改动见
> [HANDOVER-2026-12-22.md](HANDOVER-2026-12-22.md)。本页是更早的架构与接口总览；
> 两处冲突时，以较新的交接记录和最近提交为准。
>
> 第 1–77 轮全部完成（libliui 采用、后端 MVP、前端 UI 与收尾、后端 68–77 轮、前端接
> B3/B4 面板）。所有已完成 / 历史文档都已归档在 [history/](history/README.md)（含
> [DEVLOG](history/DEVLOG.md)、[QT-PARITY-AUDIT](history/QT-PARITY-AUDIT.md)、
> [FRAMEWORK-NOTES](history/FRAMEWORK-NOTES.md)、[USAGE-NOTES](history/USAGE-NOTES.md)、
> 逐轮交接）。**第 78 轮起后端同时接手前端**，完整操作手册见
> [BACKEND-HANDOFF.md](BACKEND-HANDOFF.md)；本页是交接心得与坑。

这一页写给接手的人（或 Agent）：现在是什么状态、边界在哪、你还要做什么、
libliui 那边还欠着什么、哪些地方最容易踩坑。细节不重复抄，指向
[history/USAGE-NOTES.md](history/USAGE-NOTES.md)（仍然有效的问题与结论）、
[history/](history/README.md) 与源码。

## 0. 一页纸

| 项 | 现状 |
|---|---|
| 界面 | 六种盘型、顶部信息区、九宫、盘外带、工具列、右栏卡片、术语弹层、心盘布盘编辑器（Qt 式五组按钮行）、移星换斗、命理下钻（大运 / 流年 / 流月 / 流日 / 流时；右栏表格点选，出生时间仅顶栏）、命理与穿壬参数、主题切换、设置弹层、历史弹层（搜索 + 分页）、Mini 模式（隐藏左右栏）、圆角窗口与外框阴影——都画完了 |
| 交互 | 鼠标 / 键盘 / 滚轮 / 文本输入（IME 锚点）/ LAP 注入；悬停（含胶囊 fill_mix）、按压、选中、弹层进出场、盘型切换交叉淡化都有过渡；小窗口字号自适应（1100×720 / 1024×680 诊断归零）；HTTP 历史操作异步化；Mini 可双击中宫或点工具栏按钮切换 |
| 验证 | `--selftest` 99 行 ok（含 29 项场景诊断）、`scripts/lap_smoke.py` 74 项、`persistence/font/remote/async/settings/last_state/xinpan_persist/auth/atspi/lap_events smoke`、`probe mingli|xinpan|terms|history|popups|golden`、headless 性能基准、`--stats` 逐帧耗时；LAP `time.control` 暂停 / step 实测过 |
| 边界 | 前端只做"画"和"把输入翻译成意图"；排盘、规则在后端；存盘 / 历史有本地 `HistoryStore` 与 HTTP + SQLite 实现 |
| 待办与归属 | **完整清单（后端剩余、libliui 缺口、前端可选、未验证项）见 [BACKEND-HANDOFF.md](BACKEND-HANDOFF.md)**（第 78 轮重写：后端同时接手前端；含待办归属、代码地图、改动流程）。本页 §4 只留后端业务待办要点 |
| libliui 改动 | 第 17 轮：`move` / `show_menu` / `set_transparent`（`be8f273`）；第 21–56 轮采用 libliui B-703…B-737，逐轮记录在 [history/](history/README.md)（总表 [LIBLIUI-2026-12-21.md](history/LIBLIUI-2026-12-21.md)） |
| 最大的坑 | `act` 返回 ok ≠ 生效；LAP 截图可能滞后；实例别共用 socket 路径；LAP 开启后动画时钟是 World 时间 |

## 1. 先跑通（十分钟）

```sh
./scripts/build-deps.sh                      # tyme4cpp + libqimen → _prefix（C++26 / GCC 16）
cmake -S . -B build -G Ninja && cmake --build build -j 8   # Clang 23，C++26 硬基线

export WAYLAND_DISPLAY=wayland-1 XDG_RUNTIME_DIR=/run/user/1000   # shell 不继承图形会话变量
./build/yinpanqimen --selftest --quit-after-ms 25000     # 期望：selftest PASS
python3 scripts/lap_smoke.py                              # 期望：全部通过（约 10 s）
./build/yinpanqimen --pan 1 --select 4 --screenshot /tmp/out.png --quit-after-ms 8000
```

- 编译标准不够会在第一行报错（`src/baseline.hpp` 被强制包含进每个翻译单元）。
- libliui 没有安装到系统，CMake 手工声明 imported target，只读引用
  `~/jing/libliui/include` 与它 `build/` 下的 `.so`。libliui 哪天安装了，再换成
  `find_package`。
- HTTP 历史后端需要系统 libcurl（CMake `find_package(CURL REQUIRED)`）。
- 依赖 libqimen / tyme4cpp 用 GCC 16 构建，本项目用 Clang 23 链接：已验证可行。
  不要 include `qimen/reflect.h`（它要真正的 reflection，Clang 下编不过）。

## 2. 边界：谁做什么

| 前端（已完成） | 后端（待接手） |
|---|---|
| `build_scene(view, chart)` 纯函数：只写作者值 | 排盘：`ChartSource::fetch` 产出 `qimen::ChartData` |
| 命中 → `Intent`（19 种） | 响应意图：`IntentSink`，现在是 mock |
| 术语弹层的壳、进场 / 离场 | 释义内容：`TermSource::lookup` |
| 显式视图状态 `ViewState`（此刻长什么样） | 业务状态、会话、持久化 |
| 过渡动画、主题、窗口装饰 | —— |

`src/main.cpp` 里的 sink 是演示用 mock：收到意图只改 `ViewState`、不含业务；
`activate` 的存盘 / 导出 / 历史接到本地 `HistoryStore`；其余动作仍只改
`ViewState`。`window_control` 不走 sink，
由宿主直接调窗口接口。

## 3. 三个接口

### `ChartSource`（`src/backend.hpp`）

```cpp
virtual std::expected<qimen::ChartData, std::string>
fetch(const qimen::ChartDataOptions &options, int jinkou_difen = -1) = 0;
```

- 只在 `request_key()` 变化时调用（盘型、时间、自选局、山向 / 穿壬 / 命理参数、
  姓名、性别、金口诀地分）。`request_key` 的字段就是"一次排盘请求的全部身份"。
- 默认实现包 `qimen::create_chart_data`；时盘直接起金口诀，心盘只借 `ChartData::jin_kou`，刻盘不再附带。
- **它在主线程上、帧回调或输入处理里被调用**。慢的排盘会卡住那一帧；真要慢，得
  挪到工作线程，并给 `ViewState` 加一个"加载中"状态（现在没有）。
- libqimen 的五个坑（USAGE-NOTES Q-01…Q-05）：
  - `PalaceData` 的四维字 / 人八神 / 地八神 / 长生工厂**不填**，要从
    `ChartData::xuan_nv_corners` / `human_deities` / `earth_deities` 取，长生用
    `changsheng::for_stem`；
  - 心盘 `palaces` 为空，原盘在 `background_palaces`；
  - 没有公开的"单字 → 五行"查询，`src/palette.hpp` 的映射只用于着色；
  - 无时区、无真太阳时换算；本应用直接用输入的时辰 / 本地时间。`now_year` 默认 2026，**必须显式传**；`custom_ju` 必须配
    `custom_ju_yinyang`；
  - `content::*` 表的键是显示名（八神 / 九星 / 八门要先换全名）。

### `TermSource`（`src/terms.hpp`）

`lookup(key)`，键形如 `shen:符` / `xing:任` / `men:杜` / `gan:己` / `gong:4` /
`stage:旺衰` / `geju:乙丙` / `shi_shen:食神` / `na_yin:海中金` / `shen_sha:天乙贵人` /
`wu_cheng:shen:值符` / `help:<name>`（`xuannv` / `jinkou`）。`TermEntry` 同时给 `blocks`
（段落 / 编号 / 间隔）供前端结构化排版。默认实现查 libqimen 的 content 表，`help:` 读
`assets/help/<name>.txt`（`#` 一级标题、`##` 小节）。宫内符号、详情里的值、
"宫位详解"、工具列玄女按钮的右键都发 `show_term`。

### `IntentSink`（`src/intent.hpp`）

19 种 `Kind`，每种的 `target` / `value` 含义写在头文件的注释里。改枚举时注意：

- `switch` 的 `case` 里声明变量要带花括号（踩过两次，P-21 / P-47）；
- 鼠标点击与 LAP 的 `invoke` 共用 `dispatch_target()`，新节点要在那里加分支
  ——命理步进器漏了一次，鼠标点它一直没反应（P-57）。

## 4. 后端待办（建议顺序）

1. **历史服务生产化剩余项**。第 62 轮已补元数据（title/note/favorite）、盘型过滤、
   `update_meta` / `clear` / 历史 JSON 导入导出 / `.qimen` 存档、`save_unique` 去重与
   50 条 trim；第 69 轮加日期范围过滤（`from`/`to`，本地 + HTTP）；第 70 轮加
   `updated_at` / `since` 增量查询、HTTP 唯一签名 upsert、离线 outbox（传输失败入队，
   下次请求 flush）和本地历史写文件锁；第 75 轮删除写 tombstone（`since` 返回
   `removed`）、outbox 5s 后台重试、断线时列表 / 打开历史回退内存缓存。仍缺真正的
   多端字段级合并与多写者读一致性；离线写入失败仍先回报调用方。前端历史 UI 已有
   元数据/筛选/清空/导出导入/存档及日期范围；**多用户隔离 / 多租户不做**：用户明确
   这是单用户排盘程序。
2. **释义/详解**。第 62 轮已扩展 `TermSource`（geju / wu_cheng / shi_shen /
   na_yin / shen_sha / blocks / help:jinkou）；前端第 64 / 66 轮已接完整详解、十神/纳音/
   神煞点击。`xuannv.txt` / `jinkou.txt` 按用户 2026-12-21 决定使用 Qt 原文，视为完成。
3. **Mini 模式**。契约 `src/mini_mode.hpp` + 前端界面（第 58 轮）都已就位；双击中宫 /
   工具栏按钮切换已用 LAP 注入验证（第 59 轮）；**用户 2026-12-21 已在真实合成器上
   手测双击 / 切换 / 还原，没有问题，手测项关闭**。剩下只有可选的右键菜单 / 命令入口。
4. **桌面服务**：第 69 轮已加单实例激活（`state_dir/instance.sock`）；第 75 轮转发
   `XDG_ACTIVATION_TOKEN`，KWin 实测未最小化可激活、最小化时需桌面启动 token；窗口
   尺寸恢复已有 `window.json`；普通命令行参数转发仍缺。
5. **时间口径**：用户明确**不做真太阳时 / 时区换算**，直接用输入的时辰 / 本地时间；
   不要再排进待办。
6. **命理「大运 · 流年」列式表格（B3，2026-12-21 用户决定交后端）**。**第 68 轮
   已完成**：libqimen `analysis/mingli_table.h`（`MingLiTable` / `MingLiTableColumn` /
   `MingLiTableYear`，`build_mingli_table`）+ `MingLiSource::table`；列 = 小运 + 最多
   9 步大运，每列挂流年（年份 / 干支 / 年龄 / 十神 / 神煞）与选中列/年。前端第 71 轮
   已按模型改成列式表格（第 71 轮；随后第 77 轮又由 `MingLiPanel` 五表取代，见
   [HANDOVER-ROUNDS-60-77.md](history/HANDOVER-ROUNDS-60-77.md)）。
7. **命理右栏格式化面板（B4，2026-12-21）**。第 76 轮 libqimen 新增 `MingLiPanel`
   （主表 / 大运·流年 / 流月 / 流日 / 流时，语义色/字号/链接/选中态/跨度）与
   `build_mingli_panel`；`MingLiSource::panel` 已在 app 暴露；**前端已在第 77 轮接上
   五表渲染（见 [HANDOVER-ROUNDS-60-77.md](history/HANDOVER-ROUNDS-60-77.md)），不再是待办**。
   不复用 Markdown 作为表格协议；libliui B-742 的公共轻量 Markdown 留给说明文本。
8. **B 组其余决定记事**：B1 左栏线稿图标、B2 右栏页签 + 折叠箭头（我们的实现）、
   B4 配色按 Qt 口径、B5 顶部时间改下拉（A12 随之完成）、B6 主题保留我们的——均已在
   第 65 轮落地，见 [HANDOVER-ROUNDS-60-77.md](history/HANDOVER-ROUNDS-60-77.md)。

第 61 轮完成心盘 overlay 跨启动与命理完整日期 / 流时选中；第 62 轮完成
[QT-PARITY-AUDIT.md](history/QT-PARITY-AUDIT.md) 的第 1~4 项后端接口（术语、历史服务、
心盘 / 金口诀、命理字段）。前端 UI 仍按巽为风自行重画。

## 5. libliui 侧：三个新接口（已提交 `be8f273`）

应用默认的客户端装饰（圆角窗口 + 外框阴影 + 窗口按钮）依赖三个新公开接口。
改动已提交到 `~/jing/libliui`（`be8f273`，`feat(core): 公开窗口移动、窗口菜单与透明输出`）
并推送到 `wrz1911/libliui` 的 `main`：

| 接口 | 作用 | 位置 |
|---|---|---|
| `libliui_core_window_move` | 交互式拖动（`xdg_toplevel.move`） | `src/core/window.cpp` |
| `libliui_core_window_show_menu(window, x, y)` | 合成器窗口菜单，入参是内容坐标 | 同上 |
| `libliui_core_window_set_transparent(window, bool)` | 帧清屏从 `{0,0,0,1}` 改成 `{0,0,0,0}`；默认仍不透明 | `src/core/window.cpp` 附近 |

- `minimize()` / `toggle_maximize()` 公开 API 里本来就有。
- C++ 封装在 `include/libliui/core/window.hpp`；`src/core/internal.hpp` 加了一个
  `transparent` 字段；两份 ABI 快照与 `docs/LLM-API-INDEX.md` 已同步。
- 已验证：libliui 重建通过；ABI 相关测试 13/13；帧探针里边距区像素 alpha 随阴影
  衰减（`-6px` 处 34、`-14px` 处 8、`-27px` 处 1）。
- 背景与 lyren 的做法见 [history/USAGE-NOTES-RESOLVED.md](history/USAGE-NOTES-RESOLVED.md) 的 L-08 一节。

> 逐轮采用记录：第 21–43 轮在
> [history/HANDOVER-ROUNDS-21-43.md](history/HANDOVER-ROUNDS-21-43.md)，
> 第 44–59 轮在
> [history/HANDOVER-ROUNDS-44-59.md](history/HANDOVER-ROUNDS-44-59.md)；
> 总表见 [history/LIBLIUI-2026-12-21.md](history/LIBLIUI-2026-12-21.md)。

## 6. 接手时最容易踩的坑

| 坑 | 一句话 | 条目 |
|---|---|---|
| `act` ok ≠ 生效 | LAP 验证要断言**效果**（值变没变、节点在不在），不能只看返回 | P-57 |
| 回调装配时机 | 所有 `Window::Callbacks` 字段要在 `Window::create` 之前设好，否则没注册上 | P-43 |
| key 名要自己解析 | `input.inject` 允许给 xkbcommon 的 keysym 名，宿主得用 `xkb_keysym_from_name` 转成数值 | P-44 |
| 输入后同步 World | 注入 pointer / key / text 之后要 `refresh_world()`，否则紧跟的快照是上一帧 | P-58 |
| configure 后请求一帧 | 窗口状态回调里只重建 Scene 不够，不请求帧就不 ack、不改 surface 几何 | P-59 |
| 截图慢在客户端 | 旧值 3.5–4 s；B-712 优化透明窗口 PNG 编码后未重测；判断状态仍优先 `observe.snapshot` | P-60 |
| socket 路径 | 两个实例别共用同一个 `--agency` 路径，先退出的会把路径删掉 | P-61 |
| `faint` 不是淡底色 | 它是文字 42%；悬停 / 按下底色用 `hover`（5%）/ `press`（9%） | P-50 |
| 弹簧条目 | 收敛到非零的条目要留着（Scene 读它的值），目标全为 0 且收敛才能删 | P-53 |
| 截图 / 自测不做过渡 | 否则截到中间态；纯动画帧只推进通道并重新 solve、不重建 Scene（约 1.8 ms） | P-54 / P-55 |
| 透明窗口 | 窗口 surface 默认不透明；圆角与外框阴影依赖 `set_transparent` | L-08（已归档） |
| LAP 捕获代次 | 本应用 `agency_frame_snapshot.hpp` 已回填 `frame_generation`（第 44 轮）；捕获仍是上一帧，验证视觉变化照旧 | history/LIBLIUI-2026-12-21.md |
| LAP 动画时钟 | 开启 LAP 后动画走 World 时间；暂停时帧里不自循环，host tick 在 step / 暂停切换时要帧 | [第 44 轮](history/HANDOVER-ROUNDS-44-59.md) |
| 盘型交叉淡化 | 旧盘副本 `board.prev.*` 不参与命中与 World（`interactive_id` 返回空）；截图 / 自测不触发 | [第 44 轮](history/HANDOVER-ROUNDS-44-59.md) |
| 缩略图尺寸 | 移星换斗 / 山向副盘用 `Fill + aspect = 1`（以前固定 56px，小窗口溢出） | [第 44 轮](history/HANDOVER-ROUNDS-44-59.md) |
| ui 控件 | 工具栏功能按钮都是 `Kind::ui` chip（UiRegistry 回调在 `leaves.cpp`，id 不变） | [第 44 轮](history/HANDOVER-ROUNDS-44-59.md) |
| 紧凑布局的高度 | `compact()` = 宽 < 1180 **或高 < 740**；Mini 默认 680×680，普通启动默认进入 Mini 时盘 | [第 58 轮](history/HANDOVER-ROUNDS-44-59.md) |
| Mini 的窗口 | 普通启动默认 Mini 680×680、时盘；进入 Mini 缩到 680×680、退出恢复完整窗口（截图 / 自测不动窗口） | [第 58 轮](history/HANDOVER-ROUNDS-44-59.md) |
| 流日重号 | 第 61 轮起按 `MingLiDayView::selected_day_index` 消歧，前端节点用完整索引；旧“只第一次可点”的规避已移除 | [第 61 轮](history/HANDOVER-ROUNDS-60-77.md) |
| golden 更新 | `yinpanqimen_probe golden` 比 `tests/golden/layout.json`；有意改结构后 `--write` 更新，探针主题要带 `brand` 自定义色 | [第 59 轮](history/HANDOVER-ROUNDS-44-59.md) |
| 巽为风边界 | 22 个语义色（可覆盖）、9 个 TextRole、字体族限于五族 + alternate 两角色；`custom` 节点两个轴都要显式尺寸；`row` 的 Fill 是"剩余空间"不是铺满 | AGENTS.md |
| agency 泵饿死主循环 | 每 16ms 无条件 `post(agency_tick)`：tick 慢于 16ms 时主循环 `process_posts` 排不空，帧 / 窗口事件全被饿死（术语淡出不完成、Mini 还原不动、最大化不动、退出卡住）。同一时刻最多挂一个 tick（`agency_tick_pending`）+ 退出先置 `stopping` 停泵 | [第 66 轮](history/HANDOVER-ROUNDS-60-77.md) |
| 帧内 solve 别传长期 LayoutCache（已修 B-740） | 第 72 轮发现 libliui 缓存 key 不含动画通道值，Scene 不重建只推进 `scene.animations` 时会复用旧 `ResolvedStyle`（`board.fade` 卡 0.885 → 真实启动盘面发灰）；当时前端帧内 solve 传 `nullptr` 规避。第 74 轮 libliui B-740 把引用通道当前值纳入 key，前端恢复 `&layout_cache`；`--stats` 616 entries / 210 hits、盘面 min L≈8 | [第 72 / 74 轮](history/HANDOVER-ROUNDS-60-77.md) |

## 7. 没验证过的

- 最小化、工具栏空白处拖动、窗口菜单：与已验证的三个按钮同一条代码路径，但没有
  自动化验证。
- 真实 IME：只验证了注入文本与候选窗锚点。
- 触屏 / 平板输入；scale ≠ 1.5 的会话。
- 暗色主题只截了时盘一张。
- AT-SPI：只验证了 host 起来后 `atspi_available == true` 与 `scripts/atspi_smoke.py`；
  没用读屏软件做端到端，也没验证无总线降级。
- Mini：双击中宫 / 工具栏按钮用 LAP 注入验证；**真实合成器上用户 2026-12-21 已手测
  通过，不再列为未验证项**。
- 交叉淡化没截到中间态截图（只有日志 + 冒烟）。
- TLS 历史服务：第 75 轮由 `scripts/tls_history_smoke.py` 覆盖自签 CA、错误 CA 拒绝与
  应用存盘（仅本机自签，不代替公网 CA）。
- 历史删除 tombstone / 后台 outbox 重试 / 离线读缓存已于第 75 轮实现；仍缺真正多端
  字段级合并与多写者读一致性。
- C1 在 KWin 上：未最小化激活成功；最小化且没有桌面启动 token 时不会恢复（需要合成器
  activation token 或桌面启动器注入的 `XDG_ACTIVATION_TOKEN`）。
- `xun_json` 工具面未验证；ASan/UBSan 第 75 轮重测通过（ASAN detect_leaks=0，Wayland 会话）。

## 8. 文档地图

**已完成 / 历史文档统一归档在 [history/](history/README.md)**；上一级只保留当前有效的
文档：README、AGENTS、HANDOVER、BACKEND-HANDOFF。

| 文档 | 内容 |
|---|---|
| [BACKEND-HANDOFF.md](BACKEND-HANDOFF.md) | **全栈交接书（第 78 轮重写）**：后端同时接手前端时的现状、待办与归属、代码地图、改动流程、接口约定、验证基线、明确不做 |
| [README.md](../README.md) | 界面结构、构建、接口、稳定节点 id、LAP、验证 |
| [AGENTS.md](../AGENTS.md) | 项目记忆：用户决定、环境、巽为风能力边界、坑、libqimen 要点 |
| [history/README.md](history/README.md) | 历史归档索引（所有已完成文档与逐轮记录） |
| [history/USAGE-NOTES.md](history/USAGE-NOTES.md) | 仍然有效的问题与结论（按轮次；已修条目在 history/） |
| [history/DEVLOG.md](history/DEVLOG.md) | 每轮做了什么、怎么验证的、踩到什么（第 1–77 轮） |
| [history/FRAMEWORK-NOTES.md](history/FRAMEWORK-NOTES.md) | 对巽为风 / libliui / LAP 的看法与缺口清单 |
| [history/QT-PARITY-AUDIT.md](history/QT-PARITY-AUDIT.md) | Qt 版 / libqimen 与新前端的功能差距、可下沉后端的接口清单 |
| [history/HANDOVER-ROUNDS-60-77.md](history/HANDOVER-ROUNDS-60-77.md) | 本文件原 §9–§23 的逐轮记录（第 60–77 轮） |
| [history/AGENTS-ROUNDS-60-77.md](history/AGENTS-ROUNDS-60-77.md) | AGENTS 第 64–77 轮逐轮小节（原「第 X 轮」各节） |

> 第 60–77 轮的逐轮记录已归档到
> [HANDOVER-ROUNDS-60-77.md](history/HANDOVER-ROUNDS-60-77.md)。
