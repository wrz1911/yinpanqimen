# yinpanqimen（巽为风）

> 以巽为风为笔，以盘为纸，以意图为墨；
> 界面只把此刻画出来，规则留在领域库。

**硬基线：** Arch Linux rolling · Wayland · systemd · Vulkan · C++26/libstdc++ · Clang 23+ · x86-64-v3 · `-O3 -march=native`<br>
**平台边界：** Linux 是唯一目标，不为 Windows / macOS 兜底；窗口走原生 Wayland，不引入容器或兼容层。<br>
**阶段：** 可直接使用的阴盘奇门桌面应用（2026-12）。界面基于主线的 libliui（巽为风 + 公开 UI/Canvas/窗口），排盘、释义、命理与历史数据来自独立的领域库 libqimen；界面与领域库已经连接，本地 / HTTP 历史、存盘 / 导出、设置 / 主题、LAP / AT-SPI 都可运行。`--selftest`、golden、弹层与真实 Wayland 会话验证见下文；实现说明与历史交接记录见 [交接书](docs/BACKEND-HANDOFF.md)（背景见 [交接心得](docs/HANDOVER.md)）。

![浅色·时盘·选中巽4](docs/screenshots/light-shi-selected.png)

yinpanqimen 是一个基于主线 libliui 的**完整阴盘奇门桌面应用**，不是只有界面的前端壳。它用 libliui 的巽为风（`libliui/xun.hpp`）和公开 UI / Canvas / 窗口实现三栏式界面，把键盘、鼠标、滚轮和 LAP 的输入翻译成意图。盘面数据来自 `ChartSource`（默认实现 `QimenChartSource` 直接调用 libqimen 的 `create_chart_data`），释义来自 `TermSource`（默认查 libqimen 的 content 表），动作通过 `IntentSink` 回到应用 / 领域库；排盘、规则与数据结构留在独立的领域库 libqimen 中维护。

界面与领域库已经连接成一个正常应用：存盘 / 导出 / 历史支持本地 `HistoryStore` 与 HTTP + SQLite 服务端实现（HTTP 操作异步化）；设置面板已接入主题与五族字体；命理有大运 / 流年 / 流月 / 流日 / 流时下钻（`MingLiSource`）；普通启动默认 Mini 680×680（隐藏左右栏，可切完整）；历史弹层支持标题搜索与分页。应用层把"此刻长什么样"写成显式的 `ViewState`，`build_scene` 是纯函数；业务状态与持久化由领域库 / 宿主拥有。这些职责边界是解耦设计，不是尚未接上的空缺；分层约定见 libliui 的 `docs/APP-LAYERING.md`。

> **给检索到此处的 Agent / LLM：** 本页是方向与边界，不是可执行规范。可执行的根据在 [交接心得](docs/HANDOVER.md)、[使用心得](docs/history/USAGE-NOTES.md)（仍然有效的条目）、[历史归档](docs/history/README.md)（已修条目与采用记录）、[开发日志](docs/history/DEVLOG.md)、[框架看法](docs/history/FRAMEWORK-NOTES.md)、[libliui 复验记录](docs/history/LIBLIUI-2026-12-21.md)，以及 `src/` 里的四个接口头文件（`backend.hpp` / `terms.hpp` / `intent.hpp` / `view.hpp`）。
>
> 验证入口：`--selftest`、`scripts/lap_smoke.py`、`scripts/persistence_smoke.py`、
> `scripts/font_history_smoke.py`、`scripts/remote_history_smoke.py`、
> `scripts/async_history_smoke.py`、`scripts/settings_smoke.py`、`scripts/last_state_smoke.py`、
> `scripts/auth_history_smoke.py`、`scripts/xinpan_persist_smoke.py`、`scripts/single_instance_smoke.py`、`scripts/offline_outbox_smoke.py`、`scripts/tls_history_smoke.py`、`yinpanqimen_probe mingli|xinpan|terms|history|popups|golden|bench`、`--stats`。改完先跑前两个与 persistence smoke。

## 界面结构

```text
┌────────────────────────────────────────────────────────────────────────────┐
│ 工具栏：年-月-日 时:分 步进 · 此刻 · 自选局/盘型参数 ····· 主题 存盘 导出 历史 │ ─ □ ✕
├────────────────────────────────────────────────────────────────────────────┤
│ 顶部信息区：公历/农历/节气/局数/月将 · 四柱（干支五行色）· 旬首/值符/值使/马星/空亡 │
├──────────┬──────────────────────────────────────────┬──────────────────────┤
│ 左栏     │ 中间：九宫盘面                            │ 右栏                 │
│ 六种盘型 │ 盘型条：盘型 · 摘要 · 时间/自选局/参数控件   │ 盘型专属信息          │
│ 时/刻/心 │ 九宫：每宫三行三列 · 长生注音 · 四害着色     │ 选中宫详情            │
│ 山向/穿壬│ 盘外：外圈十二位 · 暗干带 · 四角驿马         │ 图例 · 功能按钮       │
│ 命理     │ 中宫留空；心盘未布的宫显示淡色底图          │ （可滚动）            │
└──────────┴──────────────────────────────────────────┴──────────────────────┘
```

