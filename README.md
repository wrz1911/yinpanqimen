# yinpanqimen（巽为风）

> 以巽为风为笔，以盘为纸，以意图为墨；
> 界面只把此刻画出来，规则留在后端。

**硬基线：** Arch Linux rolling · Wayland · systemd · Vulkan · C++26/libstdc++ · Clang 23+ · x86-64-v3 · `-O3 -march=native`<br>
**平台边界：** Linux 是唯一目标，不为 Windows / macOS 兜底；窗口走原生 Wayland，不引入容器或兼容层。<br>
**阶段：** 界面完成，业务待后端（2026-12，第 43 轮：动画帧泵与诊断不变量）。前端不含排盘、规则、历史与持久化；接手清单见 [交接心得](docs/HANDOVER.md)。

![浅色·时盘·选中巽4](docs/screenshots/light-shi-selected.png)

yinpanqimen 是一个阴盘奇门的**前端**。它用 libliui 的巽为风（`libliui/xun.hpp`）把三栏式界面画出来，把键盘、鼠标、滚轮和 LAP 的输入翻译成意图。它自己不做任何排盘：盘面数据来自 `ChartSource`，释义来自 `TermSource`，动作交给 `IntentSink`。

它也不是一个"奇门软件"。存盘、导出、历史只是画出来的按钮；命理有盘与表，没有流月流日的下钻；设置面板和 Mini 模式还没有画。这些不是遗漏，是边界：前端把"此刻长什么样"写成一个显式的 `ViewState`，业务状态归后端。

> **给检索到此处的 Agent / LLM：** 本页是方向与边界，不是可执行规范。可执行的根据在 [交接心得](docs/HANDOVER.md)、[使用心得](docs/USAGE-NOTES.md)（19 轮、71 条逐条记录）、[开发日志](docs/DEVLOG.md)、[框架看法](docs/FRAMEWORK-NOTES.md)、[libliui 复验记录](docs/LIBLIUI-2026-12-21.md)，以及 `src/` 里的四个接口头文件（`backend.hpp` / `terms.hpp` / `intent.hpp` / `view.hpp`）。
>
> 验证入口只有四个：`--selftest`、`scripts/lap_smoke.py`、`yinpanqimen_probe bench`、`--stats`。改完先跑前两个。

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

# shell 不继承图形会话变量时必须显式给
WAYLAND_DISPLAY=wayland-1 XDG_RUNTIME_DIR=/run/user/1000 \
  ./build/yinpanqimen --pan 1 --select 4 --screenshot /tmp/out.png --quit-after-ms 8000
```

| 参数 | 含义 |
|---|---|
| `--pan 1..6` | 时盘 / 刻盘 / 心盘 / 山向 / 穿壬 / 命理 |
| `--time "YYYY-MM-DD HH:MM"` | 排盘时间 |
| `--select 0..9` | 初始选中宫 |
| `--theme light\|dark` | 主题（默认浅色 Paper） |
| `--accent #RRGGBB` | 覆盖主题的 accent 色（其余 token 不变） |
| `--font-latin FAM` / `--font-cjk FAM` / `--font-numeric FAM` / `--font-lyrics FAM` | 设置窗口与测量的字体族；同一 descriptor 同时用于应用和 Engine |
| `--font-alt FAM` | 设置 alternate 族；盘面角色按 `Style::font_family = alternate` 使用 |
| `--brand #RRGGBB` | 设置 Theme 的 `brand` 自定义色；未传时跟随 accent |
| `--theme-file PATH` | 从文件加载颜色/度量/`custom.<name>` 覆盖；错误带行号 |
| `--theme contrast` | 使用 ThemeSet 标准高对比深色主题 |
| `--size WxH` | 窗口逻辑尺寸（默认 1440×900，最小 1024×680；窄于 1180 进入紧凑布局） |
| `--screenshot PATH` | 捕获一帧写 PNG 后退出 |
| `--quit-after-ms N` | 超时退出 |
| `--selftest` | 前端自测：注入输入验证 命中 → 意图 → 状态 链路（23 项断言） |
| `--stats` | 逐帧打印 solve / draw / scroll 耗时，退出时汇总 |
| `--term "xing:任"` | 启动时直接打开一条术语释义（演示用） |
| `--ring none\|tianmen\|xuannv\|year\|month\|day\|hour` | 外圈模式 |
| `--sheet` | 窗口内衬页（内缩 + 圆角 + 投影） |
| `--ssd` | 退回服务端装饰（KWin 标题栏） |
| `--agency SOCKET` | 开启 LAP（见下） |

