# yinpanqimen · 项目记忆

## 目标与边界

用 libliui 的**巽为风**（`libliui/xun.hpp`）画一个三栏式阴盘奇门前端：左栏六种盘型、
顶部信息区、中间九宫盘面、右栏信息与功能区。

- 前端只负责"画"和"把输入翻译成意图"；排盘与规则在后端。存盘 / 历史 /
  导出已有 `HistoryStore` 本地最小实现（`--state-dir`）。
- 后端接口是 `ChartSource`（默认实现直接包 libqimen 的 `create_chart_data`）与
  `IntentSink`。前端不含任何业务状态机。
- 这是一次框架实验：巽为风与 Canvas 都还不成熟，做不成由后端接手。

## 用户决定（2026-12-21）

| 项 | 决定 |
|---|---|
| 位置 | 独立项目 `~/jing/yinpanqimen`（不放在 libliui 仓库内） |
| 数据 | 链接真实 libqimen |
| 交互 | 做一层最小状态（悬停 / 选中 / 切盘型 / 滚轮 / 意图回调），不含业务 |
| 验证 | 在用户当前 Wayland 会话里跑并截图 |
| 视觉 | 浅色（Paper）默认、克制、不追求华丽；允许 custom leaf 用 Canvas 补质感 |
| 编译基线 | **C++26 硬基线**（CMake `cxx_std_26` + `src/baseline.hpp` 强制包含守卫；依赖脚本显式传 26）；本项目与领域依赖统一 `-O3 -march=native` |
| 时间口径 | 不做真太阳时 / 时区换算；直接用输入的时辰 / 本地时间 |
| 交接 | 前端功能到第 19 轮；第 21–43 轮是 libliui B-703…B-734 的复验与采用（逐轮记录在 [`docs/history/`](docs/history/README.md)）；第 44 轮能力补齐、第 45 轮节点缩放、第 46 轮 LAP host-only 与事件订阅、第 47 轮本地存盘 / 历史 / 导出、第 48 轮 HistorySource 接口与导出目录、第 49 轮运行时字体切换、第 50 轮 HTTP + SQLite 服务端历史、第 51 轮异步历史与设置面板、第 52 轮公共字体枚举 API、第 53 轮后端小修、第 54 轮缺口盘点（HANDOVER §19 交回后端）、第 55 轮跨启动恢复、第 56 轮后端 1~6 项 MVP、第 57 轮快照字段校验、第 58 轮前端补 UI（命理下钻 / Mini / 历史搜索分页 / 设置入口）、第 59 轮寄宫第二字 / 下钻点选 / 双击验证 / golden；后端待办与坑见 [`docs/HANDOVER.md`](docs/HANDOVER.md) |

## 环境与构建

```sh
# 领域依赖 → 项目内前缀（只读引用 ~/jing 源码，不改源仓库）
./scripts/build-deps.sh

# 本项目
cmake -S . -B build -G Ninja && cmake --build build -j 8

# 运行（DSH 的 shell 不继承图形会话变量，必须显式给）
WAYLAND_DISPLAY=wayland-1 XDG_RUNTIME_DIR=/run/user/1000 \
  ./build/yinpanqimen --pan 1 --select 4 --screenshot /tmp/out.png --quit-after-ms 8000
```

- libliui **没有安装到系统**（pkg-config 无、build 树里没有 `libliuiTargets.cmake`），
  所以 CMakeLists 手工声明 imported target，只读引用
  `~/jing/libliui/include` 与 `~/jing/libliui/build/liblibliui_{ui,core}.so`。
- libqimen / tyme4cpp 用 GCC 16 构建（`-freflection -fcontracts`），本项目用 Clang 23
  链接它们：已验证可行。Clang 只是把 `-freflection` 当未使用参数警告；不要 include
  `qimen/reflect.h`（它需要真正的 reflection）。
- C++26 是硬基线：`project()` 之前就用 `-std=c++26` 探测编译器，每个目标声明
  `cxx_std_26`，`src/baseline.hpp` 被 `-include` 带进每个翻译单元（`__cplusplus <
  202400L` 即 `#error`）。
- 窗口捕获是预乘 BGRA8、物理像素（scale 1.5 → 1440×900 逻辑 = 2160×1350）。

## 巽为风能力边界（已验证，读 xun.hpp）

- 颜色 token 仍只有 22 个 `ThemeColor`（含五行色 wood/fire/earth/metal/water）；
  B-716/B-720 起所有颜色与度量 token 可覆盖。字号只有 9 个 `TextRole`；`Style`
  没有阴影 / 渐变 / 字重。B-722 起字体族可在应用级选择，但没有每节点 face。