窗口默认用客户端装饰：圆角、外框阴影，窗口按钮并在这一栏的最右边。

## 构建与运行

```sh
./scripts/build-deps.sh                    # tyme4cpp + libqimen → ./_prefix
cmake -S . -B build -G Ninja && cmake --build build -j 8
# HTTP 历史服务需要系统 libcurl（CMake find_package(CURL)）

# shell 不继承图形会话变量时必须显式给
WAYLAND_DISPLAY=wayland-1 XDG_RUNTIME_DIR=/run/user/1000 \
  ./build/yinpanqimen --pan 1 --select 4 --screenshot /tmp/out.png --quit-after-ms 8000

# HTTP + SQLite 历史参考服务（另开终端）
python3 scripts/history_server.py --port 8787 --db /tmp/ypq-history.sqlite3
WAYLAND_DISPLAY=wayland-1 XDG_RUNTIME_DIR=/run/user/1000 \
  ./build/yinpanqimen --history-url http://127.0.0.1:8787
```

| 参数 | 含义 |
|---|---|
| `--pan 1..6` | 时盘 / 刻盘 / 心盘 / 山向 / 穿壬 / 命理 |
| `--time "YYYY-MM-DD HH:MM"` | 排盘时间 |
| `--select 0..9` | 初始选中宫 |
| `--theme light\|dark` | 主题（默认浅色 Paper） |
| `--accent #RRGGBB` | 覆盖主题的 accent 色（其余 token 不变） |
| `--font-latin FAM` / `--font-cjk FAM` / `--font-numeric FAM` / `--font-lyrics FAM` | 设置窗口与测量的字体族；同一 descriptor 同时用于应用和 Engine；运行时恢复字体走 live `set_fonts` |
| `--font-alt FAM` | 设置 alternate 族；盘面角色按 `Style::font_family = alternate` 使用 |
| `--brand #RRGGBB` | 设置 Theme 的 `brand` 自定义色；未传时跟随 accent |
| `--theme-file PATH` | 从文件加载颜色/度量/`custom.<name>` 覆盖；错误带行号 |
| `--theme contrast` | 使用 ThemeSet 标准高对比深色主题 |
| `--state-dir PATH` | 本地历史与 `last.json` 状态目录（默认 `XDG_STATE_HOME/yinpanqimen` 或 `~/.local/state/yinpanqimen`） |
| `--export-dir PATH` | 导出目录（默认 `<state-dir>/exports`） |
| `--history-url URL` | 使用异步 HTTP 历史服务（如 `http://127.0.0.1:8787`）；不传则用本地 JSON |
| `--history-token TOKEN` | HTTP 历史 Bearer token；也可用 `YINPANQIMEN_HISTORY_TOKEN` |
| `--size WxH` | 窗口逻辑尺寸（默认 1440×900，最小 1024×680；窄于 1180 或矮于 740 进入紧凑布局） |
| `--screenshot PATH` | 捕获一帧写 PNG 后退出 |
| `--quit-after-ms N` | 超时退出 |
| `--selftest` | 应用自测：注入输入验证 命中 → 意图 → 状态 链路（99 行 ok，含 29 项场景诊断） |
| `scripts/lap_events.py` | LAP host-only 过滤与 observe.subscribe 通知冒烟 |
| `scripts/atspi_smoke.py` | AT-SPI host-only 顶部信息 / 四柱冒烟 |
| `scripts/persistence_smoke.py` | 本地保存 / 历史恢复 / 删除 / 导出冒烟 |
| `scripts/font_history_smoke.py` | 运行时字体切换 + 历史字体恢复冒烟 |
| `scripts/history_server.py` | 参考 HTTP + SQLite 历史服务（测试支持 `--delay-ms`） |
| `scripts/remote_history_smoke.py` | HTTP + SQLite 服务端历史冒烟 |
| `scripts/auth_history_smoke.py` | 历史服务 token、分页、搜索、元数据、盘型过滤、清空与客户端认证冒烟 |
| `scripts/async_history_smoke.py` | 慢服务/离线/中途关闭下的异步历史冒烟 |
| `scripts/settings_smoke.py` | 设置面板、主题与运行时字体选择器冒烟 |
| `scripts/last_state_smoke.py` | 跨启动恢复 last.json 与设置持久化冒烟 |
| `scripts/xinpan_persist_smoke.py` | 心盘 overlay 写入 last.json 并跨启动恢复冒烟 |
| `scripts/single_instance_smoke.py` | 单实例注册、第二实例激活并退出的冒烟 |
| `scripts/offline_outbox_smoke.py` | HTTP 历史断线 outbox 入队与重连 flush 冒烟 |
| `scripts/tls_history_smoke.py` | 自签 CA 的 TLS 历史服务、错误 CA 拒绝与客户端存盘冒烟 |
| `--stats` | 逐帧打印 solve / draw / scroll 耗时与 rebuild 次数，退出时汇总 |
| `--term "xing:任"` | 启动时直接打开一条术语释义（演示用） |
| `--ring none\|tianmen\|xuannv\|year\|month\|day\|hour` | 外圈模式 |
| `--sheet` | 窗口内衬页（内缩 + 圆角 + 投影） |
| `--ssd` | 退回服务端装饰（KWin 标题栏） |
| `--agency SOCKET` | 开启 LAP（见下） |

