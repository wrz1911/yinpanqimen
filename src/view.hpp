#pragma once

#include <optional>
#include <string>
#include <vector>

#include <qimen/analysis/mingli_panel.h>
#include <qimen/analysis/mingli_view.h>
#include <qimen/engine/chart_data_factory.h>
#include <qimen/engine/shanxiang.h>
#include <qimen/engine/xinpan.h>

#include <array>
#include <string>
#include <unordered_map>

#include "motion.hpp"
#include "history.hpp"
#include "terms.hpp"

namespace yinpanqimen {

// 术语释义弹层：key + 后端给的内容。
struct TermPopup {
    std::string key;
    std::string title;
    std::vector<std::string> paragraphs;
    // 可选的详解结构（编号 / 段落 / 间隔）；为空时按 paragraphs 渲染。
    std::vector<TermBlock> blocks;
    float scroll = 0.0f;
};

// 宫位完整详解弹层：每页是预解析好的术语块（或退回段落）。
struct DetailPage {
    std::string title;
    std::vector<TermBlock> blocks;
    std::vector<std::string> paragraphs;
};

struct DetailPopup {
    int palace = 0;
    int tab = 0;
    std::vector<DetailPage> pages;
    float scroll = 0.0f;
};

// 存盘对话框的草稿（标题 / 备注；title 留空时用 auto_title）。
struct HistorySaveDraft {
    std::string title;
    std::string note;
    std::string auto_title;
};

// 关于弹层：应用 / 界面 / 数据来源与路径。
struct AboutPopup {
    std::vector<std::pair<std::string, std::string>> rows;
    std::vector<std::string> notes;
};

// 心盘布盘草稿：正在编辑的宫与五个字段。
struct XinPanDraft {
    int palace = 0;
    qimen::XinPanCell cell;
};

// 五族字体选择；空字符串表示内置默认。
struct FontSelection {
    std::string latin;
    std::string cjk;
    std::string numeric;
    std::string lyrics;
    std::string alt;

    bool operator==(const FontSelection &) const = default;
};

// 命理下钻选择：-1 / 0 表示自动或未选。
struct MingLiDrill {
    int dayun = -1; // -1 = 自动（按当前年落在大运里），0 = 小运，1..9 = 大运序号
    int year = 0;   // 0 = 自动（当前年，落在所选大运内）
    int month = 0;  // 0 = 未选
    int day = 0;    // 0 = 未选
    int day_index = -1; // 流日完整日期索引；跨节气流日重号时用于消歧
    int hour = -1;      // 流时（LiuShiItem::hour）
};

// 历史后台操作状态；本地同步路径始终是 idle。
enum class HistoryActivity {
    idle,
    listing,
    loading,
    saving,
    deleting,
};

// 非阻塞提示：保存结果、后台历史错误等。
struct Notice {
    std::string text;
    bool error = false;
};

// 设置弹层（字体族列表放在 ViewState::font_families 中）。
struct SettingsPopup {
    std::string font_note;
};

// 外圈模式（同一时刻只有一种；与 Qt 版工具列一致）。
enum class RingMode {
    none,
    tianmen,        // 天门地户：月将 + 建除
    xuannv,         // 玄女十六诀：十二字环 + 宫内四维字
    general_year,   // 神将：按年支起十二天将
    general_month,
    general_day,
    general_hour,
};

// 左栏每一项的过渡状态（选中 / 悬停各一条弹簧）。
struct NavAnim {
    motion::AnimatedValue select;
    motion::AnimatedValue hover;
};

// 通用节点反馈：悬停 / 按下 / 选中各一条弹簧（工具按钮、宫位、金口诀课等）。
struct NodeAnim {
    motion::AnimatedValue hover;
    motion::AnimatedValue press;
    motion::AnimatedValue select;
};

// 前端视图状态：只包含"界面此刻长什么样"的显式输入。
// 没有任何业务状态机——切换盘型、选时间、选宫位都只是改这里的值，
// 真正的排盘与规则在后端。
struct ViewState {
    // 交给后端的排盘请求（时间、盘型、自选局、山向/穿壬/命理参数……）。
    qimen::ChartDataOptions request;

    // 选中 / 悬停的宫号（1–9）；0 表示没有。
    int selected_palace = 0;
    int hovered_palace = 0;
    // 三宫通气标记（本/先/后）。心盘右键可切换；其他盘型默认显示。
    bool show_three_palaces = true;

    // 当前悬停 / 按下的节点 id（空 = 无）。命中由巽为风的 hit_test 给出。
    std::string hovered_id;
    std::string pressed_id;

    // 节点反馈弹簧（按稳定 id 存；宿主每帧推进，Scene 只读值）。
    std::unordered_map<std::string, NodeAnim> anims;

    // 术语弹层进场 / 离场进度（0–1）与是否正在关闭。
    float term_fade = 1.0f;
    bool term_closing = false;

    // 右栏滚动偏移（逻辑像素）。巽为风不接管滚动，偏移是显式输入。
    float side_scroll = 0.0f;
    // 命理面板密集表（主=0 / 大运=1 / 流月=2 / 流日=3 / 流时=4）的横向滚动偏移。
    std::array<float, 5> mingli_panel_scroll{};
    // 右栏滚动的目标值；side_scroll 每帧向它逼近（滚轮不再一步到位）。
    float side_scroll_target = 0.0f;

