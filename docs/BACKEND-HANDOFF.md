# 交接书：yinpanqimen（全栈 · 后端同时接手前端）

> **2026-12-25 定位说明**：本文是历史上按“界面层（前端）/ 领域库（后端）”分工写成
> 的交接记录。今天 yinpanqimen 是基于主线 libliui 的完整应用程序，界面与独立领域库
> libqimen 已经连接；正式定位见 [`../README.md`](../README.md)，分层规范见
> libliui 的 `docs/APP-LAYERING.md`。下文的“前端 / 后端”仅指职责层。

> 2026-12-21，第 78 轮。后端此前已完成第 68–77 轮（B3/B4/C1/C2/C3、libliui 缓存与
> 自动时钟接入等），**从本轮起后端同时接手前端任务**。本文是唯一操作手册：现状、
> 待办归属、代码地图、改动流程、接口与持久化约定、验证基线、坑速查、文档地图。
>
> 所有**已完成 / 历史文档**已归档在 [`history/`](history/README.md)（索引
> [history/README.md](history/README.md)）；上一级只保留当前有效文档：
> [`../README.md`](../README.md)、[`../AGENTS.md`](../AGENTS.md)、
> [`HANDOVER.md`](HANDOVER.md) 与本文。

## 0. 一句话

- **功能状态**：Qt 差距扫描的 A 组 16 项 + B 组按用户决定 6 项全部落地；后端第 68–77 轮
  也都接完（B3 列式表格、B4 命理面板模型、C1 单实例 + token、C2 日期/增量/唯一签名/
  tombstone/后台 outbox/离线读缓存/本地写锁、C3 文案、libliui B-740 缓存修复与 B-741
  自动时钟接入、TLS smoke、ASan/UBSan）；前端第 71 轮接列式表、第 77 轮按 `MingLiPanel`
  重画右栏命理页。**前端已无纯前端缺口**，剩下的都是增量 / 收紧项（见 §4）。
- **仓库**（都在本机 `~/jing/`，以 `git log` 最新为准）：
  - 本仓库 `~/jing/yinpanqimen`（GitHub `wrz1911/yinpanqimen`，分支 `main`）——Clang 23、
    C++26、libliui 巽为风前端（**不算轻量：src + tools 约 15.7k 行**，`src/main.cpp`
    约 5.2k 行、`src/scene.cpp` 约 3.7k 行、`src/leaves.cpp` 约 1.1k 行）。
  - `~/jing/libqimen`——领域库（后端 owned；第 76 轮后 HEAD `363cfde`，含
    `mingli_panel.h` / `mingli_table.h` / `mingli_view.h`）。
  - `~/jing/libliui`——框架（**巽为风 / libliui 侧，只读引用，用户此前明确不改源码**；
    第 77 轮附近 HEAD `cbd8557`，含 B-740 LayoutCache 修复、B-741 自动动画时钟、
    B-742 / B-743 公共轻量 Markdown）。
- **验证基线（第 84 轮实测）**：

| 项 | 期望 |
|---|---|
| `./build/yinpanqimen --selftest --quit-after-ms 30000` | `selftest PASS`；99 行 ok（含 29 项场景诊断）；末尾 `rendered N frame(s)` |
| `python3 scripts/lap_smoke.py` | **74 项 PASS**（约 10 s） |
| `./build/yinpanqimen_probe golden` | `golden probe passed: tests/golden/layout.json (18 cases)`，3 档尺寸诊断全空 |
| `probe popups` / `probe mingli` | `popup layout probe passed`；mingli 行含 `panel_tables=5 panel_cells=205 panel_runs=372 table_columns=10 table_years=96` |
| `probe terms` / `history` / `xinpan` / `bench` / `fill` / `align` / `app` | 通过（tail 看输出） |
| 13 个 smoke（不含 lap_smoke） | persistence / settings / last_state / xinpan_persist / font_history / remote_history / auth_history / async_history / offline_outbox / single_instance / tls_history / atspi / lap_events 全过 |
| libliui 全量 ctest | 第 75 轮时 160 项；以当前为准 |
| libqimen ctest | 3 项（含 ABI 文档与面板单测） |

## 1. 你的角色与边界

| 前端 owned（`src/` 中） | 后端 owned（`src/` 中 + libqimen） |
|---|---|
| `main.cpp`、`scene.{cpp,hpp}`、`leaves.{cpp,hpp}`、`view.hpp`、`palette.hpp`、`motion.hpp`、`png.hpp`、`baseline.hpp`、`agency*.{hpp,cpp}`、`tools/*`、`scripts/*`、`tests/golden/`、README / AGENTS / HANDOVER / 本文 / `docs/history/` | `backend.hpp`、`history.{hpp,cpp}`、`history_http.{hpp,cpp}`、`terms.{hpp,cpp}`、`instance.{hpp,cpp}`、`mini_mode.hpp`、`intent.hpp`、`assets/help/*`；`~/jing/libqimen` 全部 |

**分工原则**（别破）：前端只负责"画"和"把输入翻译成意图"（`ViewState` 是显式输入，
`build_scene(view, chart)` 是纯函数，只写作者值）；排盘、规则、业务状态与持久化在后端
接口后面（`ChartSource` / `TermSource` / `MingLiSource` / `XinPanSource` /
`HistorySource` 的默认实现直接包 libqimen / 本地文件 / HTTP）。`IntentSink`（19 种
`Intent::Kind`）是前端 → 后端的意图通道；`dispatch_target()` 把节点 id 翻译成 `Intent`，
鼠标与 LAP `invoke` 共用同一条路。