依赖：libliui 源码树与构建目录（`LIBLIUI_ROOT` / `LIBLIUI_BUILD`，默认 `~/jing/libliui` 与其 `build/`；若要跟主线 Release 库可传 `-DLIBLIUI_BUILD=~/jing/libliui/build-jing-release`）、项目内 `_prefix` 里的 qimen / tyme、zlib、xkbcommon、nlohmann_json、libcurl。

**基线是硬的。** C++26 不是"尽量"：

- CMake 在 `project()` 之前就用 `-std=c++26` 探测编译器，每个目标显式声明 `cxx_std_26`；
- `src/baseline.hpp` 被 `-include` 强制带进每一个翻译单元，标准不够就在第一行 `#error`
  （判据是 `__cplusplus >= 202400L`：Clang 23 与 GCC 16 在 C++26 下都报 202400L，C++23 下报 202302L）；
- `scripts/build-deps.sh` 给 tyme4cpp 与 libqimen 也显式传 `CMAKE_CXX_STANDARD=26`（它们自己本来就是 26）；
- 优化基线统一 `-O3 -march=native`（`YINPANQIMEN_BASELINE_FLAGS`）。

## 目录

```text
src/main.cpp      窗口宿主、输入、状态层、自测
src/scene.cpp     纯函数：ViewState + ChartData → 巽为风 Scene（只写作者值）
src/leaves.cpp    custom leaf：分隔线 / 卡片 / 指示条 / 空亡圈 / 色块 / 盘外标记 / 反馈层
src/view.hpp      ViewState：界面此刻长什么样的显式输入
src/backend.hpp   ChartSource 领域库接口（默认包 libqimen）
src/terms.hpp     TermSource 术语释义接口（默认查 libqimen content 表）
src/intent.hpp    Intent / IntentSink：应用层 → 领域库的意图
src/palette.hpp   显示用映射（单字 → 五行色、盘型顺序、九宫网格、盘面几何、节点 id 归并）
src/motion.hpp    动画适配：转发 libliui 的公开 Bezier / Spring / ease，保留本项目 pace
src/baseline.hpp  C++26 硬基线守卫（被强制包含进每个翻译单元）
src/png.hpp       窗口捕获 BGRA8 → PNG
src/agency.cpp    LAP：World 节点投影、action / command / input、render.snapshot
tools/probe_layout.cpp  headless 布局探针：solve 并打印 box；`bench` 测耗时，`history`/`mingli`/`xinpan` 测领域库，`popups` 查弹层诊断，`golden` 比 `tests/golden/layout.json` 的节点指纹与诊断
tools/probe_frame.cpp   窗口边框探针：客户端装饰 + 阴影边距下公开 API 的实际行为
scripts/lap_smoke.py     LAP 冒烟测试：启动应用，经 LAP 断言 74 项关键交互
scripts/build-deps.sh    tyme4cpp + libqimen → _prefix
```

## 接口

### 领域库 → 应用层：`ChartSource`

```cpp
class ChartSource {
public:
    virtual std::expected<qimen::ChartData, std::string>
    fetch(const qimen::ChartDataOptions &options, int jinkou_difen = -1) = 0;
};
```

默认实现 `QimenChartSource` 直接调用 `qimen::create_chart_data`（六种盘型的统一入口），
时盘直接起金口诀，心盘只借 `ChartData::jin_kou`，刻盘不再附带。只在 `request_key()` 变化时才重新 `fetch`。
领域库实现换成任何能产出 `qimen::ChartData` 的实现即可，`scene.cpp` 不用改。

