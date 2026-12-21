# Qt 版 / libqimen 功能差距扫描

> 2026-12-21，第 62 轮，只做扫描，不改功能。
> 目的：把 Qt 版已经做过、libqimen 已经有、但新前端尚未接的能力分清，判断
> 哪些应该留在后端/服务层，哪些只是前端用巽为风重新画。
> 对照对象：`~/jing/yinpanqimen-qt`（Qt 成品）、`~/jing/libqimen`（领域库）、
> 本仓库（libliui/巽为风前端）。

## 0. 先说结论

新前端不是从头补 Qt 的功能，而是已经覆盖了大部分**盘面与交互**：

- 六盘型、九宫、顶部信息、盘外带、工具列、外圈六模式、玄女、人/地八神；
- 命理大运 / 流年 / 流月 / 流日 / 流时下钻、命理紧凑表；
- 心盘单宫编辑 / 推算全盘 / 寄宫第二字 / 跨启动 overlay；
- 金口诀面板、穿壬起课参数、山向副盘、移星换斗、三宫通气；
- 术语弹层、历史搜索 / 分页、本地与 HTTP 历史、主题与五族字体、Mini、LAP。

真正缺的主要是三类：

1. **Qt 有、libqimen 也有，但当前 `TermSource` / 历史服务接口没暴露**；
2. **Qt 的历史/存档服务语义比新前端完整**；
3. **少量盘型专属数据只在 `ChartData` 里有，新前端没有接成右栏/弹层**。

下面按“放后端更合适 / 只差前端画 / 暂时不做”分区。

## 1. 库已有，缺后端接口或前端接线

| 功能 | 依据（Qt / libqimen） | 新前端现状 | 建议落点 |
|---|---|---|---|
| 81 格局释义 | `content::ge_ju81()`；Qt 详情对话框“格局”页和术语 `geju:` | `QimenTermSource` 没有 `geju` 键；右栏详情没有格局行 | `TermSource` 加 `geju:<干+干>` |
| 五行成象 / 武称 | `content::wu_cheng_shen/xing/men/gan_ke_ying/san_qi`；Qt 详情页“武称”小节 | `QimenTermSource` 只取 `*_full` 基础文本 | 详情查询或 `TermSource` 增补 `wu_cheng` 段 |
| 十神释义 | `content::shi_shen_tips()`；Qt 命理表十神可点 | `QimenTermSource` 无 `shi_shen` 键 | `TermSource` 加 `shi_shen:<名>` |
| 纳音释义 | `content::na_yin_tips()`；Qt 命理表纳音可点 | 新前端只显示纳音字符串 | `TermSource` 加 `na_yin:<名>` |
| 神煞释义 / 吉凶 | `resolve_shen_sha_key()`、`shen_sha_tips()`、`shen_sha_nature()`；Qt 命理表神煞可点 | 新前端显示部分神煞文本，无统一术语查询 | `TermSource` 加 `shen_sha:<名>`，返回名称/吉凶/全文 |
| 详解结构化排版 | `content::format_detail()`；Qt 详情与术语用它拆编号/空行 | `TermEntry` 只有 `title + vector<string> paragraphs` | `TermSource` 返回结构化块，或增加 `detail_format` 查询 |
| 宫位完整详解 | Qt `DetailDialog` 六页签：宫 / 八神 / 九星 / 八门 / 干支 / 格局；`detail_documents` 拼宫位详情 | 新前端只有 `ctl.detail.gong` 查 `gong:<n>` 一条 | 不用新造领域接口；把上述 `TermSource` 键补齐，前端自己排页签即可 |
| 心盘坤 2 取局 | `qimen::xinpan_kun2_options(bool)`；Qt `XinPanDialog::showKun2JuSelect` | 新前端没有取局选择，未接这个库函数 | `src/backend.hpp` 加心盘接口/`XinPanSource`，前端再画选择器 |
| 金口诀换将口径 | `ChartDataOptions::jinkou_jiang_mode`；Qt 中气换将 / 交节换将切换 | 请求字段已存在，但前端没有控件 | 后端参数已有；只差前端控件与后端请求键（已含） |
| 金口诀神煞 / 旺衰 / 干支细节 | `JinKouPan::shen_sha`（`JinKouShenShaResult`）、`JinKouCourse::*_wang_shuai`、`gui_gan_zhi`、`jiang_gan_zhi`、`si_zhu`、`kong4` | 新前端金口诀卡只显示选中课摘要、五动/三动、十二课简表 | 数据已在 `ChartData::jin_kou`，无需新库；前端补展示；`help:jinkou` 另见 §2 |
| 金口诀盘型范围 | Qt：时盘走 `create_jinkou_panel`，心盘额外挂 `jin_kou`；新 `QimenChartSource`：时盘 + 刻盘 | 新前端心盘没有金口诀；刻盘反而有 | 先确认产品口径；若照 Qt，`wants_jinkou` 改时盘/心盘，不再刻盘（或明确两者都要） |
| 命理四柱神煞 / 司令等 | `MingLiData::pillar_shen_sha`、`si_ling`、`tai_yuan_na_yin`、`ming_gong_na_yin`、`shen_gong_na_yin` | 新前端命理卡未显示这些字段 | 数据已在 `ChartData::ming_li`；前端补字段，并用 §1 的十神/纳音/神煞术语接口 |
| 心盘三宫通气 | Qt 心盘右键切换显隐；新前端选中任何宫时自动显示本/先/后 | 新前端已有三宫标记，但交互不同 | 主要是前端行为差异，不是数据缺口 |