- B-703…B-714 后新增：`hit_transparent`、`HitResult::chain`、`layout_exempt`、
  `Style::text_align`、`Node::spans`（B-717 起支持逐 span TextRole）、
  `Layout::aspect`、`Style::text_scale`、`Layout::shrink_text`。
- B-715 后新增公开 header-only `libliui::ui::Bezier` / `Spring` / `ease`；
  yinpanqimen 的 `src/motion.hpp` 已改为转发它，保留自己的 `pace`。
- B-716 后 `--accent #RRGGBB` 通过 `Theme::with_color` 覆盖主题 accent；
  不传选项时仍用内置 Light / Dark。B-720 的 `with_metric` 暂未在应用中使用。
  B-721 的 `Canvas::from_native` 用于 hairline leaf 调 `ui::Canvas::draw_separator`。
  B-722 的 `--font-latin/cjk/numeric/lyrics` 设置窗口与 Engine 的同一组字体族。
  B-723 起工具按钮/窗口按钮用 text_align 居中，弹层卡片用 aspect 推导高度。
  第 31 轮起术语弹层作为主 Scene 的 layout_exempt 子节点，不再单独 solve/draw。
  B-724 起 grid 的 fill 只画内容盒；盘面 marks 仍画外带与暗干。
  B-725 起 `--font-alt` 配 alternate 族，盘面角色按 `Style::font_family` 切换。
  B-726 起 `NavAnim`/`NodeAnim` 使用 `motion::AnimatedValue`，宿主仍推进 dt。
  B-727 起 `--brand` 设置 Theme 自定义色，`--theme-file` 加载主题覆盖。
  B-728 起工具栏“历史”是 `Kind::ui`，走 UiRegistry/`ui::draw_button`；
  B-729 起其宽度为 Hug，由 `ui::measure_button` 测量。
  B-730 起 board.fade 与 nav.select.* 通过 Scene::animations 通道取值；
  B-731 起 NavAnim/NodeAnim 写 response/bounce 后调用单参 advance。
  第 40 轮把 nav.select.* 持久化进 Scene，每帧 Scene::advance 后回写
  view.nav_anim.select；选中宫关系角标 holder 改用 row1.extra 避免重复 id。
  B-732 起存盘按钮为 Kind::ui ui=chip，宽度 Hug。
  B-733 起 ThemeSet::standard() 提供 contrast/dark/light；--theme contrast 可选择。
  第 43 轮把 board.fade/fx/popup/nav/scroll 都变成 Scene 通道，动画帧默认
  不 rebuild；--selftest 启动时跑选中宫 0..9 + 术语弹层的诊断矩阵。
- B-717 后 `Node::spans` 的每个 span 可带 `text_role`；顶部四柱已经改成
  rich-runs 文本节点，宫内的逐字节点因术语命中 id 仍保留。B-718 又让
  省略号显示与 `shrink_text` 保留 span 样式。
- `draw_plan` 只用 `fill_rect` / `stroke_rect` / `draw_text_runs` / `push_clip`。
  质感靠 `Kind::custom` + `LeafRegistry`（本项目 `src/leaves.cpp`）。
- 布局要点：
  - 一行里"左 / 中 / 右"三个元素要靠 **3 个等宽 `column`**，各自 `align_x`
    （`overlay` 的 align 是父级统一的；`row` 的 `align_x` 是整组对齐）。
  - `custom` 节点两个轴都要显式 `Fixed`/`Fill`（否则 `custom_leaf_needs_size`）。
  - `grid` 高度 exact 时子节点高度 `Fill` 才按行分配。
  - `scroll` 的偏移是显式输入，滚轮由应用写入。
  - 解析顺序：role recipe → recipe 的 state_style → node.style → node.state_style。
- `text_align` 已采用（工具按钮、窗口按钮的标签居中）；多色混排用 B-717 的
  rich runs（顶部四柱已改），宫内干因术语命中 id 仍拆逐字节点。
- `layout_exempt` 已采用：第 31 轮起术语弹层是主 Scene 的 layout_exempt 子节点，
  不再单独 solve / draw（见 `src/scene.hpp`）。
- `hit_transparent` 已用于 `board.marks` / `board.fade`；几何命中兜底已删除。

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

- B-735 与采用记录见 [`docs/history/LIBLIUI-2026-12-21-NODE-SCALE.md`](docs/history/LIBLIUI-2026-12-21-NODE-SCALE.md)。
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

## 本项目踩过的坑