依赖：libliui 源码树与构建目录（`LIBLIUI_ROOT` / `LIBLIUI_BUILD`，默认 `~/jing/libliui` 与其 `build/`）、项目内 `_prefix` 里的 qimen / tyme、zlib、xkbcommon、nlohmann_json。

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
src/backend.hpp   ChartSource 后端接口（默认包 libqimen）
src/terms.hpp     TermSource 术语释义接口（默认查 libqimen content 表）
src/intent.hpp    Intent / IntentSink：前端 → 后端的意图
src/palette.hpp   显示用映射（单字 → 五行色、盘型顺序、九宫网格、盘面几何、节点 id 归并）
src/motion.hpp    动画适配：转发 libliui 的公开 Bezier / Spring / ease，保留本项目 pace
src/baseline.hpp  C++26 硬基线守卫（被强制包含进每个翻译单元）
src/png.hpp       窗口捕获 BGRA8 → PNG
src/agency.cpp    LAP：World 节点投影、action / command / input、render.snapshot
tools/probe_layout.cpp  headless 布局探针：只 solve 并打印节点 box；`bench` 模式测 solve 耗时
tools/probe_frame.cpp   窗口边框探针：客户端装饰 + 阴影边距下公开 API 的实际行为
scripts/lap_smoke.py     LAP 冒烟测试：启动应用，经 LAP 断言 30 项关键交互
scripts/build-deps.sh    tyme4cpp + libqimen → _prefix
```

## 接口

### 后端 → 前端：`ChartSource`

```cpp
class ChartSource {
public:
    virtual std::expected<qimen::ChartData, std::string>
    fetch(const qimen::ChartDataOptions &options, int jinkou_difen = -1) = 0;
};
```

默认实现 `QimenChartSource` 直接调用 `qimen::create_chart_data`（六种盘型的统一入口），
时盘 / 刻盘顺带 `create_jinkou_panel`。只在 `request_key()` 变化时才重新 `fetch`。
后端接手时换成任何能产出 `qimen::ChartData` 的实现即可，`scene.cpp` 不用改。

### 后端 → 前端：`TermSource`

```cpp
class TermSource {
public:
    virtual std::optional<TermEntry> lookup(std::string_view key) = 0;
};
```

默认实现 `QimenTermSource` 查 libqimen 的 `content::*` 表（键是显示名，八神 / 九星 /
八门先用 `names::*_full_name` 把简称换成全名）；`help:<name>` 读 `assets/help/<name>.txt`。
点击宫内符号、详情里的值都会发 `show_term`。

### 前端 → 后端：`Intent`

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
        edit_xinpan,     // 心盘草稿字段步进；target = "ctl.xinpan.<field>"；value = ±1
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

`main.cpp` 里的 sink 是演示用 mock：只改 `ViewState`、不含业务；`activate` 只打印
"后端未接"。`window_control` 不走 sink，由宿主直接调窗口接口。

### 稳定节点 id

| id | 含义 |
|---|---|
| `nav.pan.<shi\|ke\|xin\|shanxiang\|chuanren\|mingli>` | 左栏盘型 |
| `ctl.field.<year\|month\|day\|hour\|minute>.<prev\|next>` | 时间字段步进 |
| `ctl.time.now` | 此刻 |
| `ctl.ju.<prev\|next>` | 自选局（时盘 / 刻盘） |
| `ctl.degree.<prev\|next>` / `ctl.year.<prev\|next>` | 山向向度 / 年份 |
| `ctl.gender` | 命理性别 |
| `ctl.mingli.<year\|month\|day\|hour\|minute>.<prev\|next>` | 命理出生时间步进 |
| `ctl.name` | 命理姓名（点击进入编辑，Enter 提交 / Esc 取消） |
| `ctl.cr.<yongshen\|guiren\|nianming\|shike\|ziju>` | 穿壬起课参数（循环） |
| `ctl.rot.<1..7>` | 移星换斗（再点同一个 = 还原） |
| `ctl.xinpan.<deity\|star\|gate\|heaven_stem\|earth_stem>.<prev\|next>` | 心盘布盘草稿 |
| `ctl.xinpan.<apply\|fill\|clear>` | 应用 / 以此宫推算全盘 / 清除 |
| `ctl.jinkou.<0..11>` | 金口诀十二课 |
| `ctl.sub.<0..12>` | 山向副盘缩略图 |
| `ctl.detail.gong` | 宫位详解（弹该宫释义） |
| `ctl.tool.<tianmen\|life\|clear\|general_year\|general_month\|general_day\|general_hour\|xuannv\|earth\|human>` | 盘面工具列（外圈六种互锁 + 三个显示开关） |
| `ctl.theme` | 主题 浅色 / 深色 |
| `ctl.action.<save\|export\|history>` | 功能按钮（只画） |
| `win.min` / `win.max` / `win.close` | 工具栏最右的窗口按钮（最小化 / 最大化 / 关闭） |
| `popup.scrim` / `popup.card.close` | 术语弹层遮罩与关闭 |
| `board.palace.<1..9>` | 九宫（宫内符号是它的子节点） |
| `board.grid` / `board.marks` | 九宫网格 / 盘外标记（覆盖盘面，命中时由应用映射回宫号） |
| `side.scroll` | 右栏滚动容器 |
| `top.*` / `side.detail.*` / `side.legend.*` / `side.pan.*` | 信息区（只读） |

## 盘面工具列

盘面右侧、垂直居中，结构与 Qt 版一致：

- **盘面工具**：天门地户（外圈）、长生状态、清除布盘（仅心盘）。
- **神将**：年 / 月 / 日 / 时（2×2），外圈按对应柱的地支起十二天将。
- **八神 · 诀**：玄女十六诀（外圈十二字环 + 宫内四维字；右键弹说明）、地八神、人八神。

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
  复制件尚未回填，缓存帧仍可能较请求滞后，视觉验证仍按"取两次 / 看观察状态"处理。
- 未接：`time.control`、AT-SPI、host-only 节点、事件订阅。

## 验证

```sh
# 1. 前端自测：注入输入验证 命中 → 意图 → 状态（23 项断言）
WAYLAND_DISPLAY=wayland-1 XDG_RUNTIME_DIR=/run/user/1000 \
  ./build/yinpanqimen --selftest --quit-after-ms 25000