**用户决定（别再排进待办）**：不做真太阳时 / 时区换算（按输入的时辰 / 本地时间）；
多用户 / 多租户不做（单用户排盘程序）；主题选项保留我们现有浅色 / 深色 / contrast +
`--accent` / `--brand` / `--theme-file`（不改成 Qt 三选）；Mini 真实合成器手测用户已测
通过（2026-12-21，双击中宫 / 切换 / 还原正常）；B1 左栏线稿图标、B2 右栏页签 + 折叠
（我们实现）、B4 配色按 Qt 口径、B5 顶部时间下拉、B6 主题保留我们的——均已落地；
**libliui 源码不改**（要改先问用户）。

**用户偏好**：Arch 原生 Linux / Wayland（`WAYLAND_DISPLAY=wayland-1
XDG_RUNTIME_DIR=/run/user/1000`，shell 不继承图形会话变量，每条命令要显式给）；
C++26 硬基线（Clang 23、`-O3 -march=native`）；中文回复与文档；每轮做完：构建 →
selftest → lap_smoke → probe golden（有意改结构先确认 0 诊断再 `--write`）→ 其余探针
→ 13 个 smoke → 文档 → 中文 commit → `git push origin main` → `git status` 干净。
`docs/history/` 只做归档：不改历史内容（相对链接维护除外），新归档文件要登记到
`docs/history/README.md`。

## 2. 先跑通（十分钟）

```sh
cd ~/jing/yinpanqimen

# 领域依赖 → 项目内前缀（tyme4cpp + libqimen → _prefix，GCC 16 构建）
./scripts/build-deps.sh
# 本项目（Clang 23；C++26 硬基线；libliui 是手工 imported target）
cmake -S . -B build -G Ninja && cmake --build build -j 8

export WAYLAND_DISPLAY=wayland-1 XDG_RUNTIME_DIR=/run/user/1000
./build/yinpanqimen --selftest --quit-after-ms 30000    # 期望 selftest PASS（99 行 ok / 29 诊断）
python3 scripts/lap_smoke.py                            # 期望 74 项 PASS
./build/yinpanqimen --pan 1 --select 4 --screenshot /tmp/out.png --quit-after-ms 8000
./build/yinpanqimen_probe golden                        # 期望 golden probe passed (18 cases)
```

- 若编译找不到 `qimen/analysis/mingli_panel.h` 等新头文件：先跑 `scripts/build-deps.sh`
  重建 libqimen 到 `_prefix`。
- libqimen / tyme4cpp 用 GCC 16（`-freflection -fcontracts`）构建，本项目用 Clang 23
  链接；**不要 include `qimen/reflect.h`**（Clang 编不过）。
- libliui 没有安装到系统、build 树里也没有 `libliuiTargets.cmake`：CMakeLists 手工声明
  imported target，只读引用 `~/jing/libliui/include` 与 `~/jing/libliui/build/` 下的
  `liblibliui_{ui,core}.so`。HTTP 历史要系统 libcurl（`find_package(CURL REQUIRED)`）。
- 窗口捕获是预乘 BGRA8、物理像素（scale 1.5 → 1440×900 逻辑 = 2160×1350）。

## 3. 验证矩阵（每轮都跑，别省）

```sh
cmake --build build -j 8
export WAYLAND_DISPLAY=wayland-1 XDG_RUNTIME_DIR=/run/user/1000
./build/yinpanqimen --selftest --quit-after-ms 30000 | grep -E "FAIL|selftest (PASS|FAIL)"
python3 scripts/lap_smoke.py
./build/yinpanqimen_probe golden --write      # 只在意结构改动后；先跑不带 --write 看 0 诊断
./build/yinpanqimen_probe golden; ./build/yinpanqimen_probe popups; ./build/yinpanqimen_probe mingli
for s in persistence settings last_state xinpan_persist font_history remote_history \
         auth_history async_history offline_outbox single_instance tls_history atspi; do
  python3 scripts/${s}_smoke.py || echo "FAIL $s"
done
python3 scripts/lap_events.py || echo "FAIL lap_events"
```

- `scripts/` 现有 14 个脚本（13 个 smoke + `lap_smoke.py`），另有 `history_server.py`
  （HTTP + SQLite 参考服务）与 `build-deps.sh`。
- selftest 里有多个「场景诊断」状态（history / mingli / term / detail / settings /
  about 等），跑 1440×900 / 1100×720 / 1024×680 三档断言 `diagnostics` 为空；新增弹层 /
  页面状态要加进这些诊断状态，否则不算通过。
- `--stats` 打每帧 solve/draw 耗时与 layout cache 统计；`--screenshot` 走静态路径
  （`animate=false`、不参与单实例、不恢复 `window.json`），所以在它看不到动画 /
  单实例 / LAP 注入相关的东西——要用 LAP 实时截图或看 stderr。
- 独立验证 libliui：`cd ~/jing/libliui && cmake --build build -j 8 && ctest --test-dir build`；
  libqimen：`cd ~/jing/libqimen && ... ctest`。

## 4. 当前待办（按归属）

### 后端（业务）