> 小结：这一区**不需要重算领域规则**。libqimen 已经算好，新前端要么补 `ChartData`
> 字段展示，要么扩展 `TermSource` / `XinPanSource` 这一层。

## 2. Qt 有、服务层需补的接口

### 2.1 历史元数据与去重

Qt 的 `HistoryEntry` 有：

- `title`（可手改的事项名称）
- `note`（缘由 / 备注）
- `favorite`（收藏）
- `created_at`
- `options` / 心盘 fill / cell
- `signature()`：选项 + 心盘 overlay 去重

Qt 的行为：保存时可改标题和备注；同签名的记录替换旧的并保留收藏；
最多 50 条；列表可按盘型筛选；可清空全部或某一盘型；可收藏 / 备注 / 删除；
可导出历史 JSON、导入历史 JSON；还可导出当前盘 `.qimen` 存档、导入存档。

新前端的现状：

- `HistoryEntry` 只有 `id/title/saved_at`；
- `ViewSnapshot` 已有 `title`、请求、`xinpan` overlay，但没有 note/favorite；
- `HistorySource` 已有 `save/list/list_page/load/remove`，没有：
  - 元数据更新；
  - 签名 / 去重；
  - 50 条上限；
  - 按盘型过滤；
  - 清空（全部 / 按盘型）；
  - 历史导入 / 导出；
  - 当前盘存档导入 / 导出。

建议接口（名字可调整）：

```cpp
struct HistoryMeta {
    std::string title;
    std::string note;
    bool favorite = false;
};

struct HistoryFilter {
    std::string query;
    std::optional<qimen::PanType> pan_type;
    int limit = 0;
    int offset = 0;
};

class HistorySource {
    virtual std::expected<HistoryEntry, std::string>
    save(const ViewSnapshot& snapshot, const HistoryMeta& meta) const;
    virtual std::expected<void, std::string>
    update_meta(std::string_view id, const HistoryMeta& meta) const;
    virtual std::expected<void, std::string>
    clear(std::optional<qimen::PanType> pan_type) const;
    virtual std::expected<std::string, std::string>
    export_archive() const;
    virtual std::expected<void, std::string>
    import_archive(std::string_view json) const;
};
```

- 存档格式可以直接复用 `ViewSnapshot` JSON；Qt 的 `.qimen` 是 `HistoryEntry` JSON，
  新前端若要兼容，需要后端提供版本/迁移策略。
- HTTP 服务当前只支持 `q` 标题搜索；按盘型过滤要加 `pan_type` 参数，并写入 SQLite
  元数据字段（或复用 snapshot JSON 字段）。
- `ChartSession` / `chart_request_key` 已有完整请求身份；签名的后端实现可以复用它，
  再加 `xinpan` 操作序列。

### 2.2 单实例 / 桌面服务

