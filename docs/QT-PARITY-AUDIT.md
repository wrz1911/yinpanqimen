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