1. **C2 历史服务**：本地 `HistoryStore` 与 HTTP 都已具备元数据（title/note/favorite）、
   盘型过滤、`HistoryListQuery.from/to` 日期范围、`since` 增量（含 `removed` tombstone）、
   `unique=1` 唯一签名 upsert、持久化 outbox + 5s 后台重试、断线读缓存回退、本地写
   `flock`、原子 rename、损坏 JSON 跳过。**仍缺**：真正的多端字段级合并、多写者读
   一致性；离线写失败仍先回报调用方；TLS 只由 `tls_history_smoke.py` 覆盖本机自签 CA
   （未验公网 CA）。
2. **C1 单实例 / 桌面激活**：`state_dir/instance.sock` 首实例监听，第二实例发
   activate 后退出，主实例 `window->request_activation(token)`（`XDG_ACTIVATION_TOKEN`
   已转发），激活请求在主循环任务里处理（最小化时也能收到）；KWin 实测未最小化激活
   成功。**仍缺**：第二实例普通命令行参数转发；最小化且无桌面启动 token 时不恢复
   （Wayland 无 unminimize 请求，需桌面启动器注入 token / 合成器侧支持）。
3. **C3 内容**：`TermSource` 键 `shi_shen:` / `na_yin:` / `shen_sha:` / `wu_cheng:*` /
   `geju:` / `gong:` / `stage:` / `help:` 都已在前端接上；`xuannv.txt` / `jinkou.txt`
   按用户决定用 Qt 原文，视为完成；其余 content 键按前端反馈 / 需要补
   （`TermEntry.blocks` 结构已支持结构化段落）。
4. 其它小项：多端冲突 / 合并的 UI 侧表现（若做后端合并，前端历史 UI 也要给提示）；
   `history_server.py` 参考服务与真实部署差异。

### libliui / 巽为风（属框架侧；要改需用户同意，否则只记缺口）

- `Layout::shrink_text` 已接入固定高度按钮 / 胶囊文字（`bounded_label`）；1100×720 /
  1024×680 诊断仍归零。最小尺寸仍是 1024×680；`shrink_text` 只按高度收缩，宽度溢出
  （例如 900×600 的宫格干字列）不在它的能力内。
- **字重 / bold**：`Style` / `TextSpan` 没有字重 token；`MingLiPanel` 的 `bold` 字段
  前端目前不单独表达（用 tone / selected 颜色体现）。要做粗体需要 libliui 加字重能力
  （或每 glyph face 选择），前端在 `scene.cpp::mingli_panel_text` 里加映射即可。
- 更多 `Kind::ui` 控件；毛玻璃（backdrop 模糊）；任意字体族 / 每 glyph face；
  `xun_json` 工具面未验证；公共轻量 Markdown（B-742）无斜体 / HTML / 引用式链接 / 转义，
  只适合说明文本（yinpanqimen 目前不依赖它）。

### 前端（可选 / 低优先）

- 无待办。Mini **只**用工具栏按钮和左键双击中宫（用户 2026-12-21 决定不再加右键
  菜单 / 命令入口）；A 组 16 项、B 组决定、后端 68–77 轮接口消费、B3/B4 面板、
  `shrink_text` 接入均已完成。

### 没验证过的（详见 [HANDOVER.md](HANDOVER.md) §7）

最小化 / 工具栏空白拖动 / 窗口菜单的自动化；真实 IME；触屏 / 平板；scale ≠ 1.5；
暗色只截了时盘一张；AT-SPI 端到端与无总线降级；交叉淡化中间态截图；C1 最小化场景；
TLS 公网 CA；`xun_json`；ASan/UBSan 关了 leak 检测（`ASAN_OPTIONS=detect_leaks=0`，
Wayland 会话）。

## 5. 前端代码地图（要改哪里）