Qt 有 `app/services/instance_server`：sd-varlink 单实例，新实例 `Activate` 已有窗口后退出。
新前端没有对应服务；这不是奇门领域，但属于“后端服务层”而不是 libliui 画面。

建议：单独放 `InstanceService` / 桌面激活接口，前端只负责收到 `activate` 后
`show_normal` / raise；不要塞进 `ChartSource`。优先级低于历史/术语。

### 2.3 窗口状态与设置文件

Qt 用 `QSettings` 保存窗口 geometry、splitter 状态；设置弹层有主题、配置/历史文件路径。
新前端已有 `last.json` 保存请求/视图/字体/主题/设置路径，但没有窗口尺寸/分栏状态
（因为没有 splitter）。如果产品要恢复窗口大小，给 `ViewSnapshot` 增 `window_width/height`
之类即可；这是低优先级设置项，不应和领域状态混在一起。

## 3. 纯前端 / 内容层，不要硬塞进后端

- 宫位详解的六页签、历史弹层的按钮布局、保存标题/备注输入框、导入导出文件选择；
- 金口诀说明弹层、关于对话框、帮助文档布局；
- 历史收藏星标、筛选项、清空确认、Toast；
- 命理表里十神/纳音/神煞的点击样式；
- 心盘坤 2 取局选择器的外观；
- 窗口背景图、透明/毛玻璃、动画、菜单、图标；
- `Layout::shrink_text`、更多 `Kind::ui` 控件、迷你模式右键菜单等。

这些应按 Qt 的功能**语义**在新前端用 `xun` 节点/弹层/虚拟控件重画；后端只提供
数据与动作接口。

## 4. 建议顺序

1. **`TermSource` 全量补齐**：`geju`、`wu_cheng`、`shi_shen`、`na_yin`、`shen_sha`、
   `detail_formatter`；顺手加 `help:jinkou` 资源。收益最大，纯粹是“库已有、只差接口”。
2. **历史服务接口升级**：title/note/favorite、签名去重、50 条、盘型过滤、清空、
   历史 JSON 导入导出、当前盘 `.qimen` 存档；HTTP 服务同步字段。前端可暂时先
   不做 UI，但接口先稳住。
3. **心盘 / 金口诀收口**：`xinpan_kun2_options` 包装成后端接口；确认金口诀是时盘/心盘
   还是时盘/刻盘；补 `JinKouPan::shen_sha`、旺衰、干支细节和 `jinkou_jiang_mode`
   控件。先定口径，避免把 Qt 的盘型差异当 bug 修反。
4. **命理展示补字段**：`pillar_shen_sha`、`si_ling`、`tai_yuan_na_yin` 等；
   同时使用第 1 项的术语键，才算真正补齐 Qt 命理表。
5. **桌面服务（可选）**：单实例激活、窗口尺寸恢复。优先级低于上面四项。

## 5. 不重做的部分

- 六盘型的领域计算和现有盘面；libqimen 已是权威实现；
- 已有心盘 overlay 跨启动、命理下钻、Mini、历史搜索/分页、local last.json；
- 不把 Qt Widgets 的布局、QSS、QTextLayout 或 QFileDialog 搬进新前端；
- 不为“看起来像 Qt”新增后端计算；只补数据和接口，再用巽为风重新呈现。


## 6. 第 62 轮实现进展

已完成后端接口与部分展示：

- `TermSource`：geju / wu_cheng / shi_shen / na_yin / shen_sha / blocks / help:jinkou；
  宫位详情加格局行并接 `geju:` 点击。
- 历史服务：note / favorite / pan_type、元数据更新、盘型过滤、清空、历史 JSON 导入导出、
  `.qimen` 存档、signature 去重、50 条 trim；HTTP 参考服务同步元数据列、PATCH、集合 DELETE。
- 心盘：`XinPanSource`（`kun2_options` / `fill`）；金口诀按 Qt 改成时盘 + 心盘。
- 金口诀卡补四柱、旺衰、干支、神煞、换将口径、说明。
- 命理卡补四柱神煞、司令、胎/命/身宫纳音。

仍未做（主要是前端 UI）：