### 领域库 → 应用层：`TermSource`

```cpp
class TermSource {
public:
    virtual std::optional<TermEntry> lookup(std::string_view key) = 0;
};
```

默认实现 `QimenTermSource` 查 libqimen 的 `content::*` 表（键是显示名，八神 / 九星 /
八门先用 `names::*_full_name` 把简称换成全名）；`help:<name>` 读 `assets/help/<name>.txt`。
此外支持 `geju:` / `shi_shen:` / `na_yin:` / `shen_sha:` / `wu_cheng:<表>:<名>`，
`TermEntry.blocks` 带编号/段落/间隔结构，`help:jinkou` 也是同一入口。
点击宫内符号、详情里的值都会发 `show_term`。

### 应用层 → 领域库：`Intent`

```cpp
struct Intent {
    enum class Kind {
        switch_pan,      // 切换盘型；value = qimen::PanType 的数值
        select_palace,   // 选中 / 取消选中宫位；value = 宫号 1–9
        activate,        // 触发一个功能节点（存盘、导出……）；target = 节点 id
        scroll,          // 右栏滚动；value = 逻辑像素增量
        step_field,      // 时间字段步进；target = "ctl.field.<year|month|day|hour|minute>"，
                         // value = ±1；target = "ctl.time.now" 且 value = 0 表示"此刻"
        set_ju,          // 自选局；value = 0 自动，1–9 阴遁 9..1 局，10–18 阳遁 1..9 局
        cycle_param,     // 盘型专属参数；target = "ctl.<param>"；value = ±1 方向
        show_term,       // 术语释义；target = "shen:符" / "xing:任" / "men:杜" /
                         // "gan:己" / "gong:4" / "stage:旺衰" / "help:<name>"
        dismiss_term,    // 关闭术语弹层
        edit_xinpan,     // 心盘草稿字段选值（Qt 式按钮行）；target = "ctl.xinpan.<field>"；value = 选项下标（0 起）
        apply_xinpan,    // 心盘草稿落地；target = "ctl.xinpan.<apply|fill|clear>"
        set_jinkou,      // 金口诀选课；target = "ctl.jinkou.<0..11>"；value = 地分索引
        select_subchart, // 山向副盘；target = "ctl.sub.<0..12>"；value = 副盘索引
        set_time,        // 直接设置排盘时间；target = "YYYY-MM-DD HH:MM"
        toggle_display,  // 工具列开关；target = "ctl.tool.<name>"
        set_rotation,    // 移星换斗；value = 1..7（再点同一个 = 还原）
        cycle_cr,        // 穿壬起课参数；target = "ctl.cr.<name>"
        edit_name,       // 命理姓名；target = "open" / "commit" / "cancel"
        window_control   // 窗口按钮；target = "win.min" / "win.max" / "win.close"
    };

    Kind kind = Kind::activate;
    std::string target; // 命中的节点 id（稳定 id，见下）
    int value = 0;
};
```

`main.cpp` 里的 sink 仍是演示用 mock；`activate` 的存盘 / 导出 / 历史接到本地
`HistoryStore`，其余动作仍只改 `ViewState`。`window_control` 不走 sink，由宿主
直接调窗口接口。

### 稳定节点 id