| 文件 | 职责 / 关键点 |
|---|---|
| `src/view.hpp`（约 283 行） | `ViewState`：界面此刻长什么样的**全部显式状态**（`request`、`selected_palace`、`hovered_id`/`pressed_id`、`anims`、`side_scroll`/`side_scroll_target`、`mingli_panel_scroll[5]`、`term`/`detail`/`history`/`settings`/`about`/`xinpan`/`notice`、`history_*`（query/pan_filter/date_from/date_to/page/total/save/clear_confirm/activity/message/backend_label）、`text_focus`/`text_buffer`、`fonts`/`font_families`、`theme_name`、`mingli_drill`/`mingli_drill_view`/`mingli_panel`、`mini`、`side_tab`/`side_collapsed`、`viewport_*`、`board_fade`/`crossfade`/`previous_display`……）。新字段加默认值 + 重置点（§6.4）。 |
| `src/main.cpp`（约 5.2k 行） | CLI 解析；窗口与回调装配；Theme / 字体初始化；后端对象（`QimenChartSource` + `ChartSession`、`QimenTermSource`、`QimenMingLiSource`、`QimenXinPanSource`、`HistoryStore` / `HttpHistorySource`、`InstanceService`）；`rebuild()`（按 `request_key` 取盘、派生数据 `mingli_drill_view`/`mingli_panel` 等、`build_scene`、保留动画时钟与 channels）；`sink(Intent)`（19 种意图 → 改 `ViewState` + `rebuild()`）；`dispatch_target()`（节点 id → Intent，鼠标 / LAP 共用）；`callbacks.pointer`（弹层早返回、命中→hover/press、滚轮、双击）；`callbacks.key`（快捷键、文本焦点 Enter/Esc、步进）；`callbacks.text_input`；`callbacks.frame`（动画推进、通道 snap、solve、draw、agency sync、capture、stats）；agency hooks（commands / actions / invoke / intent / pointer / key / text）；selftest 帧脚本（`switch (selftest.frame)`）；单实例激活；退出（`stopping` + 停 agency 泵）。 |
| `src/scene.cpp`（约 3.7k 行） | `build_scene(view, chart)` 纯函数 + 角色 / 主题注册；各卡片与弹层：`make_xxx_popup`（存盘 / 收藏备注 / 详情 / 术语 / 设置 / 关于 / 历史 / 时间下拉）、`side` 右栏页签与卡片、`push_mingli_panel` / `push_mingli_drill`、`make_history_popup`、`make_time_picker_popup`、`make_settings_popup`、`make_about_popup` 等；`scene.animations` 通道与 `seed_scene_channels`。 |
| `src/leaves.cpp`（约 1.1k 行） | `LeafRegistry` 的自绘叶子（`ypq.*`：卡片 / 分隔线 / 指示条 / 盘面 fade / 盘面 marks / 空亡圈 / 反馈层 / 字体 glyph 等）。改自定义绘制在这里。 |
| `src/palette.hpp`（约 259 行） | **`interactive_id()`**（节点 id → 可交互目标，规则见 §6.2）、主题色 / 五行色映射、`pan_types`、九宫几何 / 盘面布局、节点 id 归并。 |
| `src/agency.cpp` / `agency.hpp` / `agency_frame_snapshot.hpp` | LAP 适配：commands（`pan.switch` / `hours` / `time` / `palace.select` / `key` / `difen` / `index` 等）、actions（`invoke` / `scroll`）、World 节点投影（只投影可交互节点：`interactive_id(node.id)==node.id`）、输入注入、`render.snapshot` 与 frame generation 回填。 |
| `src/backend.hpp` | 后端接口：`ChartSource` / `ChartSession` / `QimenChartSource`、`XinPanSource` / `QimenXinPanSource`、`MingLiQuery` + `MingLiSource`（`view` / `table` / `panel`）/ `QimenMingLiSource`、`request_key()`（一次排盘请求的身份）。 |
| `src/history.{hpp,cpp}` / `history_http.{hpp,cpp}` | `HistorySource` 接口、`HistoryStore`（本地 JSON + 锁）、`HttpHistorySource`（token / outbox / 重试 / 缓存 / CA 环境变量）、`HistoryEntry` / `HistoryListQuery` / `HistoryListPage` / `ViewSnapshot` 等。 |
| `src/terms.{hpp,cpp}` / `instance.{hpp,cpp}` / `mini_mode.hpp` / `intent.hpp` | 术语接口与默认实现；单实例服务；Mini 契约；19 种 `Intent::Kind`。 |
| `src/motion.hpp` / `baseline.hpp` / `png.hpp` | 动画转发（libliui Bezier/Spring/ease + 本项目 pace）；C++26 强制守卫；BGRA8→PNG。 |
| `tools/probe_layout.cpp`（约 888 行） | headless 探针：`fill` / `align` / `app` / `terms` / `mingli` / `xinpan` / `history` / `popups` / `golden` / `bench`。**探针主题必须带 `brand` 与 `sihai.*` 自定义色**（`add_qimen_custom_colors`），golden 指纹才一致。 |
| `tools/probe_frame.cpp` | 窗口边框 / 阴影探针。 |
| `scripts/*.py` | 14 个验证脚本；`lap_smoke.py` 是交互冒烟（74 项）；`history_server.py` 参考服务；其它 smoke 见 §3。 |
| `tests/golden/layout.json` | golden：18 cases × 3 档尺寸的节点 box 指纹与诊断。有意改结构后 `probe golden --write`。 |
| `CMakeLists.txt` / `scripts/build-deps.sh` | 构建定义；依赖脚本。 |

## 6. 改前端：流程 + 约定 + 坑

### 6.1 一般步骤

1. **需要新状态** → `view.hpp` 加字段与默认值，并在 §6.4 的重置点清它（不跨启动就
   别进 `last.json`；要跨启动走 `ViewSnapshot` / `HistoryEntry` 契约，且保持
   `version = 1` 旧数据可读）。
2. **加节点** → `scene.cpp` 用 `make_node` / `make_text` / `make_chip` / `make_leaf` /
   `make_container` 等；稳定 id 按 §6.2 规则；交互容器内的文本子节点 id 用可剥离后缀
   （`.label` / `.value` 等），非交互节点别用 `ctl.` / `board.` / `nav.` /
   `side.actions.` / `win.` 前缀。
3. **加交互** → 在 `dispatch_target()` 加 id 分支，或复用现有 `Intent`；**不要只在
   `sink` 里加而忘了 `dispatch_target`**（鼠标与 LAP `invoke` 都走它）。新
   `Intent::Kind` 要动 `intent.hpp` + `sink` 的 `switch` + `dispatch_target`。
4. **测试** → selftest 帧脚本 / `lap_smoke.py` 加断言（断言**效果**不是 ok 返回）；
   多尺寸 `diagnostics` 保持 0；结构有意改动先 `probe golden` 看 0 诊断再 `--write`，
   并看 diff。