- 历史保存的标题/备注弹窗、收藏/筛选/清空/导入导出/存档按钮；
- 完整宫位详解六页签与 `wu_cheng` 武称段；
- 十神/纳音/神煞的术语点击；`TermEntry.blocks` 的编号块渲染；
- 金口诀坤 2 取局选择器；
- 单实例激活、窗口尺寸恢复。

## 7. 第 63 轮前端复核（2026-12-21，Qt 预览 + 缺口清点）

> 只扫描、不改功能。预览方式：`~/jing/yinpanqimen-qt/build/app/qimen_app
> --screenshot /tmp/qt.png --pan N --size 1440x900`（六盘型 + 时盘选中 4 共 7 张；
> 本机 Wayland 会话可跑，离屏平台会拒绝启动）。对照：`yinpanqimen --pan N
> --screenshot`（六盘型 + 选中 4）。

### 7.1 Qt 怎么画（读码 + 截图）

- **盘面是 `QWidget` 自绘**：`app/render/board_widget.cpp` 用 `QPainter` 直接画九宫
  / 四害标记 / 暗干带 / 外圈；空亡圈不用字体字符 `○` 而是自绘圆（规避 Windows
  字体把 `○` 画小）；寄宫两字按 `QFontMetrics` 算几何压进加宽暗干带；三宫通气用
  自绘小徽标（`本` 主题色、`先` 先天色、`后` 后天色）并给宫格铺选中底色。
- **颜色口径**（`detail_documents.cpp` 的图例原文）：盘面以四害着色；人八神固定
  水色、地八神固定土色、玄女与四维字固定金色；五行色只用于上方信息条与四柱。
  另有 `theme/wuxing_lookup.cpp` 的单字五行查找表。
- **控件是自绘控件族**：`panels/` 的 `NativeComboBox` / `NativeList` / `NativeTabView`
  / `NativeButtonRow` / `NativeMenu` 统一主题；左栏盘型图标是 `QPainter` 画的 20pt
  线稿（按 dpr 光栅化）；背景走 Vulkan/Wayland 自绘或软件回退
  （`render/wayland_vulkan_backdrop` / `software_backdrop`）。
- **文本是文档模型**：`UiDocument`（块 + 带色/粗体/链接的 run）交给
  `NativeTextView`；宫位详解用 `content::format_detail()` 生成编号块，六页签分别是
  宫位 / 八神 / 九星 / 八门 / 干支 / 格局（八神/九星/八门/格局页附「武称」段）；
  链接格式 `term:<key>`（`gong:` / `geju:` 等）。
- **布局**：`QWidget` 布局器 + `screen_fit` 适配屏幕；`updateResponsiveNav` /
  `applyMiniMargins` 处理窄窗口与 Mini 留白；窗口 geometry 用 `QSettings` 保存。
- **大盘表**：命理用 `mingli_tables.cpp` 自己量列宽排四柱/大运·流年列式表；金口诀
  用 `jinkou_view.cpp`；历史 / 设置 / 关于是 `QDialog` + `Native*` 控件。

新版（libliui 巽为风）是另一条路：Scene 只声明节点与约束，布局由 solver 算，
自定义叶用 Canvas 画（hairline / ring / swatch / scrim / board.marks / board.fade /
mini_chart / fx）；文本由巽为风排版与 rich runs 画。所以差距主要是"功能有没有"，
不是"能不能画出来"。

### 7.2 扫描结果（缺口清点）

**A. 前端可做，后端接口已经留好 —— 16 项**