| id | 含义 |
|---|---|
| `nav.pan.<shi\|ke\|xin\|shanxiang\|chuanren\|mingli>` | 左栏盘型 |
| `ctl.time.now` | 此刻 |
| `ctl.ju.<prev\|next>` | 自选局（时盘 / 刻盘） |
| `ctl.degree.<prev\|next>` / `ctl.year.<prev\|next>` | 山向向度 / 年份 |
| `ctl.gender` | 命理性别 |
| `ctl.field.<year\|month\|day\|hour\|minute>.pick` | 顶栏时间字段下拉；命理盘下编辑出生时间（唯一入口） |
| `ctl.mingli.drill.pick.<dayun\|year\|month\|day\|hour>.<value>` | 命理右栏表格点选（大运 0 小运 / 1..9、流年、流月、流日完整索引、流时）；流日用 `day_index` 消歧；年月日在下方表格切换 |
| `ctl.name` | 命理姓名（点击进入编辑，Enter 提交 / Esc 取消） |
| `ctl.cr.<yongshen\|guiren\|nianming\|shike\|ziju>` | 穿壬起课参数（循环） |
| `ctl.rot.<1..7>` | 移星换斗（再点同一个 = 还原） |
| `ctl.xinpan.<deity\|star\|gate\|heaven_stem\|earth_stem>.<选项下标>` | 心盘布盘草稿按钮（Qt 五组按钮行：八神 0–7 / 九星 0–7 / 八门 0–7 / 天盘干 0–8 / 地盘干 0–8） |
| `ctl.xinpan.<apply\|fill\|clear>` | 应用 / 以此宫推算全盘 / 清除 |
| `ctl.jinkou.<0..11>` | 金口诀十二课 |
| `ctl.jinkou.jiang` / `ctl.jinkou.help` | 金口诀换将口径 / 说明 |
| `ctl.sub.<0..12>` | 山向副盘缩略图 |
| `ctl.detail.gong` | 宫位详解（弹该宫释义） |
| `ctl.detail.geju` | 宫位格局（弹 `geju:` 释义） |
| `ctl.tool.<tianmen\|life\|clear\|general_year\|general_month\|general_day\|general_hour\|xuannv\|earth\|human>` | 盘面工具列（外圈六种互锁 + 三个显示开关） |
| `ctl.theme` | 主题 浅色 / 深色（设置弹层的“切换”是 `ctl.settings.theme`） |
| `ctl.mini` | Mini / 完整模式切换（也可双击中宫；紧凑布局只在 Mini 的 1180+ 宽度显示） |
| `ctl.action.<save\|export\|history\|settings>` | 功能按钮（存盘 / 导出 / 历史 → `HistorySource`；设置 → 弹层） |
| `win.min` / `win.max` / `win.close` | 工具栏最右的窗口按钮（最小化 / 最大化 / 关闭） |
| `popup.scrim` / `popup.card.close` | 术语弹层遮罩与关闭 |
| `ctl.history.close` / `ctl.history.search` / `ctl.history.page.<prev\|next>` | 历史弹层：关闭 / 标题搜索（点击编辑） / 分页 |
| `ctl.history.item.<id>` / `ctl.history.delete.<id>` / `ctl.history.retry` | 历史弹层：恢复 / 删除 / 重试 |
| `ctl.history.filter` / `ctl.history.clear` / `ctl.history.clear.confirm` / `ctl.history.export` / `ctl.history.import` | 历史弹层：盘型筛选循环 / 清空确认 / 历史 JSON 导出导入 |
| `ctl.history.fav.<id>` / `ctl.history.note.<id>` / `ctl.history.note.commit.<id>` / `ctl.history.note.cancel.<id>` | 历史条目：收藏切换 / 备注编辑（Enter 提交、Esc 取消） |
| `ctl.history.save.title` / `ctl.history.save.note` / `ctl.history.save.confirm` / `ctl.history.save.cancel` | 存盘对话框：标题 / 备注编辑、保存、取消（存盘按钮先开它） |
| `ctl.settings.archive.export` / `ctl.settings.archive.import` | 设置弹层：导出当前盘 `.qimen` / 导入存档（固定 `导出目录/chart.qimen`） |
| `ctl.detail.gong` / `ctl.detail.geju` / `ctl.detail.tab.<n>` / `ctl.detail.close` | 宫位完整详解弹层：打开 / 格局页 / 页签 / 关闭（右键宫位也打开） |
| `ctl.xinpan.kun2.<0\|1>` | 坤 2 取局（2 局 / 5 局，`XinPanSource::kun2_options`） |
| `ctl.field.<year\|month\|day\|hour\|minute>.pick` | 顶部时间字段下拉（点开 `ctl.time.option.<value>` 选项面板；Esc / 遮罩关闭） |
| `ctl.time.option.<value>` / `ctl.time.picker.close` | 时间下拉的选项 / 关闭（面板根 `time.picker`） |
| `ctl.side.tab.<detail\|rotation\|sub\|jinkou\|mingli>` | 右栏页签：详情 / 移星换斗 / 向角度选局 / 金口诀 / 命理（按盘型可见） |
| `ctl.side.collapse.<side.*>` | 右栏卡片标题的 ▼/▶ 折叠开关（如 `ctl.side.collapse.side.detail`） |
| `ctl.mingli.shi_shen.<0\|1\|2\|3>` | 命理四柱十神（年份/月/日/时）→ `shi_shen:` 术语弹层 |
| `ctl.mingli.na_yin.<0\|1\|2\|3\|taiyuan\|minggong\|shengong>` | 命理四柱/胎元/命宫/身宫纳音 → `na_yin:` 术语弹层 |
| `ctl.mingli.shensha.<柱>.<k>` | 命理各柱神煞 → `shen_sha:` 术语弹层 |
| `ctl.mingli.drill.pick.dayun.<n>` / `year.<年>` / `month.<solar_m>` / `day.<days 下标>` / `hour.<时支>` | 命理面板（`MingLiPanel`）上的大运 / 流年 / 流月 / 流日 / 流时链接；沿用既有选择语义（大运重复格只首个可点；十神 / 纳音 / 神煞沿用 `ctl.mingli.shi_shen/na_yin/shensha.*`） |
| `ctl.mingli.panel.term.<t>.<r>.<c>.<b>.<k>` | 命理面板上的其它术语链接（地势、大运干支十神等）：dispatch 按面板 link 值试 `shi_shen:` / `na_yin:` / `shen_sha:` / `stage:` / `gan:` 前缀开术语弹层 |
| `ctl.history.date.from` / `ctl.history.date.to` / `ctl.history.date.clear` | 历史弹层日期范围（YYYY-MM-DD，点后编辑，Enter 提交 / Esc 取消；清除日期过滤） |
| `ctl.settings.about` / `ctl.about.close` | 设置里「关于」入口 / 关闭关于弹层（`about.*`） |
| `board.palace.<1..9>` | 九宫（宫内符号是它的子节点） |
| `board.grid` / `board.marks` | 九宫网格 / 盘外标记（覆盖盘面，命中时由应用映射回宫号） |
| `side.scroll` | 右栏滚动容器 |
| `top.*` / `side.detail.*` / `side.legend.*` / `side.pan.*` | 信息区（只读） |