5. **文档** → 轮次在 `history/DEVLOG.md` 追加一行；若主文档数字 / 限制 / 待办变化，
   同步 README / AGENTS / HANDOVER / 本文。

### 6.2 节点 id 与可交互规则（`src/palette.hpp::interactive_id`）

- `ctl.*`：去掉尾部 `.label` / `.value` / `.holder` / `.base` / `.fx.hover` /
  `.fx.press` / `.fx.sel` 后**原样返回**（如 `ctl.history.date.from.value` →
  `ctl.history.date.from`；`ctl.mingli.shi_shen.0` 本身就是目标）。
- `ctl.field.*` / `ctl.xinpan.*`：只有 `.prev` / `.next` / `.pick` / `.apply` /
  `.fill` / `.clear` 可点；`ctl.xinpan.kun2.0` / `.1` 与按钮式字段选项
  `ctl.xinpan.<deity|star|gate|heaven_stem|earth_stem>.<选项下标>` 例外；容器行不可点。
- `popup.*`：除 `popup.scrim` / `popup.center` → `popup.scrim`、
  `popup.card.close*` → `popup.card.close` 之外都不可交互。
- `board.palace.<N>[.xxx]` → `board.palace.<N>`；`nav.pan.<x>` → `nav.pan.<x>`；
  `side.actions.<x>` → `side.actions.<x>`；`win.<x>` → `win.<x>`；`board.prev.*` → 空
  （旧盘副本不参与命中与 World）。
- 其余返回空。**World 只投影可交互节点**（`interactive_id(node.id) == node.id`）。
- 前缀长度是错的常见根源（`"board.palace."` 13 字符、`"side.actions."` 13 字符）。
- 命理面板（第 77 轮）：主表 十神 / 纳音 / 神煞沿用 `ctl.mingli.shi_shen.<at>` /
  `ctl.mingli.na_yin.<at>` / `ctl.mingli.shensha.<at>.<k>`；大运 / 流年 / 流月 / 流日 /
  流时沿用 `ctl.mingli.drill.pick.<kind>.<value>`（大运同值重复格只首个可点；流年单年）；
  其它术语链接 `ctl.mingli.panel.term.<t>.<r>.<c>.<b>.<k>`，dispatch 按面板 link 值
  依次试 `shi_shen:` / `na_yin:` / `shen_sha:` / `stage:` / `gan:` 前缀（stage 再试首字）。
  第 81 轮起出生时间入口移到顶栏，`ctl.mingli.` 的 27 节点计数断言已移除。

### 6.3 弹层与输入

- 挂法：`build_scene` 里 `push(scene.root, make_xxx_popup(view));` 并
  `scene.root.children.back().layout_exempt = true;`；pointer 回调对 `time_picker` /
  `detail` / `term` / 历史等弹层有早返回分支；`Esc` 关最上层顺序（术语 → 关于 → 详解 →
  存盘 → 历史 → 设置，先退 Mini）在 key handler。
- 文本编辑统一 `text_focus` + `text_buffer`：`callbacks.key` 的 Enter / Esc 分支、
  `callbacks.text_input` 收字符、帧回调里 `TextInputState` 锚点按 `text_focus` 映射到
  节点 id（IME 用）。加新输入框照历史日期 / 存盘备注 / 名字的做法。
- 滚轮：右栏纵向 `Intent::scroll` → `side_scroll_target`；命理面板密集表在 pointer
  scroll case 里按 `mingli.panel.scroll.<kind>`（kind = 主 0 / 大运 1 / 流月 2 / 流日 3 /
  流时 4）命中调 `view.mingli_panel_scroll[kind]`，其它区域才滚右栏；各弹层另有分支。
- 右键 / 双击 / 窗口按钮 / 拖动：走 `window_control` 或 `window` 接口，不经 sink。

### 6.4 状态重置点（加状态务必照这些位置清）

`apply_snapshot`（恢复快照）、`switch_pan`（切盘型）、`rebuild()` 里换盘 / 换请求键
（如 `mingli_drill` / `mingli_panel_scroll` 归零、`previous_display` / `crossfade`）、
`ctl.action.history` 重开历史弹层、`ctl.history.close` / 清空、`ctl.history.date.clear`、
弹层关闭 / 切页签（`side_tab`、`side_collapsed`）。历史日期、`text_focus`、面板滚动
都按此清。

### 6.5 动画与帧

- 自动时钟（libliui B-741）：`Scene::advance_to(now)` / `Engine::solve_animated(..., now)`；
  宿主只传单调时间，**不要手算 dt**；`rebuild()` 保留 `animation_clock_started` /
  `animation_time` 并把旧 `scene.animations` 合并回新场景（`main.cpp` 的
  `previous_channels` + `seed_scene_channels`）。
- 动画通道（`scene.animations["..."]`）每帧 `.snap(value)`；不重建 Scene 只推进通道。
  `animating` 才 `request_frame()`（LAP World 暂停时不自循环，由 host tick 在
  `time.control step` 时喂帧）。
- 帧内 solve 传 `&layout_cache`（libliui B-740 起缓存键含动画通道当前值，安全）；若
  动画样式又被冻住先查缓存键（历史 bug：第 72 轮盘面发灰 → B-740 修复，归档在
  `history/HANDOVER-ROUNDS-60-77.md`）。
