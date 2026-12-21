# yinpanqimen

用 libliui 的**巽为风**（`libliui/xun.hpp`）画的阴盘奇门前端。只画界面、只留接口，
排盘与业务在后端。

![浅色·时盘·选中巽4](docs/screenshots/light-shi-selected.png)

## 界面结构

```text
┌──────────────────────────────────────────────────────────────────────┐
│ 工具栏：年-月-日 时:分 步进 · 此刻 · 自选局/盘型参数 ········ 存盘 导出 历史 │
├──────────────────────────────────────────────────────────────────────┤
│ 顶部信息区：公历/农历/节气/局数/月将 · 四柱（干支五行色）· 旬首/值符/值使/马星/空亡 │
├──────────┬────────────────────────────────────────┬──────────────────┤
│ 左栏     │ 中间：九宫盘面                          │ 右栏             │
│ 六种盘型 │ 盘型条：盘型 · 摘要 · 时间/自选局/参数控件 │ 盘型专属信息     │
│ 时/刻/心 │ 九宫：每宫三行三列 · 长生注音 · 四害着色  │ 选中宫详情        │
│ 山向/穿壬│ 盘外：外圈十二位 · 暗干带 · 四角驿马     │ 图例 · 功能按钮   │
│ 命理     │ 中宫留空；心盘未布的宫显示淡色底图       │ （可滚动）        │
└──────────┴────────────────────────────────────────┴──────────────────┘
```

## 构建与运行

```sh
./scripts/build-deps.sh                    # tyme4cpp + libqimen → ./_prefix
cmake -S . -B build -G Ninja && cmake --build build -j 8

WAYLAND_DISPLAY=wayland-1 XDG_RUNTIME_DIR=/run/user/1000 \
  ./build/yinpanqimen --pan 1 --select 4 --screenshot /tmp/out.png
```

| 参数 | 含义 |
|---|---|
| `--pan 1..6` | 时盘 / 刻盘 / 心盘 / 山向 / 穿壬 / 命理 |
| `--time "YYYY-MM-DD HH:MM"` | 排盘时间 |
| `--select 0..9` | 初始选中宫 |
| `--theme light\|dark` | 主题（默认浅色 Paper） |
| `--size WxH` | 窗口逻辑尺寸（默认 1440×900，最小 1024×680；窄于 1180 进入紧凑布局） |
| `--screenshot PATH` | 捕获一帧写 PNG 后退出 |
| `--quit-after-ms N` | 超时退出 |
| `--selftest` | 前端自测：注入输入验证 命中 → 意图 → 状态 链路 |
| `--stats` | 逐帧打印 solve / draw / scroll 耗时，退出时汇总 |
| `--term "xing:任"` | 启动时直接打开一条术语释义（演示用） |
| `--ring none\|tianmen\|xuannv\|year\|month\|day\|hour` | 外圈模式 |
| `--sheet` | 窗口内衬页（内缩 + 圆角 + 投影） |
| `--ssd` | 退回服务端装饰（KWin 标题栏）；默认是客户端装饰：圆角、外框阴影，窗口按钮在工具栏最右 |

依赖：libliui 源码树与构建目录（`LIBLIUI_ROOT` / `LIBLIUI_BUILD`，默认
`~/jing/libliui` 与其 `build/`）、项目内 `_prefix` 里的 qimen / tyme、zlib。
编译基线统一 `-O3 -march=native`。

## 目录