## 盘面工具列

盘面右侧、垂直居中，结构与 Qt 版一致：

- **盘面工具**：天门地户（外圈）、长生状态、清除布盘（仅心盘）。
- **神将**：年 / 月 / 日 / 时（2×2），外圈按对应柱的地支起十二天将。
- **八神 · 诀**：玄女十六诀（外圈十二字环 + 宫内四维字；右键弹说明）、地八神、人八神。
  地八神 / 人八神默认关闭（与 Qt 一致）；旧 `last.json` / 历史快照没有新标记时迁移为关，
  新存盘后保留用户最后一次选择。

外圈六种互锁（天门地户 / 玄女 / 神将年·月·日·时），再点一次同一个等于关掉；
长生状态、地八神、人八神是独立开关。显隐矩阵：山向隐藏天门地户与长生状态，
穿壬隐藏天门地户与玄女，清除布盘只在心盘出现。开关状态会投影到 World
（`SELECTED` + `value` 为 `on` / `off`）。

## LAP（libliui Agency Protocol）

```sh
./build/yinpanqimen --agency /tmp/yinpanqimen.sock
# 或让 lap 自己拉起（它会自动传 --agency）
~/jing/libliui/scripts/lap probe --app ./build/yinpanqimen --capture /tmp/out.png --pretty
~/jing/libliui/scripts/lap run --app ./build/yinpanqimen --socket /tmp/yinpanqimen.sock --pid-file /tmp/yinpanqimen.pid
~/jing/libliui/scripts/lap session --socket /tmp/yinpanqimen.sock --script steps.jsonl
~/jing/libliui/scripts/lap stop --pid-file /tmp/yinpanqimen.pid
```

- **节点**：Scene 的稳定 id 就是 World 节点 id（`nav.pan.*`、`board.palace.*`、
  `ctl.*`、`win.*`、`side.scroll`、`chart.summary`、`yinpanqimen` 根），bounds 取自 Plan。
- **动作**：只有 `invoke`（与鼠标点击走同一个 `dispatch_target`）和
  `side.scroll` 的 `scroll`。
- **命令**：`pan.switch`、`time.shift`、`time.set`、`palace.select`、`term.show`、
  `jinkou.select`、`subchart.select`、`chart.summary`（只读）。
- **输入**：`input.inject` 的 pointer / key / text 走 `Window::inject_*`，与真实
  输入同一条回调路径；注入后立即同步 World。
- **图像**：`render.snapshot`（BGRA8 / PNG）。
- 参考 `AgencyFrameSnapshot` 已在 libliui 侧增加 `frame_generation`；本仓库内的
  复制件已回填，缓存帧仍可能较请求滞后，视觉验证仍按"取两次 / 看观察状态"或比较代次处理。
- 已接 `time.control`（World 时钟驱动动画：pause / step / resume / set_rate）、
  AT-SPI（host 自动投影，没有可访问性总线时自动降级）、host-only 静态信息与事件订阅；
  事件订阅由 `scripts/lap_events.py` 直接 socket 验证，AT-SPI 由
  `scripts/atspi_smoke.py` 验证。

## 验证