- `agency_pump` 必须单飞：同一时刻最多挂一个 tick（`agency_tick_pending`）；退出先置
  `stopping` 再停泵，否则旧写法每 16ms 无条件 post 会饿死主循环。

### 6.6 布局 / 主题要点（巽为风）

- `grid`：`fill_width` + `columns=N` 时列等宽，子节点 `fill_width` 可换行；宽度不
  exact 时候按内容 hug 排（命理密集表就靠固定 36px 单元格 + hug 网格放进横向 scroll）。
  `scroll` 的 `scroll_x/y` 是**显式输入**，滚轮由应用写入。
- `row` 的 Fill 是"剩余空间"不是铺满；`custom` 节点两个轴都要显式尺寸；`grid` 高度
  exact 时子 `Fill` 才按行分配；`overlay` 的 align 是父级统一；一行三元素要靠 3 个
  等宽 `column` 各自 `align_x`。
- 紧凑：`compact()` = 宽 < 1180 **或高 < 740**；1100×720 / 1024×680 诊断归零。字号 9 个
  `TextRole`（font_size 14 时 micro 11 / caption 12 / label 13 / body 14 / lead 15 /
  heading 16 / title 20 / display 28 / numeral 44；按 `font_size/14` 缩放）。颜色 22 个
  `ThemeColor`（含五行 wood/fire/earth/metal/water），可被主题文件 / `--accent` /
  `--brand` / 自定义色（`sihai.*`）覆盖；`Style` 没有字重 / 阴影 / 渐变。
- 解析顺序：role recipe → recipe 的 state_style → node.style → node.state_style。
- 盘面与右栏配色口径（Qt）：盘面四害着色（`sihai.*` 自定义色 light/dark）、人八神水、
  地八神土、玄女与四维字金（metal）；天/地盘干按四害再 text；五行色只用于信息条 / 四柱 /
  外圈地支 / 三宫通气。命理面板 tone→主题色映射：normal→text、muted→text_dim、
  accent→accent、gold→metal、五行→wood/fire/earth/metal/water、good→wood、bad→danger，
  `selected` 的 normal/gold/muted→accent；size→TextRole（large→heading、body→label、
  small→caption、tiny→micro）；bold 无字重未单独表达；`row_span/col_span` 当前全 1 未处理。
  命理表框线：`grid` 底色 `line` + `gap=1` + 外框，单元格铺 `fill` 底色并加内边距；
  不要在单元格上逐格 `Style::border`，否则会变成一格一框、行列线断开。

### 6.7 测试 / LAP 约定

- **`act` 返回 ok ≠ 生效**：看 `observe.snapshot` 里节点 `name` / `state` / `bounds`
  有没有变；截图可能滞后一帧，状态以 snapshot 为准；多实例别共用 `--agency` socket。
- LAP `input.inject` 的滚轮事件：`{"type":"pointer","phase":"scroll","x":..,"y":..,
  "scroll_y":120,"wheel":true}`；文本 `{"type":"text","text":"..."}`；键盘
  `{"type":"key","phase":"press","key":"Return"}`。`act {node,action:"scroll"}` 是右栏
  `side.scroll` 的 +120。
- selftest 帧脚本：`switch (selftest.frame)` 每帧一次，常用 case 间隔 3 帧；末尾 finish
  块打印 PASS 并 `stop()`；加用例时把 finish 后移并确保所有 expect 执行。诊断状态在
  `check_state` 的「场景诊断」块（1440×900 / 1100×720 / 1024×680）。
- 命理出生时间只在主界面顶栏（`ctl.field.*.pick`，命理态编辑 `mingli_time`）；
  右栏不再有出生时间控件。大运 / 流年 / 流月 / 流日 / 流时在下方表格点选
  （`ctl.mingli.drill.pick.*`），不再有独立下钻步进器；改这些入口要同步
  selftest / lap_smoke / golden。
- golden 流程：结构有意改动 → `probe golden` 看哪变 → 确认 diagnostics 全空 →
  `--write` → `git diff tests/golden/layout.json` 检查 → 再跑 `probe golden`。
- 真实启动验证动画 / 单实例 / Mini 窗口尺寸要用：`WAYLAND_DISPLAY=... ./build/yinpanqimen
  --state-dir /tmp/x --agency /tmp/x/a.sock --quit-after-ms 30000` + LAP `capture`。

### 6.8 接新后端接口的套路（参考第 77 轮 MingLiPanel）

`backend.hpp` 加虚函数与 `Qimen*` 默认实现（必要时 libqimen 出模型 / 单测）→ `main.cpp`
`rebuild()` 里把 `source.xxx(chart, query)` 结果存进 `ViewState` 派生字段（如
`mingli_panel`；派生字段不进 `last.json` / 历史）→ `scene.cpp` 渲染（语义 → 主题色 /
TextRole / 交互 id）→ `dispatch_target()` 解析链接 → probe / selftest / lap / golden
更新 → 文档。本轮还要同步 `tools/probe_layout.cpp` 里 golden 用的 `ViewState` 状态
（命理态要填 `mingli_panel`，否则 golden 空白 / 诊断）。

## 7. 接口与持久化约定（后端 owned，改后端请同步前端）

### 7.1 接口