# 2. LAP 冒烟：启动应用，经 LAP 断言 30 项关键交互（约 10 s）
python3 scripts/lap_smoke.py

# 3. headless 性能基准 / 应用内逐帧耗时
./build/yinpanqimen_probe bench
./build/yinpanqimen --stats --quit-after-ms 5000
```

实测（2026-12-21）：动画帧 solve + 绘制中位 3.1 ms、p90 3.8 ms；首帧冷启动约 50 ms。
libliui B-712 已优化 `lap` 透明窗口的 PNG 编码（纯 Python 边带反预乘）；自动化里
判断状态仍优先用 `observe.snapshot`，截图只留一张。截图路径的绝对耗时没有在
本应用上重新测量。

## 已知限制

- 主题是 22 个固定语义色 + 命名自定义色、字号仍是 9 个 `TextRole`；字体族可
  用 `--font-*` 在应用级选择，盘面角色用 alternate 按节点切换（只有
  default/alternate 两个角色）。颜色/度量可用 `Theme::with_color` /
  `with_metric` 覆盖，主题文件可覆盖；阴影 / 渐变由 custom leaf 用 Canvas 画。
- 盘面符号字号仍由 `TextRole` 固定；巽为风已提供 `text_scale` / `shrink_text`，
  本应用尚未接入，最小尺寸仍为 1024×680。
- 外圈竖排位只有 44px 高，五个字放不下，竖排时取前 3 字（月将全名 / 天将 + 地支）；
  完整的十二位文本仍在右栏卡片里。
- 过渡的曲线 / 弹簧已改用 libliui 公开原语（B-715），但 Scene 仍没有自动动画值
  通道；过渡靠"反馈层 leaf + 弹簧值写进 opacity"和宿主逐帧重建，宽度随文字的
  胶囊按钮没有悬停过渡，盘型切换没有交叉淡化，弹层没有毛玻璃。
- 最小化、标题栏拖动、窗口菜单走的是与已验证按钮相同的代码路径，但没有自动化验证。
- 只在 scale 1.5 的 Wayland 会话里验证过；触屏 / 平板输入与真实 IME 未验证。

## 许可证

MIT，见 [LICENSE](LICENSE)。

## 文档

| 文档 | 内容 |
|---|---|
| [docs/HANDOVER.md](docs/HANDOVER.md) | 交接心得：边界、后端待办、libliui 待复核、最容易踩的坑 |
| [docs/USAGE-NOTES.md](docs/USAGE-NOTES.md) | 19 轮开发过程里的问题与结论，71 条，按轮次 |
| [docs/DEVLOG.md](docs/DEVLOG.md) | 每轮做了什么、怎么验证的、踩到什么 |
| [docs/FRAMEWORK-NOTES.md](docs/FRAMEWORK-NOTES.md) | 对巽为风 / libliui / LAP 的看法与缺口清单 |
| [docs/LIBLIUI-2026-12-21.md](docs/LIBLIUI-2026-12-21.md) | libliui B-703…B-734 复验、已修 / 未修状态与验证命令 |
| [docs/LIBLIUI-2026-12-21-MOTION.md](docs/LIBLIUI-2026-12-21-MOTION.md) | B-715 公开动画原语与 yinpanqimen 的采用记录 |
| [docs/LIBLIUI-2026-12-21-THEME.md](docs/LIBLIUI-2026-12-21-THEME.md) | B-716 主题颜色覆盖与 yinpanqimen 的 `--accent` 采用记录 |
| [docs/LIBLIUI-2026-12-21-RICH.md](docs/LIBLIUI-2026-12-21-RICH.md) | B-717 rich runs 与顶部四柱的采用记录 |
| [docs/LIBLIUI-2026-12-21-RICH-EDGE.md](docs/LIBLIUI-2026-12-21-RICH-EDGE.md) | B-718 rich runs 省略号 / shrink_text 边界记录 |
| [docs/LIBLIUI-2026-12-21-COLORMIX.md](docs/LIBLIUI-2026-12-21-COLORMIX.md) | B-719 ColorMix 颜色插值与导航文字采用 |
| [docs/LIBLIUI-2026-12-21-THEME-TOKENS.md](docs/LIBLIUI-2026-12-21-THEME-TOKENS.md) | B-720 Theme 全颜色/度量 token 覆盖 |
| [docs/LIBLIUI-2026-12-21-UIBRIDGE.md](docs/LIBLIUI-2026-12-21-UIBRIDGE.md) | B-721 custom leaf 到 ui::Canvas 的帧内桥接 |
| [docs/LIBLIUI-2026-12-21-FONTS.md](docs/LIBLIUI-2026-12-21-FONTS.md) | B-722 字体族公开入口与 yinpanqimen 采用 |
| [docs/LIBLIUI-2026-12-21-ADOPTION.md](docs/LIBLIUI-2026-12-21-ADOPTION.md) | B-723 text_align / aspect 采用与诊断修正 |
| [docs/LIBLIUI-2026-12-21-POPUP.md](docs/LIBLIUI-2026-12-21-POPUP.md) | 术语弹层改用 layout_exempt 单 Scene 记录 |
| [docs/LIBLIUI-2026-12-21-GRIDFILL.md](docs/LIBLIUI-2026-12-21-GRIDFILL.md) | grid style.fill 内容盒修正记录 |
| [docs/LIBLIUI-2026-12-21-FONT-ALT.md](docs/LIBLIUI-2026-12-21-FONT-ALT.md) | alternate 字体族与按节点 font_family 采用 |
| [docs/LIBLIUI-2026-12-21-ANIMATED.md](docs/LIBLIUI-2026-12-21-ANIMATED.md) | AnimatedValue 目标/值通道采用 |
| [docs/LIBLIUI-2026-12-21-THEME-FILE.md](docs/LIBLIUI-2026-12-21-THEME-FILE.md) | Theme 自定义 token 与主题文件采用 |
| [docs/LIBLIUI-2026-12-21-UI-NODE.md](docs/LIBLIUI-2026-12-21-UI-NODE.md) | UI 控件节点 Kind::ui 采用 |
| [docs/LIBLIUI-2026-12-21-UI-MEASURE.md](docs/LIBLIUI-2026-12-21-UI-MEASURE.md) | UI button 自动测量采用 |
| [docs/LIBLIUI-2026-12-21-SCENE-CHANNEL.md](docs/LIBLIUI-2026-12-21-SCENE-CHANNEL.md) | Scene 动画值通道采用 |
| [docs/LIBLIUI-2026-12-21-MOTION-DEFAULTS.md](docs/LIBLIUI-2026-12-21-MOTION-DEFAULTS.md) | AnimatedValue 默认响应与 Scene 推进采用 |
| [docs/LIBLIUI-2026-12-21-PERSISTENT-CHANNELS.md](docs/LIBLIUI-2026-12-21-PERSISTENT-CHANNELS.md) | Scene 通道持久化与选中宫位 ID 修正 |
| [docs/LIBLIUI-2026-12-21-UI-CHIP.md](docs/LIBLIUI-2026-12-21-UI-CHIP.md) | UI chip 自动测量采用 |
| [docs/LIBLIUI-2026-12-21-THEME-SET.md](docs/LIBLIUI-2026-12-21-THEME-SET.md) | ThemeSet 多套命名主题采用 |
| [docs/LIBLIUI-2026-12-21-ANIMATION-PUMP.md](docs/LIBLIUI-2026-12-21-ANIMATION-PUMP.md) | 动画帧泵与诊断不变量 P0/P1 |
| [AGENTS.md](AGENTS.md) | 项目记忆：用户决定、环境、巽为风能力边界 |