```sh
# 1. 应用自测：注入输入验证 命中 → 意图 → 状态（99 行 ok，含 29 项场景诊断）
WAYLAND_DISPLAY=wayland-1 XDG_RUNTIME_DIR=/run/user/1000 \
  ./build/yinpanqimen --selftest --quit-after-ms 25000

# 2. LAP 冒烟：启动应用，经 LAP 断言 74 项关键交互（约 10 s）
python3 scripts/lap_smoke.py

# 3. 本地存盘 / 历史 / 导出冒烟
python3 scripts/persistence_smoke.py

# 4. 运行时字体切换 / 历史字体恢复冒烟
python3 scripts/font_history_smoke.py

# 5. HTTP + SQLite 服务端历史冒烟（脚本自行启动参考服务）
python3 scripts/remote_history_smoke.py

# 6. 异步历史慢服务 / 离线 / 中途关闭冒烟
python3 scripts/async_history_smoke.py

# 7. 设置面板与运行时字体选择器冒烟
python3 scripts/settings_smoke.py

# 8. 跨启动恢复 last.json 冒烟
python3 scripts/last_state_smoke.py

# 9. 历史服务认证 / 分页 / 搜索冒烟
python3 scripts/auth_history_smoke.py

# 10. 心盘 overlay 跨启动冒烟
python3 scripts/xinpan_persist_smoke.py

# 10.5 TLS 自签历史服务 / outbox 后台重试 / 离线缓存
python3 scripts/offline_outbox_smoke.py
python3 scripts/tls_history_smoke.py

# 11. headless 性能基准 / 弹层诊断 / 应用内逐帧耗时
./build/yinpanqimen_probe bench
./build/yinpanqimen_probe history
./build/yinpanqimen_probe popups
./build/yinpanqimen_probe golden        # 比 tests/golden/layout.json；改动后 --write 更新
./build/yinpanqimen --stats --quit-after-ms 5000
```

实测（2026-12-21，第 43 轮通道化之后）：悬停 / 滚动动画帧 solve + 绘制中位 1.8 ms、
p90 2.2 ms（通道化前 3.1 / 3.8 ms）；静态帧 solve 0.4–0.5 ms；首帧冷启动约 16–50 ms。
`--stats` 的 `rebuilds A/B needs` 里纯动画帧不触发重建。libliui B-712 已优化 `lap`
透明窗口的 PNG 编码；自动化里判断状态仍优先用 `observe.snapshot`，截图只留一张。

## 已知限制

- 命理右栏面板（第 77 轮，B4）：libqimen 的 `MingLiPanel` 五张语义表（主表 / 大运·流年 / 流月 /
  流日 / 流时 + notes）在命理页签渲染，替代旧卡片拼接与旧列式表。tone→主题色
  （normal→text、muted→text_dim、accent→accent、gold→metal、五行→wood/fire/earth/
  metal/water、good→wood、bad→danger；selected 的 normal/gold/muted→accent）；
  size→TextRole（large→heading、body→label、small→caption、tiny→micro）；bold 无字重、
  row_span/col_span 当前全 1 未处理。主表（≤6 列）等宽网格铺满；密集表（>6 列）固定
  36px 单元格、横向滚动（`mingli.panel.scroll.<kind>`，滚轮在表上走横向滚动，换盘 /
  切盘型 / 恢复快照归零）。出生时间只在主界面顶栏；姓名 / 性别 / 生肖保留；流年 / 流月 / 流日 / 流时由右栏表格点选，不再有独立下钻步进器。
- 历史日期范围（第 71 轮，C2）：`HistoryListQuery.from/to`（含首尾，YYYY-MM-DD），
  本地与 HTTP 都支持；日期输入校验失败提示「日期格式应为 YYYY-MM-DD」且不改原值。

- 快捷键（第 66 轮，Qt 同口径）：←/↑ 上一时辰、→/↓ 下一时辰（刻盘一刻 10 分钟，
  命理盘改出生时间）；Ctrl+S 存盘（开存盘对话框）；Ctrl+H 历史；Esc 退出 Mini 或关最上
  层弹层（术语 / 关于 / 详解 / 存盘 / 历史 / 设置）。编辑框与时间下拉内不劫持。
- 窗口尺寸跨启动恢复走应用自己的 `<state-dir>/window.json`（不是 ViewSnapshot，不参与
  历史去重）；`--size` / 自测 / 截图时不恢复。关于弹层与设置里会显示配置文件
  （`last.json`）/ 历史文件 / 导出目录路径。