| # | 缺口 | 已留好的接口 / 现状 |
|---|---|---|
| A1 | 历史保存对话框：保存时可改标题 / 备注 | `HistoryMeta` / `update_meta()`；现在直接自动标题 |
| A2 | 历史列表：★ 收藏、备注、创建时间、收藏切换 | `HistoryEntry::note/favorite`、`update_meta()`；现在只显示 title/saved_at |
| A3 | 历史列表：按盘型筛选 | `HistoryListQuery::pan_type`；现在只有标题搜索 |
| A4 | 历史：清空全部 / 按盘型（带确认） | `clear(optional<PanType>)`；未接 |
| A5 | 历史：导出 / 导入历史 JSON | `export_json()` / `import_json()`；未接 |
| A6 | 当前盘存档：导出 `.qimen` / 导入存档 | `archive_json()` / `parse_archive()`；工具栏「导出」现在是 PNG，「导入」没有 |
| A7 | 宫位完整详解页签弹层（提示 / 宫位 / 八神 / 九星 / 八门 / 干支 / 格局）；右键宫位入口 | `TermSource` 已有 `gong:`/`shen:`/`xing:`/`men:`/`gan:`/`geju:`；现在只有「宫位详解 / 格局详解」两个术语弹层 |
| A8 | 「武称」五表（shen / xing / men / gan_ke_ying / san_qi）进详解 | `TermSource` 已有 `wu_cheng:<table>:<name>`；未接 |
| A9 | `TermEntry.blocks` 编号块排版（`format_detail` 结构） | `terms.cpp` 已产出 blocks；`scene.cpp` 只画 `paragraphs` |
| A10 | 命理：十神 / 纳音 / 神煞 点击开术语 | `TermSource` 已有 `shi_shen:`/`na_yin:`/`shen_sha:`；命理卡现在是不可点文本 |
| A11 | 金口诀坤 2 取局选择器 | `XinPanSource::kun2_options()`；未接 |
| A12 | 时间：年 / 月 / 日 / 时 / 分下拉 | Qt 是 combo；新版只有 ‹ › 步进器 + 此刻 |
| A13 | 快捷键：←/↑ 上一时辰、→/↓ 下一时辰、Ctrl+S 存盘、Ctrl+H 历史、Esc 退出 Mini | 新版只处理了 1–6 切盘型与编辑框 Enter/Esc |
| A14 | 关于对话框；设置里显示配置文件 / 历史文件路径 | Qt 设置右键有「关于」；新版没有 |
| A15 | 窗口尺寸（geometry）跨启动恢复 | Qt 用 QSettings；新版 `last.json` / `ViewSnapshot` 没有窗口尺寸字段 |
| A16 | 命理流月列表补节气名 + 日期 | `LiuYueItem.jie / jie_m / jie_d` 已有；列表现在只显示「月 + 干支」 |

**B. 视觉 / 行为差异（Qt 有，新版是另一种做法；要不要对齐由你定）—— 6 项**

| # | 差异 |
|---|---|
| B1 | 左栏盘型图标（Qt 20pt 线稿图标；新版文字 + 数字） |
| B2 | 右栏页签 + 折叠箭头（Qt 详情 / 移星换斗 / 金口诀 页签；新版连续卡片） |
| B3 | 命理「大运 · 流年」列式表格（Qt 年份为列；新版网格 + 下钻列表，内容已齐） |
| B4 | 着色口径：Qt 图例是"盘面四害着色、五行色只用于信息条与四柱、人八神水 / 地八神土 / 玄女四维金"；新版宫内干按五行色、人/地八神 text_dim、四维字 accent |
| B5 | 时间控件形态（Qt 下拉 + 上局/下局 + 朱砂实心「此刻」；新版步进 + 胶囊「此刻」） |
| B6 | 主题选项（Qt 跟随系统 / 象牙白 / 暗夜黑；新版浅色 / 深色 / contrast） |

**C. 后端 / 服务层仍缺 —— 2 项 + 释义**

| # | 项 | 现状 |
|---|---|---|
| C1 | 单实例 / 桌面激活 | Qt 有 sd-varlink `InstanceServer`；新版无（新实例不会激活旧窗口） |
| C2 | 历史服务生产化 | 离线队列、冲突合并、增量同步、日期范围过滤（服务端 `from/to`）；**多用户隔离不做**（用户决定：单人应用） |
| C3 | 释义文案 | 玄女说明重写；其余 content 键按前端反馈补 |

**D. libliui / 巽为风（等框架）—— 4 项**：自动动画时钟、任意字体家族 / 每 glyph
face、毛玻璃、诊断分级 / 聚合。

### 7.3 建议

- **A 组里"A1–A9 + A11"是一批**（都是"库里已有、接口已留好"）：值得一次做完——
  历史弹层的元数据 / 筛选 / 清空 / 导入导出、存档导入导出、宫位完整详解（页签 +
  武称 + blocks 排版）、命理术语点击、坤 2 取局。