- **`src/backend.hpp`**：`ChartSource::fetch(options, jinkou_difen)`；`ChartSession`
  （`remember` / `forget` / `modified_count`，心盘 overlay 会话）；`QimenChartSource`；
  `XinPanSource::kun2_options` / `fill` + `QimenXinPanSource`；`MingLiQuery{dayun, year,
  month, day, day_index, hour, current_year}`；`MingLiSource`：`view` / `table` /
  `panel` + `QimenMingLiSource`；`request_key()` 是"一次排盘请求的全部身份"（盘型、时间、
  自选局、山向 / 穿壬 / 命理参数、姓名、性别、金口诀地分）。`fetch` 在主线程调用
  （输入 / 帧回调里），慢排盘会卡帧；没有加载中状态。
- **`src/history.hpp` / `history_http.hpp`**：`HistoryEntry`、`HistoryMeta`、
  `HistoryListQuery`（`query` / `limit` / `offset` / `pan_type` / `from` / `to` /
  `since`）、`HistoryListPage`（`entries` / `total` / `removed`）、`ViewSnapshot`
  （`version = 1`；含 `updated_at` 等）、`XinPanOperation` / `XinPanOverlay`、
  `HistorySource`（`list_page` / `save` / `list` / `load` / `remove` / `update_meta` /
  `clear` / `export_json` / `import_json` / `save_unique` / `trim`）、`HistoryStore`、
  `HttpHistorySource`（token / outbox / 5s 后台重试 / 离线读缓存 / `CURL_CA_BUNDLE` /
  `SSL_CERT_FILE`）；参考服务 `scripts/history_server.py`。
- **`src/terms.hpp`**：`TermSource::lookup(key)`，键形如 `shen:符` / `xing:任` /
  `men:杜` / `gan:己` / `gong:4` / `stage:旺` / `geju:乙丙` / `shi_shen:食神` /
  `na_yin:海中金` / `shen_sha:天乙贵人` / `wu_cheng:shen:值符` / `help:xuannv` /
  `help:jinkou`。`TermEntry` 同时给 `blocks`（段落 / 编号 / 间隔 / 粗体 span）供前端
  结构化排版。
- **`src/instance.hpp`**：`InstanceService`（`state_dir/instance.sock`、activate、
  `XDG_ACTIVATION_TOKEN` 转发、`window->request_activation(token)`）。
- **`src/mini_mode.hpp`**：Mini 契约（窗口尺寸 680×680；普通启动默认进入 Mini）。
- **`src/intent.hpp`**：19 种 `Intent::Kind`，每种的 `target` / `value` 含义在头文件
  注释里。

### 7.2 文件布局（`<state-dir>`，默认 `~/.local/share/yinpanqimen` 一类，`--state-dir` 可改）

| 文件 | 内容 |
|---|---|
| `last.json` | 最近一次状态 `ViewSnapshot`（`version = 1`）；跨启动恢复；`last_state_smoke` |
| `window.json` | 前端自有窗口尺寸（文本 `宽 高` 两个整数；显式 `--size` / selftest / 截图不恢复；mini / 截图不写；退出时写） |
| `qimen-history.json` | 本地 `HistoryStore` 历史（含元数据 / 快照；本地写锁 `flock` + 原子 rename） |
| `history-outbox.json` | HTTP 历史离线 outbox（5s 后台重试 + 下次请求 flush） |
| `instance.sock` | 单实例锁 / 激活通道 |

**兼容性**：`ViewSnapshot` / 历史条目按 `version = 1` 解析，新字段要有默认值 / 可选，
别改既有字段语义；`persistence_smoke` / `last_state_smoke` / `remote_history_smoke` 是
回归基线。`deity_defaults_v2` 就是兼容字段：旧快照缺失时人 / 地八神按默认关闭，读取
旧快照不能把它们恢复成开；新存盘置 true，随后按快照值恢复用户选择。

### 7.3 稳定节点 id

完整表在 [`../README.md`](../README.md) 的「稳定节点 id」一节（`nav.pan.*`、
`board.palace.*`、`ctl.field.*`、`ctl.side.tab.*` / `ctl.side.collapse.*`、
`ctl.history.*`（含日期 `ctl.history.date.from|to|clear`）、`ctl.mingli.*`（含
`ctl.mingli.drill.pick.*` / `ctl.mingli.panel.term.*`）、`ctl.time.*`、`popup.*` 等）。
selftest / lap_smoke / 各 smoke 与 LAP 命令都依赖这些 id，改动要同步。

## 8. 坑速查（细节见 [HANDOVER.md](HANDOVER.md) §6、[../AGENTS.md](../AGENTS.md)、
[history/USAGE-NOTES.md](history/USAGE-NOTES.md)）

- `act` ok ≠ 生效；截图可能滞后一帧；实例别共用 `--agency` socket。
- 所有 `Window::Callbacks` 字段要在 `Window::create` 之前设好；输入注入后要
  `refresh_world()` 再取快照；configure 后要 `request_frame()`。
- LAP 开启后动画时钟是 **World 时间**；暂停时不循环，host tick 在 `time.control step`
  时喂帧。`--screenshot` / `--selftest` 走 `animate=false`，不触发过渡。
- 截图慢在客户端编码；状态判断优先 `observe.snapshot`。
- `faint` 是文字色 42%，不是淡底色；悬停 / 按下底色用 `hover`（5%）/ `press`（9%）。
- 弹簧 / Scene 通道：目标为 0 且收敛才删条目；收敛到非零的条目要留着。
- 弹层挂 `layout_exempt`；pointer 回调按弹层优先级早返回（时间下拉 → 详解 → 术语 →
  历史 / 设置 / 关于等）。