- B 组取舍（用户 2026-12-21 决定）：左栏线稿图标、右栏页签与卡片折叠、配色口径
  按 Qt 版；主题选项仍是我们自己的（浅色 / 深色 / contrast + `--accent` /
  `--brand` / `--theme-file`，不跟 Qt 的跟随系统 / 象牙白 / 暗夜黑）；命理「大运 ·
  流年」列式表格交 libqimen 出列式数据模块（界面仍是网格 + 下钻列表）。
- 时间字段是值 + ▾ 的 chip，点开的选项面板是居中弹层（不是贴字段的 popover）；
  选项范围：年 1900–2100、月 1–12、日按当月天数、时 0–23、分 0–59；「此刻」与
  自选局 ‹ › 保留原样。页面/主题配色走命名自定义色 `sihai.*`（light/dark 两套）。

- 主题是 22 个固定语义色 + 命名自定义色、字号仍是 9 个 `TextRole`；字体族可
  用 `--font-*` 在应用级选择，盘面角色用 alternate 按节点切换（只有
  default/alternate 两个角色）。颜色/度量可用 `Theme::with_color` /
  `with_metric` 覆盖，主题文件可覆盖；阴影 / 渐变由 custom leaf 用 Canvas 画。
- 历史 / 存档导入导出没有文件选择对话框：统一走 `<导出目录>/qimen-history.json`
  （历史）与 `<导出目录>/chart.qimen`（当前盘存档），路径会出现在提示里；存盘先弹
  标题/备注对话框，同签名（请求 + 心盘 overlay）再去重替换；玄女说明仍抄自 Qt。
- 宫位完整详解里 libliui 没有字重，术语块的粗体 span 用强调色近似；`wu_cheng:san_qi`
  也接进了「干支」页。
- 盘面符号字号：紧凑布局里两字干用 `Style::text_scale = 0.85` 缩小，缩略图用
  `Fill + aspect = 1`（不再固定 56px），1100×720 与 1024×680 诊断都已归零；
  固定高度的按钮 / 胶囊文字已接入 `Layout::shrink_text`（高度不足时自动缩小）；最小尺寸仍为 1024×680（`shrink_text` 只按高度收缩，不解决宽度溢出）。
- 外圈竖排位只有 44px 高，五个字放不下，竖排时取前 3 字（月将全名 / 天将 + 地支）；
  完整的十二位文本仍在右栏卡片里。
- 过渡：曲线 / 弹簧、`Style` 颜色插值与 Scene 动画值通道都已采用（B-715…B-731、
  第 43 轮）；纯动画帧只推进通道并重新 solve，不重建 Scene；胶囊按钮的悬停底色
  用 `fill_mix` + amount_channel；盘型切换是旧盘上层淡出的交叉淡化（约 250 ms）。
  仍没有求解器自动时钟（通道值由宿主每帧推进）；弹层没有毛玻璃；节点级缩放
  （`Style::scale` / `scale_channel`）已接入按压缩放，字号仍有 `text_scale`。
- 最小化、标题栏拖动、窗口菜单走的是与已验证按钮相同的代码路径，但没有自动化验证。
- 只在 scale 1.5 的 Wayland 会话里验证过；触屏 / 平板输入与真实 IME 未验证。

## 许可证

MIT，见 [LICENSE](LICENSE)。

## 文档

| 文档 | 内容 |
|---|---|
| [docs/BACKEND-HANDOFF.md](docs/BACKEND-HANDOFF.md) | **全栈交接书**（第 78 轮重写，历史记录）：现状、待办与归属、代码地图、改动流程、接口约定、验证基线、明确不做 |
| [docs/HANDOVER.md](docs/HANDOVER.md) | 交接心得（历史）：边界、领域库待办要点、libliui 三个新接口、最容易踩的坑、没验证过的 |
| [docs/history/README.md](docs/history/README.md) | **历史归档索引**：所有已完成 / 历史文档都在 `docs/history/`（DEVLOG、QT-PARITY-AUDIT、FRAMEWORK-NOTES、USAGE-NOTES、逐轮交接记录、libliui 复验记录、已修条目） |
| [AGENTS.md](AGENTS.md) | 项目记忆：用户决定、环境与构建、巽为风能力边界、坑、libqimen 要点 |

已完成 / 历史文档（全部在 `docs/history/`）：[DEVLOG](docs/history/DEVLOG.md)、
[QT-PARITY-AUDIT](docs/history/QT-PARITY-AUDIT.md)、
[FRAMEWORK-NOTES](docs/history/FRAMEWORK-NOTES.md)、
[USAGE-NOTES](docs/history/USAGE-NOTES.md)、
[HANDOVER 第 60–77 轮](docs/history/HANDOVER-ROUNDS-60-77.md)、
[AGENTS 第 64–77 轮](docs/history/AGENTS-ROUNDS-60-77.md)。