- **A10 / A12–A16 是交互增强**：快捷键（A13）、时间下拉（A12）、窗口尺寸（A15）、
  关于 / 路径（A14）、流月节气（A16）可单独排。
- **B 组不要顺手做**：B1/B2/B3/B5/B6 是两种 UI 取向，B4 是配色口径；先定要不要
  向 Qt 对齐再动。
- C1 单实例与 C2 历史生产化交给后端；C3 释义文案也归后端；真太阳时仍然不做。

## 8. 第 64 轮完成状态（前端）

第 63 轮推荐的 **A1–A9 + A11** 已经在前端完成（接口全部沿用第 56 / 62 轮已留好的）：

| # | 项 | 落点 |
|---|---|---|
| A1 | 存盘对话框（标题 / 备注） | 存盘按钮开 `ctl.history.save.*` 对话框；`save_unique` 去重 + 50 条 trim；标题留空用自动标题 |
| A2 | 历史收藏 / 备注 / 创建时间 | 行内 `ctl.history.fav.<id>`（★/☆）、`ctl.history.note.<id>` 编辑备注（Enter/Esc 或保存备注按钮）；列表显示 `saved_at` 与备注 |
| A3 | 盘型筛选 | `ctl.history.filter` 循环 全部→六盘型→全部；`HistoryListQuery::pan_type` |
| A4 | 清空（范围跟筛选） | `ctl.history.clear` → 确认行 `ctl.history.clear.confirm/.cancel` → `HistorySource::clear(pan)` |
| A5 | 历史 JSON 导入导出 | `ctl.history.export/import` ↔ `<导出目录>/qimen-history.json`（`export_json/import_json`） |
| A6 | 当前盘存档 | 设置弹层 `ctl.settings.archive.export/import` ↔ `<导出目录>/chart.qimen`（`archive_json/parse_archive`）；PNG 导出保持不变 |
| A7 | 宫位完整详解页签弹层 | `DetailPopup`：宫位 / 八神 / 九星 / 八门 / 干支 / 格局；`ctl.detail.gong|geju|tab.<n>|close`；右键宫位也打开 |
| A8 | 武称五表 | 八神/九星/八门页各带对应武称；格局页带 `gan_ke_ying`；干支页带 `san_qi` |
| A9 | `TermEntry.blocks` | 术语弹层与详解共用 `push_term_blocks`（编号 / 段落 / 间隔；粗体用 accent 近似） |
| A11 | 坤 2 取局 | 心盘坤 2 卡片显示 `ctl.xinpan.kun2.0/.1`（阴/阳遁 2局/5局 → 戊X / X戊），点选填地盘干与次干 |

验证：`--selftest` 50 行 ok（22 项场景诊断，新增 存盘对话框 / 宫位完整详解）、
`lap_smoke` 44 项、7 个历史相关 smoke（已按存盘对话框流程适配）、`probe golden`
（13 cases × 3 档尺寸、0 诊断）/ `popups`；LAP 手测：存盘对话框、收藏/备注、筛选、
清空、导出/导入历史、导出存档、详解页签与右键、坤 2 取局。

**仍未做**：A10 命理术语点击（A10 属第 63 轮"单独排"的一批：A10、A12–A16）、
B 组视觉/行为取舍、C1 单实例、C2 历史服务生产化、C3 玄女文案；A12 年/月/日/时/分
下拉、A13 快捷键、A14 关于/路径、A15 窗口尺寸、A16 流月节气。

## 9. 第 65 轮：B 组按用户决定收口（2026-12-21 20:20 决定）