    // 术语释义弹层（非空时显示）。
    std::optional<TermPopup> term;
    // 宫位完整详解弹层（页签 + 术语块）。
    std::optional<DetailPopup> detail;
    // 历史弹层：非空时显示本地存盘列表（当前页）。
    std::optional<std::vector<HistoryEntry>> history;
    // 历史弹层：搜索 / 盘型筛选 / 日期范围（YYYY-MM-DD，空 = 不限）/ 分页。
    std::string history_query;
    std::optional<int> history_pan_filter; // qimen::PanType value；nullopt = 全部
    std::string history_date_from;
    std::string history_date_to;
    int history_page = 0;
    int history_total = 0;
    // 存盘对话框（标题 / 备注）与清空确认。
    std::optional<HistorySaveDraft> history_save;
    bool history_clear_confirm = false;
    // 设置弹层与关于弹层。
    std::optional<SettingsPopup> settings;
    std::optional<AboutPopup> about;

    // 通用文本编辑焦点与缓冲：一次只编辑一处。
    // "" 无；"name" 命理姓名；"history.search" 标题搜索；
    // "history.save.title" / "history.save.note" 存盘对话框；
    // "history.note:<id>" 历史条目备注。
    std::string text_focus;
    std::string text_buffer;

    // 历史后台状态：界面只读，由宿主在完成后清回 idle。
    HistoryActivity history_activity = HistoryActivity::idle;
    std::string history_message;
    std::string history_backend_label;

    // 顶部浮动提示（不参与布局/命中）。
    std::optional<Notice> notice;

    // 系统字体族列表（设置弹层的字体选择器）；中文字体单独过滤。
    std::vector<std::string> font_families;
    std::vector<std::string> cjk_font_families;

    // 当前五族字体与主题名；字体恢复走运行时 set_fonts。
    FontSelection fonts;
    std::string theme_name = "light";

    // 心盘布盘草稿（非空时显示居中的单宫编辑器弹层）。
    std::optional<XinPanDraft> xinpan;

    // 命理下钻：选择值与 MingLiSource 算好的视图 / 列式表格（scene 只读）。
    MingLiDrill mingli_drill;
    std::optional<qimen::analysis::MingLiViewData> mingli_drill_view;
    std::optional<qimen::analysis::MingLiPanel> mingli_panel;

    // Mini 模式：按 mini_mode.hpp 的契约隐藏左栏与右栏。
    bool mini = false;

    // 心盘坤 2 取局的两个选项（「2局 → 戊X」/「5局 → X戊」），由 XinPanSource 给。
    std::array<std::string, 2> xinpan_kun2_options{};

    // 右栏页签（"" = 按盘型默认页）与被折叠起来的卡片 id（side.*）。
    std::string side_tab;
    std::vector<std::string> side_collapsed;
    // 顶部时间下拉：打开中的字段（year/month/day/hour/minute，"" = 关闭）。
    std::string time_picker;
    float time_picker_scroll = 0.0f;

    // 设置 / 关于里展示的路径与令牌状态（宿主填）。
    std::string export_dir_label;
    std::string history_token_label;
    std::string config_path_label;
    std::string history_dir_label;

    // 外圈模式与三个显示开关（工具列）。这些都是额外信息层，默认关闭。
    RingMode ring_mode = RingMode::none;
    bool show_life_stage = false;
    bool show_earth_deity = false;
    bool show_human_deity = false;

    // 移星换斗：0 = 不转，1–7 = 顺转 N 宫。
    int rotation = 0;

    // 金口诀地分索引；-1 = 自动。
    int jinkou_difen = -1;

    // 山向 13 张副盘是独立展示：年份偏移 0/1/2（今年/明年/后年），
    // 首次进入山向时角度取主盘当前向度，之后只由副盘顶部控件改变。
    int subchart_year_offset = 0;
    int subchart_year = 0;  // 副盘实际年份（当前年 + 偏移）
    int subchart_degree = -1;  // -1：尚未初始化，取主盘当前向度
    std::vector<qimen::ShanXiangItem> subcharts;

    // 左栏六项的过渡动画（顺序同 palette::pan_types）。
    std::array<NavAnim, 6> nav_anim{};

    // 盘面淡入：0 → 1；盘型 / 时间 / 局数变化后从 0 重放。
    float board_fade = 1.0f;

    // 盘型切换交叉淡化：旧盘（旋转后的显示盘）叠在新盘上，透明度 1 → 0。
    std::optional<qimen::ChartData> previous_display;
    float crossfade = 0.0f;

    // 窗口内容宽度（逻辑像素）。窄于 1180 时进入紧凑布局。
    float viewport_width = 1440.0f;
    float viewport_height = 900.0f;

    // 衬页内缩（--sheet）：Scene 根节点的内边距。
    float sheet_inset = 0.0f;

    // 客户端装饰（自绘标题栏）与其窗口状态。
    bool csd = false;
    bool maximized = false;
    bool tiled = false;
    bool fullscreen = false;
    bool activated = true;

    // 浮动窗口：客户端装饰且未最大化 / 平铺 / 全屏——才有圆角与阴影。
    [[nodiscard]] bool floating() const {
        return csd && !maximized && !tiled && !fullscreen;
    }

    // 紧凑布局：窄于 1180 或矮于 740（Mini 的 680×680 也走紧凑）。
    [[nodiscard]] bool compact() const {
        return viewport_width < 1180.0f || viewport_height < 740.0f;
    }

    // 主题：默认浅色（Paper）。
    bool dark = false;
};

} // namespace yinpanqimen