1. ~~**`board.marks` 挡住命中**~~（已修，B-703）：盘外暗干 / 驿马 leaf 覆盖整个
   盘面；现在 `board.marks` / `board.fade` 设 `hit_transparent`，原 `palace_at` /
   `term_key_at` 几何兜底已删除。详见 `docs/history/LIBLIUI-2026-12-21.md`。
2. **稳定 id 前缀长度**：`"board.palace."` 是 13 字符、`"side.actions."` 是 13 字符，
   写错会让命中归不到可交互节点（自测抓到）。
3. **`add_compile_options` 要拆分**：把 `"-O3 -march=native"` 整串传进去会被当成一个
   带空格的参数；用 `separate_arguments`。
4. **编译器要在 `project()` 之前定**：否则 CMake 先用默认 `c++` 探测。
5. ~~**grid 底色会染到 padding**~~（B-724 已修：`grid.style.fill` 只画内容盒）；盘外带
   仍由 marks leaf 画。
6. **宫格圆角会让格线断开**：`gap=1` + 圆角只留下交叉点小圆点；宫格用直角。
7. **窗口太矮时宫内文字溢出**（字号固定）：设了 `set_min_size(1024, 680)`。第 44 轮
   起紧凑布局里两字干用 `Style::text_scale = 0.9`、缩略图改用 Fill + aspect 1，
   1100×720 与 1024×680 诊断归零；`Layout::shrink_text` 仍未接入，最小尺寸未动。

## libqimen 要点

- `create_chart_data(ChartDataOptions)` 是六种盘型的统一入口，返回
  `std::expected<ChartData, std::string>`。
- `palaces` 是 0-based 存储，`operator[](宫号 1–9)`。
- `PalaceData` 的 `four_corner_word` / `human_deity` / `earth_deity` / 十二长生工厂不填；
  四维字与人 / 地八神取 `ChartData::xuan_nv_corners` / `human_deities` / `earth_deities`。
- 心盘 `palaces` 为空、原盘在 `background_palaces`（前端把空宫画成淡色底图）。
- 没有公开的"单字 → 五行"查询；`src/palette.hpp` 里的映射只用于着色。
- 无时区 / 真太阳时换算；本应用按用户输入的时辰 / 本地时间直接使用。`now_year` 要显式传；`custom_ju` 必须配 `custom_ju_yinyang`。

## 框架使用笔记

对 libliui / LAP / 巽为风的看法与"前端还缺什么"的清单见
[`docs/FRAMEWORK-NOTES.md`](docs/FRAMEWORK-NOTES.md)（含已验证 / 推测 / 未验证标
注）。libliui 更新（B-703…B-737）的复验总表、采用记录与已修条目都在
[`docs/history/`](docs/history/README.md)。

逐轮遇到的问题（现象 / 复现 / 定位 / 建议 / 本项目处理）见
[`docs/USAGE-NOTES.md`](docs/USAGE-NOTES.md)。后端从
[`docs/HANDOVER.md`](docs/HANDOVER.md) 接手。验证与复现工具：
`./build/yinpanqimen --selftest`（48 行 ok，含 20 项场景诊断）、`python3 scripts/lap_smoke.py`
（44 项 LAP 断言）、`python3 scripts/persistence_smoke.py`、
`python3 scripts/font_history_smoke.py`、`python3 scripts/remote_history_smoke.py`、
`python3 scripts/async_history_smoke.py`、`python3 scripts/settings_smoke.py`、
`python3 scripts/last_state_smoke.py`、`python3 scripts/auth_history_smoke.py`、
`./build/yinpanqimen_probe [fill|align|app|terms|mingli|xinpan|history|popups|bench]`、`./build/yinpanqimen --stats`。

开发过程（每轮做了什么、怎么验证、关键发现）见
[`docs/DEVLOG.md`](docs/DEVLOG.md)。

## 调研来源

- libliui：`docs/LLM-NATIVE.md`、`docs/LLM-LEXICON.md`、`docs/LLM-RECIPES.md`、
  `docs/XUN-WEI-FENG-STYLE.md`、`docs/XUN-JSON.md`、`docs/CANVAS-USAGE.md`、
  `docs/THEMING.md`、`include/libliui/xun.hpp`。
- 参考实现（未照搬）：`~/jing/libliui/examples/qimen`（原生奇门 Demo）、
  `~/jing/yinpanqimen-qt`（Qt 成品）、`~/jing/daojiayinpan`（更早的 JS 版）。
- 外部前人经验（巽为风设计草案 §4/§16 已调研）：W3C Design Tokens、Yoga、
  Flutter constraints、A2UI / MCP Apps 的 agent-native UI 调研。