| # | 用户决定 | 落地 |
|---|---|---|
| B1 | 改回类似 Qt 的线稿图标 | `ypq.icon.<mode>` 六个 Canvas 线稿叶子；左栏紧凑模式也画 12px 图标；文字 + 数字保留 |
| B2 | 按 Qt 类似来、实现用我们的 | 右栏页签「详情 / 移星换斗（山向：向角度选局）/ 金口诀 / 命理」+ 卡片 ▼/▶ 折叠；`ctl.side.tab.*` / `ctl.side.collapse.*`；默认页与可见性按 Qt 规则 |
| B3 | 不好实现，丢给后端做模块 | 写入 HANDOVER §4 第 6 条：`MingLiSource` 出「大运·流年」列式数据模型（列 / 行 / 选中态），前端后续再画；现状是网格 + 下钻列表 |
| B4 | 配色按 Qt 版（现在只是跑起来验证用） | 四害着色（`sihai.*` 自定义色 light/dark 按 Qt 值）；五行色只留信息条/四柱/外圈地支/三宫通气；人八神水、地八神土、玄女与四维字金；八门门迫 po、空亡 kong、驿马 ma；天门地户只给地支着色；图例文案照 Qt |
| B5 | 时间按下拉方便些 | 年/月/日/时/分改为值 + ▾（`ctl.field.<name>.pick`）→ 居中选项面板（`time.picker` / `ctl.time.option.<n>`，年 1900–2100）；A12 随之完成；「此刻」与自选局 ‹ › 保留 |
| B6 | 主题配色按我们的来 | 保留浅色 / 深色 / contrast + `--accent` / `--brand` / `--theme-file`，不新增 Qt 的跟随系统 / 象牙白 / 暗夜黑 |

附带：修长 LAP 会话退出卡住（`stopping` 原子标记；退出前停 agency 泵，避免 16 ms
补投的 `agency_tick` 让 `process_posts` 排不空）。

验证：selftest 56 行 ok（26 项场景诊断）；lap_smoke 52 项；probe golden 17 cases × 3 档
0 诊断；popups 通过；persistence / settings / last_state / xinpan_persist / font /
remote / auth / async / atspi / lap_events 通过。

仍未做：A10 命理术语点击；A13 快捷键；A14 关于 / 路径；A15 窗口尺寸恢复；A16 流月
节气；C1 单实例；C2 历史服务生产化；C3 玄女文案；D 组 libliui 4 项。

## 10. 第 66 轮：A 组剩余前端项完成

| # | 项 | 落地 |
|---|---|---|
| A10 | 命理十神 / 纳音 / 神煞点击开术语 | 四柱 head 行十神 chip、纳音 chip（胎元/命宫/身宫纳音同）、各柱神煞 chips；`shi_shen:` / `na_yin:` / `shen_sha:` |
| A13 | 快捷键 | ←/↑ 上一时辰、→/↓ 下一时辰（刻盘一刻 10 分钟、命理出生时间）；Ctrl+S 存盘；Ctrl+H 历史；Esc 退出 Mini / 关最上层弹层 |
| A14 | 关于对话框 + 路径 | 设置里 `ctl.settings.about` → 关于弹层（应用/界面/数据来源/配置/历史/导出/窗口尺寸路径 + 说明）；设置里显示 `last.json` 与历史文件路径 |
| A15 | 窗口尺寸恢复 | `<state-dir>/window.json`（前端自有；正常尺寸，最大化 / Mini / 自测 / 截图 / `--size` 不写不读） |
| A16 | 流月节气名 + 日期 | 命理下钻流月单元格：`月 干支 节气 月/日`，列数 3→2 |

附带根因修复：agency 泵 16 ms 无脑投 `agency_tick` 会饿死主循环（帧 / 窗口事件）；改为
tick 单飞（`agency_tick_pending`）。上一轮的退出卡住同源，`stopping` 保留。

验证：selftest 72 行 ok（27 项场景诊断）；lap_smoke 64 项；probe golden 18 cases × 3 档
0 诊断；popups；10 个 smoke 通过。A 组前端项到此全部完成；剩 C1 单实例、C2 历史服务、
C3 玄女文案、B3 后端 MingLiTable、D 组 libliui 4 项。



## 11. 第 68 轮：B3 后端完成

`MingLiTable` 列式模型与 `MingLiSource::table` 已落地；前端仍可继续使用现有网格 +
下钻列表，后续按交接书改成列式表格。C1/C2/C3 未动。


## 12. 第 69 轮：C1/C2 日期/C3 进展

- C1 单实例服务与窗口激活请求已接；
- C2 历史日期过滤 `from/to` 已接；离线队列 / 冲突合并 / 增量同步 / 本地并发容错未动；
- C3 `xuannv.txt` / `jinkou.txt` 按用户决定采用 Qt 原文。