- `text_focus` 文本编辑三处（key / text_input / IME 锚点）；输入校验失败提示且不改原值。
- agency 泵单飞（`agency_tick_pending`）+ 退出前 `stopping` 停泵。
- 帧内 solve 传 `&layout_cache`（B-740 起安全；动画样式冻住先查缓存键）。
- 布局：grid 等宽列 + 子 fill_width 换行；scroll 偏移显式；custom 两轴显式尺寸；
  圆角 + `gap=1` 会断格线；小窗口靠 `compact()` + text_scale，固定高度按钮 / 胶囊
  另用 `shrink_text`（只按高度收缩）。
- `interactive_id` 规则（§6.2）；前缀长度别写错。
- CMake：`add_compile_options` 要 `separate_arguments`；编译器在 `project()` 之前定；
  C++26 由 `src/baseline.hpp` 强制；不要 include `qimen/reflect.h`。
- libqimen：`PalaceData` 四维字 / 人地八神 / 长生工厂不填（取 `ChartData` 上的 / 用
  `changsheng::for_stem`）；心盘 `palaces` 为空、原盘在 `background_palaces`；
  没有公开单字五行查询；`now_year` 必须显式传；`custom_ju` 配 `custom_ju_yinyang`。
- 命理面板：`tone` / `size` / `selected` / `notes` 的映射与 `bold` 未表达、`row_span` /
  `col_span` 未处理（§6.6）；`tools/probe_layout.cpp` 的 golden 状态要填
  `mingli_panel`；`lap_smoke.py` 计数排除 `ctl.mingli.panel.`。
- 文档：只有当前有效内容留上一级；逐轮记录 / 已完成文档归档 `docs/history/`
  （不要改历史内容，仅维护相对链接）；新归档登记到 `history/README.md`；文档改动后跑
  相对链接检查（遍历 `*.md` 与 `docs/**/*.md`，跳反引号，链接目标必须存在）。

## 9. 文档地图

上一级（当前有效）：

| 文档 | 内容 |
|---|---|
| [`../README.md`](../README.md) | 用户向说明：功能 / 界面结构 / 构建运行 / 接口 / 稳定节点 id / 盘面工具列 / LAP / 验证 / 已知限制 |
| [`../AGENTS.md`](../AGENTS.md) | 项目记忆：用户决定、环境与构建、巽为风能力边界、坑、libqimen 要点、调研来源 |
| [`HANDOVER.md`](HANDOVER.md) | 交接心得：一页纸、十分钟跑通、边界、后端待办要点、libliui 三接口、坑表、没验证的、文档地图 |
| `BACKEND-HANDOFF.md` | 本文（全栈操作手册） |

**历史归档（全部已完成文档，索引 [`history/README.md`](history/README.md)）**：

| 文件 | 内容 |
|---|---|
| [`history/DEVLOG.md`](history/DEVLOG.md) | 第 1–77 轮：做了什么 / 怎么验证 / 关键发现 |
| [`history/QT-PARITY-AUDIT.md`](history/QT-PARITY-AUDIT.md) | Qt 版 / libqimen 与新前端的功能差距扫描（A/B 组、已对齐与剩余） |
| [`history/FRAMEWORK-NOTES.md`](history/FRAMEWORK-NOTES.md) | 对巽为风 / libliui / LAP 的看法与缺口清单 |
| [`history/USAGE-NOTES.md`](history/USAGE-NOTES.md) | 逐轮问题与结论（仍然有效的条目；已修在 [`history/USAGE-NOTES-RESOLVED.md`](history/USAGE-NOTES-RESOLVED.md)） |
| [`history/HANDOVER-ROUNDS-60-77.md`](history/HANDOVER-ROUNDS-60-77.md) | HANDOVER 原 §9–§23（第 60–77 轮逐轮记录） |
| [`history/HANDOVER-ROUNDS-44-59.md`](history/HANDOVER-ROUNDS-44-59.md) / [`history/HANDOVER-ROUNDS-21-43.md`](history/HANDOVER-ROUNDS-21-43.md) | 更早的 HANDOVER 逐轮记录 |
| [`history/AGENTS-ROUNDS-60-77.md`](history/AGENTS-ROUNDS-60-77.md) / [`history/AGENTS-ROUNDS-44-59.md`](history/AGENTS-ROUNDS-44-59.md) | AGENTS 逐轮小节 |
| [`history/LIBLIUI-2026-12-21.md`](history/LIBLIUI-2026-12-21.md) 与 `history/LIBLIUI-2026-12-21-*.md`（31 篇） | libliui B-703…B-743 复验总表与每项采用记录 |
| [`history/MINI-MODE.md`](history/MINI-MODE.md) | Mini 模式契约 + 前端实现（第 56 / 58 / 59 轮） |

每轮收尾 checklist：构建 → selftest（99 行 / 29 诊断）→ lap_smoke（74 项）→ probe
golden（18 cases，0 诊断；有意改动才 `--write`）→ popups / mingli / terms / history /
xinpan / bench → 13 个 smoke → 文档（`history/DEVLOG.md` 追加轮次；主文档只留有效
状态；本文待办 / 基线 / 坐标同步）→ 链接检查 → 中文 commit → `git push origin main` →
`git status` 干净。