```text
src/main.cpp      窗口宿主、输入、状态层、自测
src/scene.cpp     纯函数：ViewState + ChartData → 巽为风 Scene（只写作者值）
src/leaves.cpp    custom leaf：分隔线 / 卡片 / 指示条 / 空亡圈 / 色块 / 盘外标记
src/view.hpp      ViewState：界面此刻长什么样的显式输入
src/backend.hpp   ChartSource 后端接口（默认包 libqimen）
src/intent.hpp    Intent / IntentSink：前端 → 后端的意图
src/palette.hpp   显示用映射（单字 → 五行色、盘型顺序、九宫网格、盘面几何）
src/png.hpp       窗口捕获 BGRA8 → PNG
src/motion.hpp    动画曲线：Bezier（standard / emphasized / exit）+ Spring + pace
src/terms.cpp     术语释义（默认实现查 libqimen content 表）
src/agency.cpp    LAP：World 节点投影、action / command / input、render.snapshot
tools/probe_layout.cpp  headless 布局探针：只 solve 并打印节点 box；`bench` 模式测 solve 耗时
scripts/lap_smoke.py     LAP 冒烟测试：启动应用，经 LAP 断言 31 项关键交互
scripts/build-deps.sh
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

默认实现 `QimenChartSource` 直接调用 `qimen::create_chart_data`（六种盘型的统一入口）。
后端接手时换成任何能产出 `qimen::ChartData` 的实现即可，`scene.cpp` 不用改。

### 后端 → 前端：`TermSource`

```cpp
class TermSource {
public:
    virtual std::optional<TermEntry> lookup(std::string_view key) = 0;
};
```

默认实现 `QimenTermSource` 查 libqimen 的 `content::*` 表（键是显示名，八神 / 九星 /
八门先用 `names::*_full_name` 把简称换成全名）。点击宫内符号、详情里的值都会发
`show_term`。

### 前端 → 后端：`Intent`

```cpp
struct Intent {
    enum class Kind {
        switch_pan,     // 盘型；value = PanType 数值
        select_palace,  // 宫位；value = 宫号
        activate,       // 功能节点；target = 节点 id
        scroll,         // 右栏滚动；value = 像素增量
        step_field,     // 时间字段步进；target = ctl.field.*；value = ±1；ctl.time.now = 此刻
        set_ju,         // 自选局；value = 0 自动 / 1–9 阴 9..1 / 10–18 阳 1..9
        cycle_param,    // 盘型参数；target = ctl.*；value = ±1 方向
        show_term,      // 术语释义；target = "shen:符" / "xing:任" / "men:杜" /
                        // "gan:己" / "gong:4" / "stage:旺衰"
        dismiss_term,   // 关闭术语弹层
        edit_xinpan,    // 心盘草稿字段步进；target = "ctl.xinpan.<field>"；value = ±1
        apply_xinpan,   // 心盘草稿落地；target = "ctl.xinpan.<apply|fill|clear>"
        set_jinkou,     // 金口诀选课；target = "ctl.jinkou.<0..11>"；value = 地分索引
        toggle_display, // 工具列开关；target = "ctl.tool.<name>"
        set_rotation,   // 移星换斗；value = 1..7（再点同一个 = 还原）
        cycle_cr,       // 穿壬起课参数；target = "ctl.cr.<name>"
        edit_name       // 命理姓名；target = "open" / "commit" / "cancel"
        select_subchart // 山向副盘；target = "ctl.sub.<0..12>"；value = 副盘索引
    };
    Kind kind;
    std::string target;  // 命中的稳定节点 id
    int value;           // 盘型数值 / 宫号 / 滚动像素增量
};
```

`main.cpp` 里的 sink 是演示用 mock：只改 `ViewState`、不含业务。

### 稳定节点 id

| id | 含义 |
|---|---|
| `nav.pan.<shi\|ke\|xin\|shanxiang\|chuanren\|mingli>` | 左栏盘型 |
| `ctl.field.<year\|month\|day\|hour\|minute>.<prev\|next>` | 时间字段步进 |
| `ctl.time.now` | 此刻 |
| `ctl.ju.<prev\|next>` | 自选局（时盘 / 刻盘） |
| `ctl.degree.*` / `ctl.year.*` | 山向向度 / 年份 |
| `ctl.gender` / `ctl.shike` / `ctl.guiren` | 命理性别 / 穿壬时家 / 贵人 |
| `ctl.action.<save\|export\|history>` | 功能按钮（只画） |
| `ctl.xinpan.<deity\|star\|gate\|heaven_stem\|earth_stem>.<prev\|next>` | 心盘布盘草稿 |
| `ctl.xinpan.<apply\|fill\|clear>` | 应用 / 以此宫推算全盘 / 清除 |
| `ctl.ring` | 外圈 天门地户 / 玄女 |
| `ctl.jinkou.<0..11>` | 金口诀十二课 |
| `ctl.sub.<0..12>` | 山向副盘缩略图 |
| `popup.scrim` / `popup.card.close` | 术语弹层遮罩与关闭 |
| `win.min` / `win.max` / `win.close` | 工具栏最右的窗口按钮（最小化 / 最大化 / 关闭） |
| `ctl.detail.gong` | 宫位详解（弹该宫释义） |
| `ctl.rot.<1..7>` | 移星换斗（再点同一个 = 还原） |
| `ctl.cr.<yongshen\|guiren\|nianming\|shike\|ziju>` | 穿壬起课参数（循环） |
| `ctl.name` | 命理姓名（点击进入编辑，Enter 提交 / Esc 取消） |
| `ctl.mingli.<year\|month\|day\|hour\|minute>.<prev\|next>` | 命理出生时间步进 |
| `ctl.theme` | 主题 浅色 / 深色 |
| `ctl.tool.<tianmen\|life\|clear\|general_year\|general_month\|general_day\|general_hour\|xuannv\|earth\|human>` | 盘面工具列（外圈六种互锁 + 三个显示开关） |
| `board.palace.<1..9>` | 九宫（宫内符号是它的子节点） |
| `board.grid` / `board.marks` | 九宫网格 / 盘外标记（覆盖盘面，命中时由应用映射回宫号） |
| `side.scroll` | 右栏滚动容器 |
| `side.actions.<save\|load\|export\|history>` | 功能按钮（只画） |
| `top.*` / `side.detail.*` / `side.legend.*` / `side.pan.*` | 信息区（只读） |

## 盘面工具列

盘面右侧、垂直居中，结构与 Qt 版一致：

- **盘面工具**：天门地户（外圈）、长生状态、清除布盘（仅心盘）。
- **神将**：年 / 月 / 日 / 时（2×2），外圈按对应柱的地支起十二天将。
- **八神 · 诀**：玄女十六诀（外圈十二字环 + 宫内四维字）、地八神、人八神。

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
  `ctl.*`、`side.scroll`、`chart.summary`、`yinpanqimen` 根），bounds 取自 Plan。
- **动作**：只有 `invoke`（与鼠标点击走同一个 `dispatch_target`）和
  `side.scroll` 的 `scroll`。
- **命令**：`pan.switch`、`time.shift`、`time.set`、`palace.select`、`term.show`、
  `jinkou.select`、`subchart.select`、`chart.summary`（只读）。
- **输入**：`input.inject` 的 pointer / key / text 走 `Window::inject_*`，与真实
  输入同一条回调路径。
- **图像**：`render.snapshot`（BGRA8 / PNG）。
- 未接：`time.control`、AT-SPI、host-only 节点、事件订阅。

## 已知限制

- 颜色只有主题的 22 个语义色、字号只有 9 个 `TextRole`、字体族不可选（巽为风 Style
  的边界）；阴影 / 渐变等质感由 custom leaf 用 Canvas 画。
- 盘面符号字号固定，窗口太小时宫内文字会溢出（已设最小尺寸）。
- 每帧重新 `solve`（约 300 节点），状态变化时重建 Scene；尚未接 `LayoutCache`。
- 未接 World / LAP / AT-SPI；节点 id 已按稳定字符串设计，可直接映射到 World 节点。
- 外圈竖排位只有 44px 高，五个字放不下，竖排时取前 3 字（月将全名 / 天将 + 地支）；
  完整的十二位文本仍在右栏卡片里。