## 13. 第 70 轮：C2 历史生产化增量

- `updated_at` + `since` 增量查询；服务端唯一签名 upsert；HTTP outbox；本地写锁。
- 仍缺删除 tombstone、后台定时重试、读取离线缓存回退、TLS 证书自动握手测试。

## 14. 第 71 轮：前端接后端第 68–70 轮

- **B3**：`MingLiSource::table` → `ViewState.mingli_table` → 命理页签「大运 · 流年」列式表
  （小运 + 各步大运列，列内流年 / 年龄 / 十神 / 神煞；横向滚动；点大运列 / 流年复用
  `ctl.mingli.drill.pick.*`）；旧大运 / 流年网格被替换，流月 / 流日 / 流时保留。
- **C2 日期范围**：历史弹层 `ctl.history.date.from/to` 编辑 + `ctl.history.date.clear`，
  `HistoryListQuery.from/to`（本地 + HTTP）；校验 YYYY-MM-DD。
- **C1 / C3**：后端已接单实例（`instance.sock` + `request_activation()`）与 Qt 帮助文案，
  前端无需改动。

验证：selftest 78 行 ok（27 项诊断）；lap_smoke 77 项；probe golden 18 cases × 3 档
0 诊断；12 个 smoke（含 offline_outbox、single_instance）通过。

剩余：C2 删除 tombstone / outbox 后台定时重试 / 读取离线回退 / TLS 自动握手测试；
C1 第二实例参数转发与真实合成器手测；D 组 libliui 4 项；`Layout::shrink_text`；
Mini 右键入口（真实合成器手测已由用户确认通过）。

## 15. 第 72 轮：修真实启动盘面发灰

`board.fade`（及 hover/press/淡入淡出等通道动画）的 `opacity_channel` 值更新不触发 Scene
重建；帧内 solve 复用长期 `LayoutCache`，而缓存键不含通道值 → `ResolvedStyle` 被冻在首帧
（`board.fade` opacity≈0.885）→ 真实启动盘面一直蒙灰。修复：帧内 solve（及 refresh_world）
不传 layout_cache（solve ≈1.0 ms）。`--screenshot` / 自测原本不走动画路径不受影响。
libliui 侧缓存与动画通道问题记在 FRAMEWORK-NOTES。Mini 真实合成器手测由用户确认通过。



## 14. 第 75 轮：C2 剩余 + 自动时钟 + 验证

- C2：删除 tombstone + since.removed、outbox 后台重试、离线读缓存；
- C1：转发 `XDG_ACTIVATION_TOKEN`；KWin 未最小化激活成功，最小化无 token 不恢复；
- libliui B-741 自动动画时钟；前端接入；
- TLS 自签握手 smoke、ASan/UBSan selftest/probe 通过。


## 15. 第 76 轮：B4 命理面板模型 + 公共 Markdown

- libqimen `MingLiPanel` 提供 Qt 右栏命理页五张表的语义化富文本模型；不含 Qt/颜色/像素；
- app `MingLiSource::panel` + probe 已接；前端仍待画；
- libliui B-742 将轻量 Markdown 公共化；B-743 景直接迁移并删除旧包装；Markdown 不做命理表协议。

## 16. 第 77 轮：前端接 B4 命理面板（MingLiPanel 五表渲染）

右栏命理页按 `MingLiPanel` 重画：主表 / 大运·流年 / 流月 / 流日 / 流时 + notes；tone→主题色、
size→TextRole、selected→accent；主表等宽网格，密集表固定 36px 单元格 + 横向滚动
（`mingli.panel.scroll.<kind>`）；交互 id 沿用既有 `ctl.mingli.*` 语义，其它术语链接
`ctl.mingli.panel.term.<t>.<r>.<c>.<b>.<k>`（dispatch 试术语前缀）；旧卡片拼接与旧列式表
已移除。bold 无字重未单独表达、row_span/col_span 当前全 1 未处理。

验证：selftest 78 行（27 诊断）；lap_smoke 77 项；probe golden 18 cases × 3 档 0 诊断；
popups / mingli / terms / history / xinpan；13 个 smoke（含 tls_history）。

