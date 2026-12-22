#include "scene.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "libliui/ui/canvas.hpp"
#include "libliui/ui/theme.hpp"

#include <qimen/constants/changsheng.h>
#include <qimen/constants/names.h>
#include <qimen/content/data.h>
#include <qimen/constants/wuxing.h>
#include <qimen/utf8.h>

#include "mini_mode.hpp"
#include "palette.hpp"

namespace yinpanqimen {
namespace {

namespace ui = libliui::ui;
namespace core = libliui::core;
namespace xun = libliui::xun;

using xun::Align;
using xun::Insets;
using xun::Kind;
using xun::Length;
using xun::Node;
using xun::SizeSpec;
using xun::SpaceToken;
using xun::State;
using xun::Style;

// ---- 布局常量（逻辑像素）-------------------------------------------------

constexpr float kNavWidth = 196.0f;
constexpr float kSideWidth = 336.0f;
constexpr float kTopPadX = 28.0f;
constexpr float kTopPadY = 12.0f;
constexpr float kInfoLabelWidth = 44.0f;
constexpr float kInfoRowGap = 5.0f;
constexpr float kPillarGap = 30.0f;
constexpr float kNavItemHeight = 40.0f;
constexpr float kCompactNavWidth = 72.0f;
constexpr float kCompactSideWidth = 288.0f;
constexpr float kCompactBreakpoint = 1180.0f;
constexpr float kCenterPadX = 24.0f;
constexpr float kCenterPadY = 14.0f;
constexpr float kPalacePadX = 8.0f;
constexpr float kPalacePadY = 4.0f;

// ---- 小工具 ---------------------------------------------------------------

std::string join(const std::vector<std::string> &items, const char *separator) {
    std::string result;
    for (std::size_t index = 0; index < items.size(); ++index) {
        if (index != 0) {
            result += separator;
        }
        result += items[index];
    }
    return result;
}

Node make_node(std::string id, Kind kind) {
    Node node;
    node.id = std::move(id);
    node.kind = kind;
    return node;
}

Node make_text(std::string id, std::string text, std::string role_name) {
    Node node = make_node(std::move(id), Kind::text);
    node.role_name = std::move(role_name);
    node.text = std::move(text);
    return node;
}

Node make_leaf(std::string id, std::string leaf) {
    Node node = make_node(std::move(id), Kind::custom);
    node.leaf = std::move(leaf);
    return node;
}

void fill_width(Node &node) { node.layout.width = SizeSpec::fill(); }

void fill_size(Node &node) {
    node.layout.width = SizeSpec::fill();
    node.layout.height = SizeSpec::fill();
}

void hug_size(Node &node) {
    node.layout.width = SizeSpec::hug();
    node.layout.height = SizeSpec::hug();
}

void pad(Node &node, float left, float top, float right, float bottom) {
    node.layout.padding = Insets{Length::px(left), Length::px(top),
                                 Length::px(right), Length::px(bottom)};
}

void gap_px(Node &node, float value) { node.layout.gap = Length::px(value); }

void single_line(Node &node) {
    node.layout.max_lines = 1;
    node.layout.overflow = xun::TextOverflow::ellipsis;
}

// 固定高度控件里的文字：高度不够时交给 libliui shrink_text 自动缩小；
// 正常字号仍按 hug 的视觉高度居中，不改变控件尺寸。
void bounded_label(Node &node, float height = 20.0f) {
    node.layout.height = SizeSpec::fixed(Length::px(height));
    node.layout.shrink_text = true;
}

void push(Node &parent, Node child) {
    parent.children.push_back(std::move(child));
}

// ---- 反馈层 ---------------------------------------------------------------
//
// 悬停 / 按下 / 选中的背景与描边各是一层 leaf，透明度取 ViewState 里的弹簧值，
// 由宿主每帧推进。按钮因此变成 overlay：反馈层在下，内容在上。

float spring_of(const ViewState &view, const std::string &id,
                const motion::AnimatedValue NodeAnim::*member) {
    const auto found = view.anims.find(id);
    if (found == view.anims.end()) {
        return 0.0f;
    }
    return std::clamp(
        static_cast<float>((found->second.*member).value()), 0.0f, 1.0f);
}

float hover_of(const ViewState &view, const std::string &id) {
    return spring_of(view, id, &NodeAnim::hover);
}

float press_of(const ViewState &view, const std::string &id) {
    return spring_of(view, id, &NodeAnim::press);
}

Node fx_layer(const std::string &id, const char *suffix, float radius) {
    Node layer = make_leaf(id + suffix, "ypq.fx");
    fill_size(layer);
    layer.style.radius = radius;
    return layer;
}

Node fx_base(const std::string &id, float radius, ui::ThemeColor fill,
             ui::ThemeColor border, float border_width) {
    Node layer = fx_layer(id, ".base", radius);
    layer.style.fill = fill;
    layer.style.border = border;
    layer.style.border_width = border_width;
    return layer;
}

Node fx_hover(const ViewState &view, const std::string &id, float radius,
              ui::ThemeColor fill) {
    Node layer = fx_layer(id, ".fx.hover", radius);
    layer.style.fill = fill;
    layer.style.opacity = hover_of(view, id);
    layer.style.opacity_channel = id + ".fx.hover";
    return layer;
}

Node fx_press(const ViewState &view, const std::string &id, float radius) {
    Node layer = fx_layer(id, ".fx.press", radius);
    layer.style.fill = ui::ThemeColor::press;
    layer.style.opacity = press_of(view, id);
    layer.style.opacity_channel = id + ".fx.press";
    return layer;
}

// ---- role recipe ----------------------------------------------------------
//
// 巽为风没有全局 role registry，role recipe 是 Scene 的值。名字用 ypq. 前缀，
// 颜色只用主题语义色。

std::vector<xun::RoleRecipe> make_roles() {
    const auto recipe = [](std::string name, Style style,
                           xun::StateStyle state_style = {}) {
        return xun::RoleRecipe{.name = std::move(name),
                               .style = style,
                               .state_style = state_style};
    };
    const auto text = [](ui::TextRole role, ui::ThemeColor color,
                         bool alternate = false) {
        Style style{.text_role = role, .text_color = color};
        if (alternate) {
            style.font_family = xun::FontFamily::alternate;
        }
        return style;
    };
    const auto shadowed = [](Style style, float blur, float alpha) {
        style.text_shadow = core::Shadow{
            .color = core::Color{0.0f, 0.0f, 0.0f, alpha},
            .offset_x = 0.0f,
            .offset_y = 0.0f,
            .blur = blur,
        };
        return style;
    };
    return {
        recipe("ypq.label", text(ui::TextRole::caption, ui::ThemeColor::text_dim)),
        recipe("ypq.value", text(ui::TextRole::body, ui::ThemeColor::text)),
        recipe("ypq.value.accent",
               text(ui::TextRole::body, ui::ThemeColor::accent)),
        recipe("ypq.section",
               text(ui::TextRole::caption, ui::ThemeColor::text_dim)),
        recipe("ypq.pillar.label",
               text(ui::TextRole::caption, ui::ThemeColor::text_dim)),
        recipe("ypq.pillar.char",
               text(ui::TextRole::heading, ui::ThemeColor::text)),
        recipe("ypq.pillar.glyph",
               text(ui::TextRole::display, ui::ThemeColor::text)),
        recipe("ypq.nav.item", text(ui::TextRole::label, ui::ThemeColor::text),
               xun::StateStyle{
                   .hover = Style{.text_color = ui::ThemeColor::accent},
                   .selected = Style{.text_color = ui::ThemeColor::accent}}),
        // 盘面：八神 / 九星 / 八门 / 天盘干 / 地盘干
        recipe("ypq.palace.symbol",
               shadowed(text(ui::TextRole::display, ui::ThemeColor::text, true),
                        7.0f, 0.30f)),
        // 盘面：四维字（玄女），与八神 / 九星 / 星门同字号
        recipe("ypq.palace.corner",
               shadowed(text(ui::TextRole::display, ui::ThemeColor::metal, true),
                        4.0f, 0.24f)),
        // 盘面：人八神 / 地八神，与天/地盘干、九星、八门同字号
        recipe("ypq.palace.minor",
               shadowed(text(ui::TextRole::display, ui::ThemeColor::text_dim, true),
                        3.5f, 0.22f)),
        // 心盘底图：原盘符号的淡色影子
        recipe("ypq.palace.ghost",
               shadowed(text(ui::TextRole::display, ui::ThemeColor::text_dim, true),
                        5.0f, 0.20f)),
        // 天盘干 / 地盘干上方的十二长生注音
        recipe("ypq.palace.stage",
               shadowed(text(ui::TextRole::micro, ui::ThemeColor::text_dim, true),
                        2.0f, 0.16f)),
        // 顶部控件文字
        recipe("ypq.window",
               text(ui::TextRole::label, ui::ThemeColor::text_dim)),
        recipe("ypq.control",
               text(ui::TextRole::caption, ui::ThemeColor::text)),
        // 开关的"开"态：浅底 + 强调色文字（不用实心强调色）。
        recipe("ypq.control.on",
               text(ui::TextRole::caption, ui::ThemeColor::accent)),
    };
}

// ---- 顶部信息区 -----------------------------------------------------------

Node make_rule(const std::string &id, bool horizontal);

// 一行"标签 + 值"。
Node info_row(const std::string &id, std::string label, std::string value,
              const char *value_role = "ypq.value",
              float text_scale = 1.0f, bool unified = false,
              bool wrap = false) {
    Node row = make_node(id, Kind::row);
    fill_width(row);
    gap_px(row, unified ? 2.0f : 10.0f);
    row.layout.align_y = wrap ? Align::start : Align::center;

    Node label_node;
    if (unified) {
        // 顶部信息条：标签与值同字号，标签直接 hug 并带冒号，不再用固定宽
        // 把值推到远处。
        label_node = make_text(id + ".label", std::move(label) + "：",
                               "ypq.value");
        label_node.style.text_color = ui::ThemeColor::text_dim;
        label_node.layout.width = SizeSpec::hug();
    } else {
        label_node =
            make_text(id + ".label", std::move(label), "ypq.label");
        label_node.layout.width = SizeSpec::fixed(Length::px(kInfoLabelWidth));
    }
    if (text_scale != 1.0f) {
        label_node.style.text_scale = text_scale;
    }
    push(row, std::move(label_node));

    Node value_node = make_text(id + ".value", std::move(value), value_role);
    if (text_scale != 1.0f) {
        value_node.style.text_scale = text_scale;
    }
    fill_width(value_node);
    if (!wrap) {
        single_line(value_node);
    }
    push(row, std::move(value_node));
    return row;
}

// 一柱：柱标签 + 竖排干支（天干在上、地支在下，各字取五行色；与 Qt 版一致）。
Node pillar(const std::string &id, const std::string &label,
            const std::string &gan_zhi, float label_scale = 1.0f,
            float glyph_scale = 1.0f) {
    Node column = make_node(id, Kind::column);
    hug_size(column);
    gap_px(column, 4.0f);
    column.layout.align_x = Align::center;
    Node label_node = make_text(id + ".label", label, "ypq.pillar.label");
    if (label_scale != 1.0f) {
        label_node.style.text_scale = label_scale;
    }
    push(column, std::move(label_node));

    Node chars = make_node(id + ".chars", Kind::column);
    hug_size(chars);
    gap_px(chars, 0.0f);
    chars.layout.align_x = Align::center;
    const std::size_t count = qimen::utf8::count(gan_zhi);
    for (std::size_t index = 0; index < count; ++index) {
        const std::string ch = qimen::utf8::at_str(gan_zhi, index);
        Node glyph = make_text(id + ".chars." + std::to_string(index), ch,
                               "ypq.pillar.glyph");
        glyph.style.text_color = palette::wuxing_color(ch);
        if (glyph_scale != 1.0f) {
            glyph.style.text_scale = glyph_scale;
        }
        push(chars, std::move(glyph));
    }
    push(column, std::move(chars));
    return column;
}

// 盘面中心相对窗口中心的横向偏移：左右栏不等宽、完整模式还有盘面工具列，
// 所以顶部四柱需要向左移，才能落在离九宫（也就是方盘中心）的正上方。
float pillars_board_offset(const ViewState &view) {
    if (view.mini) {
        // Mini 隐藏左右栏，只留右侧 134px 工具列和 8px 间距。
        return (134.0f + 8.0f) / 2.0f;
    }
    const float nav = view.compact() ? kCompactNavWidth : kNavWidth;
    const float side = view.compact() ? kCompactSideWidth : kSideWidth;
    float offset = (side - nav) / 2.0f;
    if (!view.compact()) {
        // 完整模式右侧有 100px 工具列和 8px 间距。
        offset += (100.0f + 8.0f) / 2.0f;
    }
    return offset;
}

// 顶部信息区：左 5 行 / 居中四柱 / 右 5 行。三块等宽；空间允许时，
// 中间的四柱（刻盘五柱）向左移到主盘离宫的正上方。
Node make_top(const ViewState &view, const qimen::ChartData &chart) {
    Node top = make_node("top", Kind::row);
    fill_width(top);
    top.layout.height = SizeSpec::hug();
    top.layout.align_y = Align::center;
    // 衬页模式内容区更矮：信息区与盘型条的上下 padding 各收 4px。
    const bool tight = view.sheet_inset > 0.0f;
    const float pad_y = tight ? kTopPadY - 4.0f : kTopPadY;
    pad(top, kTopPadX, pad_y, kTopPadX, pad_y);

    const auto make_block = [&](const std::string &id, Align align) {
        Node block = make_node(id, Kind::column);
        fill_width(block);
        block.layout.height = SizeSpec::hug();
        block.layout.align_x = align;
        gap_px(block, kInfoRowGap);
        return block;
    };

    const bool mini = view.mini;
    const float info_scale = mini ? 0.8f : 1.0f;
    const std::size_t pillar_count =
        std::min(chart.pillar_labels.size(), chart.pillars.size());
    // 四柱按实际列宽（干支 display 为 28px）算缩放，而不是按旧公式里
    // 过宽的 56px 估；Mini 下放大后与左右信息块的上下沿基本持平。
    const float pillar_gap = mini ? (pillar_count > 4 ? 16.0f : 22.0f)
                                  : kPillarGap;
    float pillar_scale = 1.0f;
    if (mini) {
        const float block_width =
            (view.viewport_width - 2.0f * kTopPadX) / 3.0f;
        const float gaps =
            static_cast<float>(pillar_count > 1 ? pillar_count - 1 : 0) *
            pillar_gap;
        const float available = std::max(0.0f, block_width - gaps);
        pillar_scale = std::clamp(
            available / (static_cast<float>(std::max<std::size_t>(
                              pillar_count, 1)) * 28.0f),
            0.55f, pillar_count > 4 ? 0.96f : 1.05f);
    }
    const auto top_row = [&](const std::string &id, const std::string &label,
                             const std::string &value,
                             const char *value_role = "ypq.value",
                             bool wrap = false) {
        return info_row(id, label, value, value_role, info_scale, true, wrap);
    };

    const float top_width =
        view.viewport_width - 2.0f * view.sheet_inset;
    const float middle_width =
        (top_width - 2.0f * kTopPadX) / 3.0f;
    const float pillar_row_width =
        static_cast<float>(pillar_count) * 28.0f * pillar_scale +
        static_cast<float>(pillar_count > 1 ? pillar_count - 1 : 0) *
            pillar_gap;
    const float shift = pillars_board_offset(view);
    // 为了把中间块的中心从窗口中心挪到离宫中心，左块收窄 shift，
    // 中间块保持等宽并整体左移；右块吃掉剩余空间。左块仍需按原宽度
    // 容纳五行信息，空间不足就维持原三栏等宽，不硬挤。
    constexpr float kTopLeftMinWidth = 260.0f;
    const bool align_pillars =
        shift > 0.0f && middle_width >= pillar_row_width &&
        middle_width - shift >= kTopLeftMinWidth;

    Node left = make_block("top.left", Align::start);
    if (align_pillars) {
        left.layout.width =
            SizeSpec::fixed(Length::px(middle_width - shift));
    }
    push(left, top_row("top.left.solar", "公历", chart.solar_text));
    push(left, top_row("top.left.lunar", "农历", chart.lunar_text_full));
    // Mini 也恢复节气；文本较长时在左块内换行，不挤占右侧四柱。
    push(left, top_row("top.left.jieqi", "节气", chart.jie_qi_text,
                       "ypq.value", true));
    push(left, top_row("top.left.ju", "局数", chart.ju_label(),
                       "ypq.value.accent"));
    push(left, top_row("top.left.yuejiang", "月将", chart.moon_general));
    push(top, std::move(left));

    Node middle = make_block("top.pillars", Align::center);
    if (align_pillars) {
        middle.layout.width = SizeSpec::fixed(Length::px(middle_width));
    }
    Node pillars = make_node("top.pillars.row", Kind::row);
    hug_size(pillars);
    gap_px(pillars, pillar_gap);
    for (std::size_t index = 0; index < pillar_count; ++index) {
        push(pillars, pillar("top.pillar." + std::to_string(index),
                             chart.pillar_labels[index], chart.pillars[index],
                             pillar_scale, pillar_scale));
    }
    push(middle, std::move(pillars));
    push(top, std::move(middle));

    Node right = make_block("top.right", Align::end);
    push(right, top_row("top.right.xunshou", "旬首", chart.xun_shou));
    push(right, top_row("top.right.zhifu", "值符", chart.zhi_fu));
    push(right, top_row("top.right.zhishi", "值使", chart.zhi_shi));
    push(right, top_row("top.right.maxing", "马星", chart.ma_xing));
    push(right, top_row("top.right.kongwang", "空亡", chart.kong_wang));
    push(top, std::move(right));
    return top;
}

// ---- 左栏：六种盘型 -------------------------------------------------------

float nav_width(const ViewState &view) {
    return view.compact() ? kCompactNavWidth : kNavWidth;
}

float side_width(const ViewState &view) {
    return view.compact() ? kCompactSideWidth : kSideWidth;
}

Node make_nav(const ViewState &view) {
    const bool compact = view.compact();
    Node nav = make_node("nav", Kind::column);
    nav.layout.width = SizeSpec::fixed(Length::px(nav_width(view)));
    nav.layout.height = SizeSpec::fill();
    pad(nav, compact ? 8.0f : 14.0f, 18.0f, compact ? 8.0f : 14.0f, 18.0f);
    gap_px(nav, 4.0f);

    if (!compact) {
        Node title = make_text("nav.title", "盘型", "ypq.section");
        pad(title, 10.0f, 0.0f, 0.0f, 6.0f);
        push(nav, std::move(title));
    }

    for (std::size_t index = 0; index < palette::pan_types.size(); ++index) {
        const qimen::PanType pan = palette::pan_types[index];
        const std::string id =
            "nav.pan." + std::string(qimen::pan_type_save_mode(pan));
        const float select =
            std::clamp(static_cast<float>(view.nav_anim[index].select.value()),
                       0.0f, 1.0f);

        // item = overlay：下层是背景 leaf（铺满整行），上层是内容 row。
        // 背景不能直接当 row 的子节点——row 的 Fill 只分"剩余空间"。
        Node item = make_node(id, Kind::overlay);
        fill_width(item);
        item.layout.height = SizeSpec::fixed(Length::px(kNavItemHeight));

        Node background = make_leaf(id + ".bg", "ypq.nav.bg");
        fill_size(background);
        background.style.radius = 8.0f;
        push(item, std::move(background));

        Node content = make_node(id + ".content", Kind::row);
        fill_size(content);
        content.layout.align_y = Align::center;
        pad(content, compact ? 8.0f : 10.0f, 0.0f, compact ? 8.0f : 10.0f,
            0.0f);
        gap_px(content, compact ? 6.0f : 10.0f);
        if (compact) {
            content.layout.align_x = Align::center;
        }

        if (select > 0.01f) {
            Node indicator = make_leaf(id + ".indicator", "ypq.nav.indicator");
            indicator.layout.width = SizeSpec::fixed(Length::px(3.0f));
            indicator.layout.height = SizeSpec::fixed(Length::px(16.0f));
            indicator.style.opacity = select;
            indicator.style.opacity_channel =
                "nav.select." +
                std::string(qimen::pan_type_save_mode(pan));
            push(content, std::move(indicator));
        }

        {
            // 线稿图标：同样按选中进度从弱色插值到强调色。
            Node icon = make_leaf(
                id + ".icon",
                "ypq.icon." + std::string(qimen::pan_type_save_mode(pan)));
            icon.layout.width = SizeSpec::fixed(Length::px(compact ? 12.0f
                                                                   : 16.0f));
            icon.layout.height = SizeSpec::fixed(Length::px(compact ? 12.0f
                                                                    : 16.0f));
            // 用 text 色通道（leaf 不会被引擎自动铺底色）。
            icon.style.text_role = ui::TextRole::micro;
            icon.style.text_color = ui::ThemeColor::text_dim;
            icon.style.text_mix = xun::ColorMix{
                .from = ui::ThemeColor::text_dim,
                .to = ui::ThemeColor::accent,
                .amount = select,
                .amount_channel =
                    "nav.select." +
                    std::string(qimen::pan_type_save_mode(pan)),
            };
            push(content, std::move(icon));
        }

        if (!compact) {
            // 单个文本节点按选中进度在正文色和强调色之间插值。
            Node label = make_text(id + ".label", palette::pan_name(pan),
                                   "ypq.nav.item");
            label.layout.width = SizeSpec::fill();
            label.style.text_mix = xun::ColorMix{
                .from = ui::ThemeColor::text,
                .to = ui::ThemeColor::accent,
                .amount = select,
                .amount_channel =
                    "nav.select." +
                    std::string(qimen::pan_type_save_mode(pan)),
            };
            push(content, std::move(label));
        }

        Node keycap = make_text(id + ".key", std::to_string(index + 1),
                                "ypq.label");
        push(content, std::move(keycap));
        push(item, std::move(content));
        push(nav, std::move(item));
    }
    return nav;
}

// ---- 中间：九宫盘面 -------------------------------------------------------

// 一行里的一个槽：等宽，按 align 决定子项贴左 / 居中 / 贴右。
Node slot(const std::string &id, Align align) {
    Node column = make_node(id, Kind::column);
    fill_width(column);
    column.layout.height = SizeSpec::hug();
    column.layout.align_x = align;
    return column;
}

// 盘面符号：一个字一个节点，方便逐字着色。
Node symbol(const std::string &id, const std::string &text, const char *role,
            std::optional<ui::ThemeColor> color = std::nullopt) {
    Node node = make_text(id, text, role);
    if (color) {
        node.style.text_color = *color;
    }
    return node;
}

// 四害 → 自定义色（theme 里按 Qt 版口径挂 sihai.* 自定义色）。
std::optional<std::string> sihai_custom_color(qimen::SiHai state) {
    switch (state) {
    case qimen::SiHai::Xing:
        return "sihai.xing";
    case qimen::SiHai::Mu:
        return "sihai.mu";
    case qimen::SiHai::XingMu:
        return "sihai.xingmu";
    case qimen::SiHai::Po:
        return "sihai.po";
    case qimen::SiHai::Kong:
        return "sihai.kong";
    case qimen::SiHai::Ma:
        return "sihai.ma";
    case qimen::SiHai::None:
        break;
    }
    return std::nullopt;
}

// 天盘干 / 地盘干：上方一行十二长生注音，下面 1–2 字逐字按四害着色
// （击刑 / 入墓 / 刑+墓），无四害用正文色；五行色只用在信息条与四柱。
Node stem_symbols(const std::string &id, int palace, const std::string &text,
                  const char *role, qimen::SiHai first_state,
                  qimen::SiHai second_state, bool with_stage,
                  std::optional<ui::ThemeColor> uniform_color = std::nullopt,
                  float text_scale = 1.0f) {
    // 长生注音不参与行高与垂直对齐：用 1px 绘制层画在字上方，
    // 这样天盘干 / 九星能严格按同一中线对齐，地盘干 / 八门也能贴宫底。
    Node cell = make_node(id, Kind::overlay);
    fill_width(cell);
    cell.layout.height = SizeSpec::hug();
    cell.layout.align_x = Align::start;

    Node row = make_node(id + ".chars", Kind::row);
    hug_size(row);
    gap_px(row, 2.0f);
    const std::size_t count = qimen::utf8::count(text);
    for (std::size_t index = 0; index < count; ++index) {
        const std::string ch = qimen::utf8::at_str(text, index);
        const qimen::SiHai state = index == 0 ? first_state : second_state;
        Node ch_node = symbol(id + ".chars." + std::to_string(index), ch,
                              role);
        if (uniform_color) {
            ch_node.style.text_color = *uniform_color;
        } else if (const auto custom = sihai_custom_color(state)) {
            ch_node.style.custom_text_color = *custom;
        } else {
            ch_node.style.text_color = ui::ThemeColor::text;
        }
        if (text_scale != 1.0f) {
            ch_node.style.text_scale = text_scale;
        }
        push(row, std::move(ch_node));
    }
    push(cell, std::move(row));
    if (with_stage) {
        const std::string stage =
            std::string(qimen::changsheng::for_stem(palace, text));
        if (!stage.empty()) {
            Node note = make_leaf(id + ".stage", "ypq.palace.stage");
            note.text = stage;
            note.role_name = "ypq.palace.stage";
            // 注音铺满槽位，绘制时按当前干字的实际字宽取绝对中心；
            // 窗口缩放/拖动只改布局，不会依赖构建时的固定宽度。
            fill_width(note);
            note.layout.height = SizeSpec::fixed(Length::px(1.0f));
            note.layout.align_y = Align::start;
            note.hit_transparent = true;
            push(cell, std::move(note));
        }
    }
    return cell;
}

Node palace_line(const std::string &id, std::optional<Node> left,
                 std::optional<Node> middle, std::optional<Node> right,
                 Align vertical, std::array<float, 3> weights) {
    Node line = make_node(id, Kind::row);
    fill_width(line);
    line.layout.height = SizeSpec::hug();
    // 行内槽位按 vertical 对齐；行自身在宫内 grid 里的位置由行高控制。
    line.layout.align_y = vertical;
    const auto fill_slot = [&](const char *suffix, Align align,
                               std::optional<Node> &content, float weight) {
        Node cell = slot(id + suffix, align);
        // 天/地盘干在左槽，星/门在右槽；左槽给两字干留足宽度，右槽只需
        // 容纳单符号。外圈放大后仍不能让宫格内容溢出。
        cell.layout.width = SizeSpec::fill(weight);
        if (content) {
            push(cell, std::move(*content));
        }
        push(line, std::move(cell));
    };
    fill_slot(".l", Align::start, left, weights[0]);
    fill_slot(".m", Align::center, middle, weights[1]);
    fill_slot(".r", Align::end, right, weights[2]);
    return line;
}

// 一宫三行：
//   八神 | 四维字 | 空亡圈
//   天盘干 | 人八神 | 九星
//   地盘干 | 地八神 | 八门
Node make_palace(const ViewState &view, const qimen::ChartData &chart,
                 int number) {
    const std::string id = "board.palace." + std::to_string(number);
    const std::size_t index = static_cast<std::size_t>(number - 1);
    // 心盘未布的宫：palaces 为空，原盘在 background_palaces。空宫用淡色画
    // 底图，让"空白待布"看起来是有意的，而不是坏掉。
    const bool ghost = !chart[number].has_any_symbol() &&
                       chart.background_palaces.has_value();
    const qimen::PalaceData &palace =
        ghost ? (*chart.background_palaces)[index] : chart[number];
    const char *symbol_role =
        ghost ? "ypq.palace.ghost" : "ypq.palace.symbol";
    const std::optional<ui::ThemeColor> stem_color =
        ghost ? std::optional<ui::ThemeColor>(ui::ThemeColor::text_dim)
              : std::nullopt;

    // 三宫通气：选中宫标"本"，同时标出它的先天宫与后天宫。
    std::string relation;
    ui::ThemeColor relation_color = ui::ThemeColor::accent;
    if (view.show_three_palaces && view.selected_palace != 0 &&
        chart.pan_type != qimen::PanType::ShanXiang) {
        if (number == view.selected_palace) {
            relation = "本";
        } else if (number == qimen::names::xian_tian_palace(
                                 view.selected_palace)) {
            relation = "先";
            relation_color = ui::ThemeColor::water;
        } else if (number == qimen::names::hou_tian_palace(
                                 view.selected_palace)) {
            relation = "后";
            relation_color = ui::ThemeColor::fire;
        }
    }

    // overlay：底色 / 关系边框 / 悬停 / 选中边框在下，宫内文字在上。
    Node cell = make_node(id, Kind::overlay);
    fill_size(cell);
    push(cell, fx_base(id, 0.0f, ui::ThemeColor::elevated,
                       ui::ThemeColor::elevated, 0.0f));
    if (!relation.empty() && relation != "本") {
        // 先天 / 后天宫：各自的边框色。
        Node border = fx_layer(id, ".relation.border", 0.0f);
        border.style.border = relation_color;
        border.style.border_width = 1.5f;
        push(cell, std::move(border));
    }
    {
        // 九宫 hover 无动画；只有左键选中后立即出现三宫关系与选中框。
        Node selected = fx_layer(id, ".fx.sel", 0.0f);
        selected.style.border = ui::ThemeColor::accent;
        selected.style.custom_border = "brand";
        selected.style.border_width = 2.0f;
        selected.style.opacity = view.selected_palace == number ? 1.0f : 0.0f;
        push(cell, std::move(selected));
    }

    // 三行直接做 1 列 grid：row2 垂直 fill，row1/row3 按内容高度，
    // 避免 full-size overlay 行层盖住其它行的点击目标。
    Node inner = make_node(id + ".inner", Kind::grid);
    inner.layout.columns = 1;
    gap_px(inner, 0.0f);
    fill_size(inner);
    // 衬页模式内容区更矮：宫内上下 padding 再收 2px。
    const float pad_y =
        view.sheet_inset > 0.0f ? kPalacePadY - 2.0f : kPalacePadY;
    const float pad_x = view.mini
                            ? 4.0f
                            : (view.sheet_inset > 0.0f ? kPalacePadX - 4.0f
                                                       : kPalacePadX);
    pad(inner, pad_x, pad_y, pad_x, pad_y);

    // 阴盘：中宫不写符号。
    if (palace.is_center()) {
        push(cell, std::move(inner));
        return cell;
    }

    std::optional<Node> kong;
    if (palace.is_kong) {
        Node ring = make_leaf(id + ".kong", "ypq.ring");
        // 与宫内符号同字号，才能和八神同行、和九星同列对齐。
        ring.layout.width = SizeSpec::fixed(Length::px(28.0f));
        ring.layout.height = SizeSpec::fixed(Length::px(28.0f));
        // 颜色由 ypq.ring 自绘时读取 sihai.kong；不要设 style.border，
        // 否则通用盒子还会多画一圈方形边。
        ring.style.border_width = 1.5f;
        kong = std::move(ring);
    }

    if (!relation.empty()) {
        // 角标与空亡圈同在第 1 行右槽，不额外占一行。
        Node holder = make_node(id + ".row1.extra", Kind::column);
        hug_size(holder);
        holder.layout.align_x = Align::end;
        Node row = make_node(id + ".row1.extra.row", Kind::row);
        hug_size(row);
        gap_px(row, 4.0f);
        row.layout.align_y = Align::center;
        Node tag = make_text(id + ".relation", relation, "ypq.palace.stage");
        tag.style.text_color = relation_color;
        push(row, std::move(tag));
        if (kong) {
            push(row, std::move(*kong));
        }
        push(holder, std::move(row));
        kong = std::move(holder);
    }

    // Mini 左右槽加宽后，天/地盘干与神/星/门同字号；普通紧凑下两字干要
    // 放进更窄的左槽（1024×680 时槽宽 50px），缩到 0.85 才能不溢出。
    const float stem_scale = view.compact() && !view.mini ? 0.85f : 1.0f;
    // 完整模式左右槽对称，保证人/地八神落在天/地盘干首字与星/门的中线；
    // Mini 不显示人/地八神，但仍要给两字寄干留够 58px，沿用非对称槽宽。
    const std::array<float, 3> center_weights =
        view.mini ? std::array<float, 3>{5.5f, 2.0f, 2.5f}
                  : std::array<float, 3>{4.0f, 2.0f, 4.0f};

    Node row1 = palace_line(id + ".row1",
                     symbol(id + ".deity", palace.deity.value_or(""),
                            symbol_role),
                     symbol(id + ".corner",
                            !view.mini && view.ring_mode == RingMode::xuannv
                                ? chart.xuan_nv_corners[index]
                                : std::string(),
                            "ypq.palace.corner"),
                     std::move(kong), Align::center, {4.0f, 2.0f, 4.0f});
    push(inner, std::move(row1));
    Node row2 = palace_line(id + ".row2",
                     stem_symbols(id + ".heaven",
                                  number, palace.heaven_stem.value_or(""),
                                  symbol_role, palace.heaven_state,
                                  palace.heaven_state2,
                                  !ghost && view.show_life_stage &&
                                      (!view.compact() || view.mini),
                                  stem_color, stem_scale),
                     symbol(id + ".human",
                            view.show_human_deity && !view.mini
                                ? chart.human_deities[index]
                                : std::string(),
                            "ypq.palace.minor",
                            ghost ? std::nullopt
                                  : std::optional<ui::ThemeColor>(
                                        ui::ThemeColor::water)),
                     symbol(id + ".star", palace.star.value_or(""),
                            symbol_role), Align::center, center_weights);
    row2.layout.height = SizeSpec::fill();
    push(inner, std::move(row2));
    Node row3 = palace_line(id + ".row3",
                     stem_symbols(id + ".earth",
                                  number, palace.earth_stem.value_or(""),
                                  symbol_role, palace.earth_state,
                                  palace.earth_state2,
                                  !ghost && view.show_life_stage &&
                                      (!view.compact() || view.mini),
                                  stem_color, stem_scale),
                     symbol(id + ".earth_deity",
                            view.show_earth_deity && !view.mini
                                ? chart.earth_deities[index]
                                : std::string(),
                            "ypq.palace.minor",
                            ghost ? std::nullopt
                                  : std::optional<ui::ThemeColor>(
                                        ui::ThemeColor::earth)),
                     [&]() {
                         Node gate = symbol(id + ".gate",
                                            palace.gate.value_or(""),
                                            symbol_role);
                         if (!ghost && palace.is_gate_po()) {
                             gate.style.custom_text_color = "sihai.po";
                         }
                         return gate;
                     }(), Align::center, center_weights);
    push(inner, std::move(row3));
    push(cell, std::move(inner));
    return cell;
}

// 盘型条：盘型全名 + 一句盘型专属摘要。
std::string pan_summary(const qimen::ChartData &chart) {
    switch (chart.pan_type) {
    case qimen::PanType::Xin: {
        int filled = 0;
        for (int number = 1; number <= 9; ++number) {
            if (chart[number].has_any_symbol()) {
                ++filled;
            }
        }
        return filled == 0 ? "空白待布 · 淡色为原盘底图"
                           : "已布 " + std::to_string(filled) + " 宫";
    }
    case qimen::PanType::ShanXiang:
        if (chart.shan_xiang) {
            return chart.shan_xiang->mountain_name + " " +
                   std::to_string(chart.shan_xiang->degree) + "° · 黄泉 " +
                   chart.shan_xiang->huang_quan;
        }
        break;
    case qimen::PanType::ChuanRen:
        if (chart.chuan_ren) {
            return "贵人 " + chart.chuan_ren->gui_ren + " · 用神 " +
                   chart.chuan_ren->yong_shen + " · 年命 " +
                   chart.chuan_ren->nian_ming;
        }
        break;
    case qimen::PanType::MingLi:
        if (chart.ming_li) {
            return chart.ming_li->gender + " " + chart.ming_li->name + " · 生肖 " +
                   chart.ming_li->zodiac;
        }
        break;
    default:
        break;
    }
    return {};
}

// 工具列的胶囊按钮（开关态）。
Node make_tool_button(const ViewState &view, const std::string &id,
                      const std::string &label, bool selected, float width) {
    Node button = make_node(id, Kind::overlay);
    button.layout.width = SizeSpec::fixed(Length::px(width));
    button.layout.height = SizeSpec::fixed(Length::px(30.0f));
    button.layout.align_y = Align::center;
    push(button, fx_base(id, 6.0f,
                         selected ? ui::ThemeColor::hover
                                  : ui::ThemeColor::elevated,
                         ui::ThemeColor::surface_edge, 1.0f));
    push(button, fx_hover(view, id, 6.0f, ui::ThemeColor::press));
    push(button, fx_press(view, id, 6.0f));
    button.style.scale_channel = id + ".scale.press";
    Node text = make_text(id + ".label", label,
                          selected ? "ypq.control.on" : "ypq.control");
    text.layout.width = SizeSpec::fill();
    text.style.text_align = Align::center;
    bounded_label(text);
    push(button, std::move(text));
    return button;
}

// 盘面右侧的工具列：盘面工具 / 神将 / 八神·诀。显隐矩阵与 Qt 版一致。
Node make_tool_column(const ViewState &view, const qimen::ChartData &chart) {
    Node tools =
        make_node("tools", view.mini ? Kind::overlay : Kind::column);
    tools.layout.width =
        SizeSpec::fixed(Length::px(view.mini ? 134.0f : 100.0f));
    tools.layout.height = SizeSpec::fill();
    tools.layout.align_y = Align::center;
    gap_px(tools, 5.0f);
    pad(tools, 4.0f, 8.0f, 4.0f, 8.0f);
    if (view.mini) {
        // Mini 只保留长生状态；按钮回右侧居中，盘型名仍留在盘外右上角，
        // 字号比之前略大。外圈六模式与神将 / 八神 / 地八神 / 人八神全部移除。
        Node top = make_node("tools.mini.top", Kind::overlay);
        fill_size(top);
        top.layout.align_x = Align::end;
        top.layout.align_y = Align::start;
        Node pan = make_text("tools.mini.pan",
                             std::string(qimen::pan_type_full_name(chart.pan_type)),
                             "ypq.value.accent");
        single_line(pan);
        pan.style.text_scale = 1.0f;
        push(top, std::move(pan));
        push(tools, std::move(top));

        Node center = make_node("tools.mini.center", Kind::overlay);
        fill_size(center);
        center.layout.align_x = Align::center;
        center.layout.align_y = Align::center;
        push(center, make_tool_button(view, "ctl.tool.life", "长生状态",
                                      view.show_life_stage, 74.0f));
        push(tools, std::move(center));
        return tools;
    }

    const auto section = [&tools](const std::string &id, const char *text) {
        Node label = make_text(id, text, "ypq.section");
        pad(label, 0.0f, 4.0f, 0.0f, 2.0f);
        push(tools, std::move(label));
    };
    const bool chuanren = chart.pan_type == qimen::PanType::ChuanRen;
    const bool shanxiang = chart.pan_type == qimen::PanType::ShanXiang;
    const RingMode ring = view.ring_mode;

    section("tools.section.board", "盘面工具");
    if (!chuanren && !shanxiang) {
        push(tools, make_tool_button(view, "ctl.tool.tianmen", "天门地户",
                                     ring == RingMode::tianmen, 90.0f));
    }
    if (!shanxiang) {
        push(tools, make_tool_button(view, "ctl.tool.life", "长生状态",
                                     view.show_life_stage, 90.0f));
    }
    if (chart.pan_type == qimen::PanType::Xin) {
        push(tools, make_tool_button(view, "ctl.tool.clear", "清除布盘", false,
                                     90.0f));
    }

    section("tools.section.general", "神将");
    Node grid = make_node("tools.general", Kind::grid);
    grid.layout.width = SizeSpec::fixed(Length::px(90.0f));
    grid.layout.height = SizeSpec::hug();
    grid.layout.columns = 2;
    gap_px(grid, 6.0f);
    struct General {
        const char *id;
        const char *label;
        RingMode mode;
    };
    static constexpr std::array<General, 4> generals{{
        {"ctl.tool.general_year", "年", RingMode::general_year},
        {"ctl.tool.general_month", "月", RingMode::general_month},
        {"ctl.tool.general_day", "日", RingMode::general_day},
        {"ctl.tool.general_hour", "时", RingMode::general_hour},
    }};
    for (const General &general : generals) {
        push(grid, make_tool_button(view, general.id, general.label,
                                    ring == general.mode, 42.0f));
    }
    push(tools, std::move(grid));

    section("tools.section.deity", "八神 · 诀");
    if (!chuanren && !shanxiang) {
        push(tools, make_tool_button(view, "ctl.tool.xuannv", "玄女十六诀",
                                     ring == RingMode::xuannv, 90.0f));
    }
    push(tools, make_tool_button(view, "ctl.tool.earth", "地八神",
                                 view.show_earth_deity, 90.0f));
    push(tools, make_tool_button(view, "ctl.tool.human", "人八神",
                                 view.show_human_deity, 90.0f));
    return tools;
}

// 顶部控件：小圆角按钮，只画；点击经 Intent 交给后端。
Node make_chip(const ViewState &view, const std::string &id,
               const std::string &label, float pad_x = 10.0f) {
    Node chip = make_node(id, Kind::column);
    chip.layout.width = SizeSpec::hug();
    chip.layout.height = SizeSpec::fixed(Length::px(28.0f));
    pad(chip, pad_x, 0.0f, pad_x, 0.0f);
    chip.layout.align_x = Align::center;
    chip.layout.align_y = Align::center;
    chip.style.fill = ui::ThemeColor::elevated;
    chip.style.border = ui::ThemeColor::surface_edge;
    chip.style.border_width = 1.0f;
    chip.style.radius = 6.0f;
    chip.style.scale_channel = id + ".scale.press";
    // 悬停底色走 fill_mix + 通道：hug 宽度的节点里放不了 Fill 反馈层，但 ColorMix
    // 的 amount_channel（B-719）可以直接在这一个节点上做淡入。
    chip.style.fill_mix = xun::ColorMix{
        .from = ui::ThemeColor::elevated,
        .to = ui::ThemeColor::hover,
        .amount = hover_of(view, id),
        .amount_channel = id + ".fx.hover",
    };
    Node label_node = make_text(id + ".label", label, "ypq.control");
    bounded_label(label_node);
    push(chip, std::move(label_node));
    return chip;
}

// 时间字段步进器：‹ 值 ›。值本身不可点，id 不带 ctl 前缀。
Node make_stepper(const ViewState &view, const std::string &id,
                  const std::string &value, float value_width) {
    Node group = make_node(id, Kind::row);
    hug_size(group);
    gap_px(group, 2.0f);
    group.layout.align_y = Align::center;
    push(group, make_chip(view, id + ".prev", "‹", 7.0f));

    const std::string field = id.substr(4); // 去掉 "ctl."
    Node holder = make_node("field." + field + ".holder", Kind::column);
    holder.layout.width = SizeSpec::fixed(Length::px(value_width));
    holder.layout.height = SizeSpec::hug();
    holder.layout.align_x = Align::center;
    push(holder, make_text("field." + field + ".value", value, "ypq.control"));
    push(group, std::move(holder));

    push(group, make_chip(view, id + ".next", "›", 7.0f));
    return group;
}

Node make_separator(const std::string &id, const char *text) {
    Node node = make_text(id, text, "ypq.label");
    node.layout.width = SizeSpec::hug();
    return node;
}

// 标题栏的窗口按钮（参考 lyren 的 window_button：hover 底色，关闭用 danger）。
Node make_window_button(const ViewState &view, const std::string &id,
                        const std::string &glyph, bool danger) {
    Node button = make_node(id, Kind::overlay);
    button.layout.width = SizeSpec::fixed(Length::px(44.0f));
    button.layout.height = SizeSpec::fixed(Length::px(28.0f));
    button.layout.align_y = Align::center;
    push(button, fx_hover(view, id, 6.0f,
                          danger ? ui::ThemeColor::danger
                                 : ui::ThemeColor::hover));
    push(button, fx_press(view, id, 6.0f));
    button.style.scale_channel = id + ".scale.press";
    Node text = make_text(id + ".label", glyph, "ypq.window");
    text.layout.width = SizeSpec::fill();
    text.style.text_align = Align::center;
    bounded_label(text);
    if (danger) {
        text.style.text_mix = xun::ColorMix{
            .from = ui::ThemeColor::text,
            .to = ui::ThemeColor::on_accent,
            .amount = hover_of(view, id),
            .amount_channel = id + ".fx.hover",
        };
    }
    push(button, std::move(text));
    return button;
}

// 顶部工具栏（参考 Qt 版的顶栏）：时间选择器 + 此刻 + 自选局 / 盘型参数，
// 右侧是功能按钮。
Node make_toolbar(const ViewState &view, const qimen::ChartData &chart) {
    Node bar = make_node("toolbar", Kind::column);
    fill_width(bar);
    bar.layout.height = SizeSpec::hug();
    bar.style.fill = ui::ThemeColor::surface;

    Node row = make_node("toolbar.row", Kind::row);
    fill_width(row);
    row.layout.height = SizeSpec::hug();
    row.layout.align_y = Align::center;
    pad(row, 20.0f, 10.0f, 20.0f, 10.0f);
    gap_px(row, 6.0f);

    const auto chip = [&row, &view](const std::string &id,
                                    const std::string &label) {
        push(row, make_chip(view, id, label));
    };
    const auto caption = [&row](const std::string &id,
                                const std::string &label) {
        Node node = make_text(id, label, "ypq.value");
        node.layout.width = SizeSpec::hug();
        push(row, std::move(node));
    };
    const auto two = [](int value) {
        return (value < 10 ? "0" : "") + std::to_string(value);
    };

    // 命理盘的出生时间与普通排盘时间分开：顶栏是唯一出生时间入口。
    const bool mingli = view.request.pan_type == qimen::PanType::MingLi;
    const qimen::CivilTime &time =
        mingli && view.request.mingli_time ? *view.request.mingli_time
                                            : view.request.time;
    // 时间字段：下拉（值 + ▾），点开选项面板（ctl.field.<field>.pick）。
    const auto time_field = [&row, &view](const std::string &id,
                                          const std::string &value) {
        const std::string field = id.substr(10); // 去掉 "ctl.field."
        Node node = make_chip(view, id + ".pick", value + " ▾", 6.0f);
        if (view.time_picker == field) {
            node.style.border = ui::ThemeColor::accent;
            node.style.border_width = 1.5f;
        }
        push(row, std::move(node));
    };
    time_field("ctl.field.year", std::to_string(time.year));
    push(row, make_separator("toolbar.sep.year", "-"));
    time_field("ctl.field.month", two(time.month));
    push(row, make_separator("toolbar.sep.month", "-"));
    time_field("ctl.field.day", two(time.day));
    push(row, make_separator("toolbar.sep.day", " "));
    time_field("ctl.field.hour", two(time.hour));
    push(row, make_separator("toolbar.sep.hour", ":"));
    time_field("ctl.field.minute", two(time.minute));
    chip("ctl.time.now", "此刻");

    switch (view.compact() ? qimen::PanType::Xin : chart.pan_type) {
    case qimen::PanType::Shi:
    case qimen::PanType::Ke: {
        const int index = palette::custom_ju_index(view.request);
        chip("ctl.ju.prev", "‹");
        caption("toolbar.ju.label",
                "自选局 " +
                    std::string(qimen::names::kCustomJuOptions[static_cast<
                        std::size_t>(index)]));
        chip("ctl.ju.next", "›");
        break;
    }
    case qimen::PanType::ShanXiang:
        chip("ctl.degree.prev", "‹");
        caption("toolbar.degree.label",
                "向度 " +
                    std::to_string(chart.shan_xiang
                                       ? chart.shan_xiang->degree
                                       : view.request.degree) +
                    "°");
        chip("ctl.degree.next", "›");
        chip("ctl.year.prev", "‹");
        caption("toolbar.year.label",
                "年份 " +
                    std::to_string(chart.shan_xiang
                                       ? chart.shan_xiang->year
                                       : view.request.shanxiang_year));
        chip("ctl.year.next", "›");
        break;
    case qimen::PanType::ChuanRen:
        break;
    case qimen::PanType::MingLi: {
        chip("ctl.gender", view.request.gender);
        // 姓名：点击进入编辑（Enter 提交、Esc 取消）。
        const bool name_editing = view.text_focus == "name";
        Node name = make_chip(view, "ctl.name",
                              name_editing
                                  ? view.text_buffer + "▏"
                                  : ("姓名 " + view.request.name.value_or("未命名")));
        if (name_editing) {
            name.style.border = ui::ThemeColor::accent;
            name.style.border_width = 1.5f;
        }
        push(row, std::move(name));
        break;
    }
    default:
        break;
    }

    Node spacer = make_node("toolbar.spacer", Kind::column);
    fill_width(spacer);
    spacer.layout.height = SizeSpec::hug();
    push(row, std::move(spacer));

    // 四个功能按钮统一为 ui chip（libliui B-728/B-732），外观一致。
    const auto ui_chip = [&](const std::string &id, std::string label) {
        Node node = make_node(id, Kind::ui);
        node.ui = "chip";
        node.text = std::move(label);
        node.layout.width = SizeSpec::hug();
        node.layout.height = SizeSpec::fixed(Length::px(28.0f));
        node.style.scale_channel = id + ".scale.press";
        return node;
    };
    // Mini 只留存盘 / 历史；主题、导出、设置让位给右侧三大金刚。
    if (!view.mini) {
        push(row, ui_chip("ctl.theme", view.dark ? "主题 深色" : "主题 浅色"));
    }
    const bool history_busy =
        view.history_activity != HistoryActivity::idle;
    push(row, ui_chip("ctl.action.save",
                      view.history_activity == HistoryActivity::saving
                          ? "存盘中"
                          : "存盘"));
    if (!view.mini) {
        push(row, ui_chip("ctl.action.export", "导出"));
    }
    push(row, ui_chip("ctl.action.history",
                      history_busy ? "历史…" : "历史"));
    if (!view.mini) {
        push(row, ui_chip("ctl.action.settings", "设置"));
    }
    // Mini / 完整：切换左右栏可见性（双击中宫也可以）。紧凑布局是减法：
    // 非 Mini 时只在非紧凑宽屏显示；Mini 时宽度 >= 1180 仍给一个「完整」出口
    //（Mini 680 下隐藏，靠双击中宫退出）。
    if ((view.mini && view.viewport_width >= 1180.0f) ||
        (!view.mini && !view.compact())) {
        push(row, ui_chip("ctl.mini", view.mini ? "完整" : "Mini"));
    }

    if (view.csd) {
        // 三大金刚并在这一栏的最右边，用一条短竖线隔开。
        Node divider = make_leaf("toolbar.win.divider", "ypq.hairline");
        divider.layout.width = SizeSpec::fixed(Length::px(1.0f));
        divider.layout.height = SizeSpec::fixed(Length::px(18.0f));
        Node holder = make_node("toolbar.win.divider.holder", Kind::column);
        holder.layout.width = SizeSpec::hug();
        holder.layout.height = SizeSpec::hug();
        holder.layout.align_y = Align::center;
        pad(holder, 6.0f, 0.0f, 6.0f, 0.0f);
        push(holder, std::move(divider));
        push(row, std::move(holder));
        push(row, make_window_button(view, "win.min", "─", false));
        push(row, make_window_button(view, "win.max",
                                     view.maximized ? "❐" : "□", false));
        push(row, make_window_button(view, "win.close", "✕", true));
    }

    push(bar, std::move(row));
    push(bar, make_rule("toolbar.rule", true));
    return bar;
}


Node make_center_header(const ViewState &view, const qimen::ChartData &chart) {
    Node header = make_node("center.header", Kind::row);
    fill_width(header);
    header.layout.height = SizeSpec::hug();
    header.layout.align_y = Align::center;
    gap_px(header, 12.0f);
    pad(header, 2.0f, 0.0f, 2.0f, 10.0f);
    push(header, make_text("center.header.pan",
                           std::string(qimen::pan_type_full_name(chart.pan_type)),
                           "ypq.value.accent"));
    Node summary =
        make_text("center.header.summary", pan_summary(chart),
                  "ypq.label");
    fill_width(summary);
    single_line(summary);
    push(header, std::move(summary));
    return header;
}

// 九宫网格（盘面主体）。交叉淡化时旧盘也用它建一份带前缀的副本。
Node make_board_grid(const ViewState &view, const qimen::ChartData &chart) {
    Node grid = make_node("board.grid", Kind::grid);
    if (view.mini) {
        // Mini 只保留盘面与顶栏：按可用高度取正方形，避免被宽窗口压扁；
        // 左右留白由 board overlay 居中。
        grid.layout.width = SizeSpec::hug();
        grid.layout.height = SizeSpec::fill();
        grid.layout.aspect = 1.0f;
        grid.layout.align_x = Align::center;
    } else {
        fill_size(grid);
    }
    grid.layout.columns = 3;
    gap_px(grid, palette::kBoardGap);
    // 盘外带：内层暗干带；有外圈（天门地户 / 穿壬十二位）时再加一层外圈带。
    // 普通紧凑布局没有盘外带；Mini 保留暗干带（马星也画在这层）但不要外圈。
    const bool has_ring =
        !view.mini &&
        (chart.chuan_ren.has_value() || view.ring_mode != RingMode::none);
    const float inner_band =
        palette::board_has_wide_hidden(chart)
            ? (view.mini ? palette::kBoardBandMiniWide
                         : palette::kBoardBandWide)
            : palette::kBoardBand;
    const float band =
        view.mini ? inner_band
        : view.compact() ? 0.0f
                         : (has_ring
                                ? std::max(inner_band, palette::kBoardRingBand)
                                : inner_band);
    pad(grid, band, band, band, band);
    // 九宫框线统一黑色；宫格底色统一用 elevated（浅色主题纯白）。
    grid.style.fill = ui::ThemeColor::text;
    for (const int number : palette::palace_grid) {
        push(grid, make_palace(view, chart, number));
    }
    return grid;
}

// 给一棵子树的节点 id 统一加前缀（旧盘副本用，避免与当前盘重复）。
void prefix_node_ids(Node &node, const std::string &prefix) {
    node.id = prefix + node.id;
    for (Node &child : node.children) {
        prefix_node_ids(child, prefix);
    }
}

void mark_hit_transparent(Node &node) {
    node.hit_transparent = true;
    for (Node &child : node.children) {
        mark_hit_transparent(child);
    }
}

Node make_center(const ViewState &view, const qimen::ChartData &chart) {
    Node center = make_node("center", Kind::column);
    fill_size(center);
    const float pad_y = view.mini
                            ? 4.0f
                            : (view.sheet_inset > 0.0f ? kCenterPadY - 4.0f
                                                       : kCenterPadY);
    const float pad_x = view.mini ? 6.0f : kCenterPadX;
    pad(center, pad_x, pad_y, pad_x, pad_y);
    if (!view.mini) {
        push(center, make_center_header(view, chart));
    }

    // overlay：九宫 grid 与盘外标记（暗干、驿马）共享同一块区域，
    // 标记由 custom leaf 画在 grid 之上。
    Node board = make_node("board", Kind::overlay);
    fill_size(board);
    // overlay 的 align_x 对所有子层生效；Mini 保持既有正方形 grid，
    // 完整模式额外套一层正方形面：高度吃满，宽度由 aspect 锁成同高。
    board.layout.align_x = Align::center;
    Node square = make_node("board.square", Kind::overlay);
    Node *board_surface = &board;
    if (!view.mini) {
        square.layout.width = SizeSpec::hug();
        square.layout.height = SizeSpec::fill();
        square.layout.aspect = 1.0f;
        board_surface = &square;
    }
    push(*board_surface, make_board_grid(view, chart));

    if (!view.compact() || view.mini) {
        Node marks = make_leaf("board.marks", "ypq.board.marks");
        if (view.mini) {
            // 与正方形 grid 同步：height fill + aspect 1，父 board 负责居中。
            marks.layout.width = SizeSpec::hug();
            marks.layout.height = SizeSpec::fill();
            marks.layout.aspect = 1.0f;
        } else {
            fill_size(marks);
        }
        // 盘外暗干 / 驿马是绘制层，不参与命中；点击应落到宫内符号或宫位。
        marks.hit_transparent = true;
        push(*board_surface, std::move(marks));
    }
    {
        Node frame = make_leaf("board.grid.frame", "ypq.board.frame");
        if (view.mini) {
            frame.layout.width = SizeSpec::hug();
            frame.layout.height = SizeSpec::fill();
            frame.layout.aspect = 1.0f;
        } else {
            fill_size(frame);
        }
        frame.hit_transparent = true;
        push(*board_surface, std::move(frame));
    }

    // 盘面淡入遮罩：盘型 / 时间 / 局数变化后从 1 淡到 0。
    Node fade = make_leaf("board.fade", "ypq.board.fade");
    fill_size(fade);
    fade.style.opacity = 1.0f - std::clamp(view.board_fade, 0.0f, 1.0f);
    fade.style.opacity_channel = "board.fade";
    fade.hit_transparent = true;
    push(*board_surface, std::move(fade));

    // 盘型切换交叉淡化：旧盘画在最上层，透明度从 1 降到 0（通道 board.crossfade）。
    if (view.previous_display.has_value() && view.crossfade > 0.0f) {
        Node old_grid = make_board_grid(view, *view.previous_display);
        prefix_node_ids(old_grid, "board.prev.");
        mark_hit_transparent(old_grid);
        Node wrap = make_node("board.prev.wrap", Kind::overlay);
        fill_size(wrap);
        wrap.style.opacity = view.crossfade;
        wrap.style.opacity_channel = "board.crossfade";
        wrap.hit_transparent = true;
        push(wrap, std::move(old_grid));
        push(*board_surface, std::move(wrap));
    }
    if (!view.mini) {
        push(board, std::move(square));
    }

    Node body = make_node("center.body", Kind::row);
    fill_size(body);
    gap_px(body, 8.0f);
    push(body, std::move(board));
    // 工具列：紧凑布局通常隐藏；Mini 按契约始终保留（show_tools），
    // 即使窗口缩到 1024 宽也不能丢掉八神 / 九星 / 显示开关。
    if (!view.compact() || view.mini) {
        push(body, make_tool_column(view, chart));
    }
    push(center, std::move(body));
    return center;
}

// ---- 右栏：信息显示 + 功能区 ---------------------------------------------

// 卡片：淡灰的安静容器（lyren 的 fill：text @4.5%），高度由内容决定。
Node make_card(const std::string &id, std::vector<Node> content) {
    Node card = make_node(id, Kind::column);
    fill_width(card);
    card.layout.height = SizeSpec::hug();
    pad(card, 16.0f, 14.0f, 16.0f, 14.0f);
    gap_px(card, 8.0f);
    card.style.fill = ui::ThemeColor::fill;
    card.style.radius = 8.0f;
    for (Node &node : content) {
        push(card, std::move(node));
    }
    return card;
}

// 选中宫的详情。未选中时只给一句提示。
// ── 命理右栏格式化面板（MingLiPanel）：语义运行 → 主题色 / TextRole / 交互 ──
ui::ThemeColor mingli_panel_tone(qimen::analysis::MingLiTone tone,
                                 bool selected) {
    using Tone = qimen::analysis::MingLiTone;
    switch (tone) {
        case Tone::muted:
            return selected ? ui::ThemeColor::accent
                            : ui::ThemeColor::text_dim;
        case Tone::accent:
            return ui::ThemeColor::accent;
        case Tone::gold:
            return selected ? ui::ThemeColor::accent : ui::ThemeColor::metal;
        case Tone::wood:
            return ui::ThemeColor::wood;
        case Tone::fire:
            return ui::ThemeColor::fire;
        case Tone::earth:
            return ui::ThemeColor::earth;
        case Tone::metal:
            return ui::ThemeColor::metal;
        case Tone::water:
            return ui::ThemeColor::water;
        case Tone::good:
            return ui::ThemeColor::wood;
        case Tone::bad:
            return ui::ThemeColor::danger;
        case Tone::normal:
        default:
            return selected ? ui::ThemeColor::accent : ui::ThemeColor::text;
    }
}

ui::TextRole mingli_panel_role(qimen::analysis::MingLiTextSize size) {
    using Size = qimen::analysis::MingLiTextSize;
    switch (size) {
        case Size::large:
            return ui::TextRole::heading;
        case Size::small:
            return ui::TextRole::caption;
        case Size::tiny:
            return ui::TextRole::micro;
        case Size::body:
        default:
            // 侧栏窄：正文用 label（13px），四字神煞才放得进主表列宽。
            return ui::TextRole::label;
    }
}

int mingli_panel_kind_index(qimen::analysis::MingLiPanelTableKind kind) {
    using Kind = qimen::analysis::MingLiPanelTableKind;
    switch (kind) {
        case Kind::main:
            return 0;
        case Kind::dayun:
            return 1;
        case Kind::month:
            return 2;
        case Kind::day:
            return 3;
        case Kind::hour:
            return 4;
    }
    return 0;
}

std::string mingli_panel_cell_target(
    const qimen::analysis::MingLiLink &link) {
    using Kind = qimen::analysis::MingLiLinkKind;
    switch (link.kind) {
        case Kind::dayun:
            return "ctl.mingli.drill.pick.dayun." + link.value;
        case Kind::year:
            return "ctl.mingli.drill.pick.year." + link.value;
        case Kind::month:
            return "ctl.mingli.drill.pick.month." + link.value;
        case Kind::day:
            return "ctl.mingli.drill.pick.day." + link.value;
        case Kind::hour:
            return "ctl.mingli.drill.pick.hour." + link.value;
        case Kind::term:
            break;
    }
    return {};
}

Node mingli_panel_text(
    const std::string &id,
    const std::vector<qimen::analysis::MingLiPanelRun> &runs,
    qimen::analysis::MingLiTextSize base_size, bool selected, bool wrap) {
    Node node = make_node(id, Kind::text);
    node.style.text_role = mingli_panel_role(base_size);
    node.style.text_color = ui::ThemeColor::text;
    if (wrap) {
        fill_width(node);
    }
    // 字重没有单独通道：bold 用 tone / selected 的颜色表达（libliui 无粗体字重）。
    for (const qimen::analysis::MingLiPanelRun &run : runs) {
        if (run.text.empty()) {
            continue;
        }
        node.spans.push_back(xun::TextSpan{
            .text = run.text,
            .text_color = mingli_panel_tone(run.tone, selected),
            .text_role = mingli_panel_role(run.size)});
    }
    return node;
}

// 命理页五张表：主表（≤6 列）按等宽网格铺满；密集表（>6 列）固定单元格
// 宽度并在横向滚动里（滚轮在表上走 mingli_panel_scroll）。
// 交互 id：主表 十神 / 纳音 / 神煞 与大运 / 流年 / 流月 / 流日 / 流时 沿用既有
// ctl.mingli.* 选择语义；其它术语链接用 ctl.mingli.panel.term.<t>.<r>.<c>.<b>.<k>。
void push_mingli_panel(const ViewState &view, std::vector<Node> &content) {
    const qimen::analysis::MingLiPanel *panel =
        view.mingli_panel ? &*view.mingli_panel : nullptr;
    if (panel == nullptr || panel->tables.empty()) {
        content.push_back(make_text("mingli.panel.empty",
                                    "（后端未给出命理面板）", "ypq.label"));
        return;
    }
    std::set<std::string> used_targets;
    bool notes_shown = false;
    for (std::size_t ti = 0; ti < panel->tables.size(); ++ti) {
        const qimen::analysis::MingLiPanelTable &table =
            panel->tables[ti];
        const std::string tid =
            "mingli.panel.table." + std::to_string(ti);
        if (!table.caption.empty()) {
            content.push_back(
                make_text(tid + ".caption", table.caption, "ypq.label"));
        }
        const int columns = std::max(1, table.columns);
        const bool dense = columns > 6;
        Node grid = make_node(tid, Kind::grid);
        grid.layout.columns = columns;
        // Excel 式连续网格：1px 网格底色从单元格之间的缝露出，单元格本身铺
        // 卡片底色，不再每格单独描边；外沿再补一圈同色边框。
        gap_px(grid, 1.0f);
        grid.layout.height = SizeSpec::hug();
        grid.style.fill = ui::ThemeColor::line;
        grid.style.border = ui::ThemeColor::line;
        grid.style.border_width = 1.0f;
        if (dense) {
            grid.layout.width = SizeSpec::hug();
        } else {
            fill_width(grid);
        }
        for (std::size_t r = 0; r < table.rows.size(); ++r) {
            const std::vector<qimen::analysis::MingLiPanelCell> &row =
                table.rows[r];
            std::string row_label;
            if (table.label_column && !row.empty() &&
                !row[0].blocks.empty()) {
                for (const auto &label_block : row[0].blocks) {
                    for (const auto &run : label_block.runs) {
                        row_label += run.text;
                    }
                }
            }
            for (int c = 0; c < columns; ++c) {
                const qimen::analysis::MingLiPanelCell *cell =
                    c < static_cast<int>(row.size())
                        ? &row[static_cast<std::size_t>(c)]
                        : nullptr;
                const std::string cid = tid + ".cell." +
                                        std::to_string(r) + "." +
                                        std::to_string(c);
                Node cell_node = make_node(cid, Kind::column);
                cell_node.layout.height = SizeSpec::hug();
                gap_px(cell_node, 2.0f);
                if (dense) {
                    cell_node.layout.width =
                        SizeSpec::fixed(Length::px(36.0f));
                } else {
                    fill_width(cell_node);
                }
                // 单元格铺卡片底色，给文字留出内边距；框线由上方 grid 的
                // 底色在 1px 缝隙里露出，行列线因此连续而不是一格一框。
                cell_node.style.fill = ui::ThemeColor::fill;
                const float pad_x = dense ? 2.0f : 4.0f;
                pad(cell_node, pad_x, 2.0f, pad_x, 2.0f);
                if (cell == nullptr) {
                    push(grid, std::move(cell_node));
                    continue;
                }
                const bool selected = cell->selected;
                std::string cell_target;
                if (cell->link) {
                    cell_target =
                        mingli_panel_cell_target(*cell->link);
                    if (!cell_target.empty() &&
                        !used_targets.insert(cell_target).second) {
                        // 同一目标在表里出现多次（如小运的年龄行）只留第一个可点。
                        cell_target.clear();
                    }
                }
                std::size_t block_index = 0;
                for (const qimen::analysis::MingLiPanelBlock &block :
                     cell->blocks) {
                    const std::string bid =
                        cid + ".b" + std::to_string(block_index);
                    if (!cell_target.empty()) {
                        std::string id = cell_target;
                        if (block_index == 1) {
                            id += ".value";
                        } else if (block_index == 2) {
                            id += ".label";
                        } else if (block_index > 2) {
                            id = bid; // 不该出现；避免重复 id
                        }
                        push(cell_node,
                             mingli_panel_text(id, block.runs,
                                               table.base_size, selected,
                                               true));
                        ++block_index;
                        continue;
                    }
                    std::size_t linked = 0;
                    std::size_t linked_at = 0;
                    for (std::size_t k = 0; k < block.runs.size(); ++k) {
                        if (block.runs[k].link) {
                            ++linked;
                            linked_at = k;
                        }
                    }
                    if (linked == 0) {
                        push(cell_node,
                             mingli_panel_text(bid, block.runs,
                                               table.base_size, selected,
                                               true));
                    } else if (linked == 1) {
                        const qimen::analysis::MingLiPanelRun &run =
                            block.runs[linked_at];
                        std::string id;
                        if (table.kind ==
                                qimen::analysis::MingLiPanelTableKind::main &&
                            c >= 1) {
                            if (row_label == "十神") {
                                id = "ctl.mingli.shi_shen." +
                                     std::to_string(c - 1);
                            } else if (row_label == "纳音") {
                                id = "ctl.mingli.na_yin." +
                                     std::to_string(c - 1);
                            } else if (row_label == "神煞") {
                                id = "ctl.mingli.shensha." +
                                     std::to_string(c - 1) + "." +
                                     std::to_string(block_index);
                            }
                        }
                        if (id.empty()) {
                            id = "ctl.mingli.panel.term." +
                                 std::to_string(ti) + "." +
                                 std::to_string(r) + "." +
                                 std::to_string(c) + "." +
                                 std::to_string(block_index) + "." +
                                 std::to_string(linked_at);
                        }
                        (void)run;
                        push(cell_node,
                             mingli_panel_text(id, block.runs,
                                               table.base_size, selected,
                                               true));
                    } else {
                        Node row_node =
                            make_node(bid + ".runs", Kind::row);
                        row_node.layout.height = SizeSpec::hug();
                        gap_px(row_node, 0.0f);
                        for (std::size_t k = 0; k < block.runs.size(); ++k) {
                            const qimen::analysis::MingLiPanelRun &run =
                                block.runs[k];
                            std::string id;
                            if (run.link) {
                                id = "ctl.mingli.panel.term." +
                                     std::to_string(ti) + "." +
                                     std::to_string(r) + "." +
                                     std::to_string(c) + "." +
                                     std::to_string(block_index) + "." +
                                     std::to_string(k);
                            } else {
                                id = bid + ".r" + std::to_string(k);
                            }
                            std::vector<qimen::analysis::MingLiPanelRun> one{
                                run};
                            push(row_node,
                                 mingli_panel_text(id, one, table.base_size,
                                                   selected, false));
                        }
                        push(cell_node, std::move(row_node));
                    }
                    ++block_index;
                }
                push(grid, std::move(cell_node));
            }
        }
        if (dense) {
            const int kind_index = mingli_panel_kind_index(table.kind);
            Node scroller = make_node(
                "mingli.panel.scroll." + std::to_string(kind_index),
                Kind::scroll);
            fill_width(scroller);
            scroller.layout.height = SizeSpec::hug();
            scroller.layout.scroll_axis = xun::ScrollAxis::horizontal;
            scroller.layout.scroll_x =
                view.mingli_panel_scroll[static_cast<std::size_t>(
                    kind_index)];
            gap_px(scroller, 0.0f);
            push(scroller, std::move(grid));
            content.push_back(std::move(scroller));
        } else {
            content.push_back(std::move(grid));
        }
        if (ti == 0 && !notes_shown) {
            notes_shown = true;
            for (std::size_t n = 0; n < panel->notes.size(); ++n) {
                if (panel->notes[n].empty()) {
                    continue;
                }
                Node note = make_text(
                    "mingli.panel.note." + std::to_string(n),
                    panel->notes[n], "ypq.label");
                fill_width(note);
                content.push_back(std::move(note));
            }
        }
    }
}

Node make_detail_card(const ViewState &view, const qimen::ChartData &chart) {
    const std::string id = "side.detail";
    std::vector<Node> content;
    content.push_back(make_text(id + ".title", "宫位详情", "ypq.section"));
    if (view.selected_palace == 0) {
        content.push_back(
            make_text(id + ".hint", "点选宫位查看详情", "ypq.label"));
    } else {
        // 心盘未布的宫：详情回退到原盘底图。
        const qimen::PalaceData &live = chart[view.selected_palace];
        const qimen::PalaceData &palace =
            !live.has_any_symbol() && chart.background_palaces
                ? (*chart.background_palaces)[static_cast<std::size_t>(
                      view.selected_palace - 1)]
                : live;
        Node title = make_text(id + ".name",
                               palace.display_name() + " · " +
                                   std::string(palace.element()),
                               "ypq.pillar.char");
        content.push_back(std::move(title));
        content.push_back(
            info_row(id + ".deity", "八神",
                     std::string(qimen::names::deity_full_name(
                         palace.deity.value_or("")))));
        content.push_back(
            info_row(id + ".star", "九星",
                     std::string(qimen::names::star_full_name(
                         palace.star.value_or("")))));
        content.push_back(
            info_row(id + ".gate", "八门",
                     std::string(qimen::names::gate_full_name(
                         palace.gate.value_or("")))));
        content.push_back(info_row(id + ".heaven", "天盘",
                                   palace.heaven_stem.value_or("—")));
        content.push_back(info_row(id + ".earth", "地盘",
                                   palace.earth_stem.value_or("—")));
        content.push_back(info_row(id + ".hidden", "暗干",
                                   palace.hidden_stem.value_or("—")));
        if (palace.heaven_stem && palace.earth_stem) {
            const std::string key =
                std::string(qimen::utf8::first(*palace.heaven_stem)) +
                std::string(qimen::utf8::first(*palace.earth_stem));
            if (qimen::content::ge_ju81().find(key) !=
                qimen::content::ge_ju81().end()) {
                content.push_back(info_row(id + ".geju", "格局", key));
            }
        }

        std::string marks;
        const auto add_mark = [&marks](std::string_view text) {
            if (text.empty()) {
                return;
            }
            if (!marks.empty()) {
                marks += " · ";
            }
            marks += text;
        };
        add_mark(qimen::wuxing::si_hai_display_name(palace.heaven_state));
        add_mark(qimen::wuxing::si_hai_display_name(palace.heaven_state2));
        add_mark(qimen::wuxing::si_hai_display_name(palace.earth_state));
        add_mark(qimen::wuxing::si_hai_display_name(palace.earth_state2));
        if (palace.is_gate_po()) {
            add_mark("门迫");
        }
        if (palace.is_kong) {
            add_mark("空亡");
        }
        if (palace.is_ma) {
            add_mark("驿马");
        }
        if (!marks.empty()) {
            content.push_back(
                info_row(id + ".marks", "标记", marks, "ypq.value.accent"));
        }
    }
    // 宫位详解入口：点开显示该宫的完整释义。
    Node actions = make_node("detail.actions.row", Kind::row);
    hug_size(actions);
    push(actions, make_chip(view, "ctl.detail.gong", "宫位详解"));
    if (view.selected_palace != 0) {
        const qimen::PalaceData &live = chart[view.selected_palace];
        const qimen::PalaceData &palace =
            !live.has_any_symbol() && chart.background_palaces
                ? (*chart.background_palaces)[static_cast<std::size_t>(
                      view.selected_palace - 1)]
                : live;
        if (palace.heaven_stem && palace.earth_stem) {
            const std::string key =
                std::string(qimen::utf8::first(*palace.heaven_stem)) +
                std::string(qimen::utf8::first(*palace.earth_stem));
            if (qimen::content::ge_ju81().find(key) !=
                qimen::content::ge_ju81().end()) {
                push(actions, make_chip(view, "ctl.detail.geju", "格局详解"));
            }
        }
    }
    content.push_back(std::move(actions));
    return make_card(id, std::move(content));
}

// 图例：五行文字色与四害标记。
Node make_legend_card() {
    const std::string id = "side.legend";
    std::vector<Node> content;
    content.push_back(make_text(id + ".title", "图例", "ypq.section"));

    Node row = make_node(id + ".sihai", Kind::grid);
    fill_width(row);
    row.layout.height = SizeSpec::hug();
    row.layout.columns = 3;
    gap_px(row, 8.0f);
    struct Entry {
        const char *name;
        const char *custom;
    };
    static constexpr std::array<Entry, 6> entries{{
        {"击刑", "sihai.xing"},
        {"入墓", "sihai.mu"},
        {"刑+墓", "sihai.xingmu"},
        {"门迫", "sihai.po"},
        {"空亡", "sihai.kong"},
        {"驿马", "sihai.ma"},
    }};
    for (std::size_t index = 0; index < entries.size(); ++index) {
        Node label = make_text(id + ".sihai." + std::to_string(index),
                               entries[index].name, "ypq.value");
        label.style.custom_text_color = entries[index].custom;
        push(row, std::move(label));
    }
    content.push_back(std::move(row));

    Node note = make_text(
        id + ".note",
        "盘面以四害着色；人八神固定水色、地八神固定土色、玄女与四维字固定金色。"
        "五行色只用于上方信息条与四柱。",
        "ypq.label");
    fill_width(note);
    content.push_back(std::move(note));
    return make_card(id, std::move(content));
}

// 盘型专属信息：山向 / 穿壬 / 命理 / 心盘。
Node make_pan_card(const ViewState &view, const qimen::ChartData &chart) {
    const std::string id = "side.pan";
    std::vector<Node> content;
    switch (chart.pan_type) {
    case qimen::PanType::ShanXiang:
        if (chart.shan_xiang) {
            content.push_back(make_text(id + ".title", "山向", "ypq.section"));
            content.push_back(info_row(id + ".degree", "向度",
                                       std::to_string(chart.shan_xiang->degree) +
                                           "°"));
            content.push_back(info_row(id + ".year", "年份",
                                       std::to_string(chart.shan_xiang->year)));
            content.push_back(
                info_row(id + ".mountain", "山名", chart.shan_xiang->mountain_name));
            content.push_back(
                info_row(id + ".huangquan", "黄泉", chart.shan_xiang->huang_quan));
        }
        break;
    case qimen::PanType::ChuanRen:
        if (chart.chuan_ren) {
            content.push_back(make_text(id + ".title", "穿壬", "ypq.section"));
            content.push_back(
                info_row(id + ".guiren", "贵人", chart.chuan_ren->gui_ren));
            content.push_back(
                info_row(id + ".yongshen", "用神", chart.chuan_ren->yong_shen));
            content.push_back(
                info_row(id + ".nianming", "年命", chart.chuan_ren->nian_ming));
            std::string san_chuan;
            for (std::size_t index = 1; index <= 4; ++index) {
                if (index > 1) {
                    san_chuan += "  ";
                }
                san_chuan += chart.chuan_ren->san_chuan_stems[index] +
                             chart.chuan_ren->san_chuan_branches[index];
            }
            content.push_back(info_row(id + ".sanchuan", "三传", san_chuan));

            // 外圈十二位：支 / 干 / 天将 / 建除。
            content.push_back(
                make_text(id + ".ring.title", "外圈十二位", "ypq.section"));
            Node ring = make_node(id + ".ring", Kind::grid);
            fill_width(ring);
            ring.layout.height = SizeSpec::hug();
            ring.layout.columns = 2;
            gap_px(ring, 4.0f);
            for (std::size_t at = 0; at < 12; ++at) {
                Node item = make_text(
                    id + ".ring." + std::to_string(at),
                    chart.chuan_ren->ring_branches[at] +
                        chart.chuan_ren->ring_stems[at] + " " +
                        chart.chuan_ren->ring_generals[at] + " " +
                        chart.chuan_ren->ring_duty[at],
                    "ypq.value");
                single_line(item);
                push(ring, std::move(item));
            }
            content.push_back(std::move(ring));
        }
        break;
    case qimen::PanType::MingLi:
        if (chart.ming_li) {
            const qimen::MingLiData &ming = *chart.ming_li;
            content.push_back(make_text(id + ".title", "命理", "ypq.section"));
            content.push_back(info_row(id + ".name", "姓名", ming.name));
            content.push_back(info_row(id + ".gender", "性别", ming.gender));
            content.push_back(info_row(id + ".zodiac", "生肖", ming.zodiac));

            // 出生时间只走主界面顶栏；右栏不再重复步进器，流年/流月等由下方表格点选。
            push_mingli_panel(view, content);
        }
        break;
    case qimen::PanType::Xin:
        content.push_back(make_text(id + ".title", "心盘", "ypq.section"));
        content.push_back(make_text(id + ".note",
                                    "点选宫位布盘；未布的宫显示原盘底图。",
                                    "ypq.label"));
        break;
    default:
        // 时盘 / 刻盘的外圈文字只在盘面外圈随开关显示，不在右栏重复。
        break;
    }
    if (content.empty()) {
        return make_node(id, Kind::column);
    }
    return make_card(id, std::move(content));
}

Node make_xinpan_popup(const ViewState &view, const qimen::ChartData &chart);
Node make_jinkou_card(const ViewState &view, const qimen::ChartData &chart);
Node make_subchart_card(const ViewState &view, const qimen::ChartData &chart);
Node make_rotation_card(const ViewState &view);
Node make_chuanren_card(const ViewState &view);
// 右栏页签定义：盘型决定可见页签与默认页（顺序同 Qt：命理 / 移星换斗 / 详情）。
struct SideTab {
    const char *key;
    const char *label;
};

std::vector<SideTab> side_tabs_for(qimen::PanType pan) {
    const bool sx = pan == qimen::PanType::ShanXiang;
    const bool ml = pan == qimen::PanType::MingLi;
    const bool yixing = pan == qimen::PanType::Shi ||
                        pan == qimen::PanType::Ke ||
                        pan == qimen::PanType::Xin || ml;
    const bool jinkou = pan == qimen::PanType::Shi ||
                        pan == qimen::PanType::Xin;
    std::vector<SideTab> tabs;
    if (ml) {
        tabs.push_back({"mingli", "命理"});
        tabs.push_back({"rotation", "移星换斗"});
        tabs.push_back({"detail", "详情"});
    } else {
        tabs.push_back({"detail", "详情"});
        if (sx) {
            tabs.push_back({"sub", "向角度选局"});
        } else if (yixing) {
            tabs.push_back({"rotation", "移星换斗"});
        }
        if (jinkou) {
            tabs.push_back({"jinkou", "金口诀"});
        }
    }
    return tabs;
}

std::string default_side_tab(qimen::PanType pan) {
    if (pan == qimen::PanType::MingLi) {
        return "mingli";
    }
    if (pan == qimen::PanType::ShanXiang) {
        return "sub";
    }
    return "detail";
}

// 右栏卡片：标题行改成「▼/▶ + 标题」的折叠头（折叠后只留标题行）。
void push_side_card(Node &scroller, const ViewState &view, Node card) {
    if (card.children.empty()) {
        return;
    }
    const std::string id = card.id;
    const std::string title_id = id + ".title";
    const bool collapsed =
        std::find(view.side_collapsed.begin(), view.side_collapsed.end(), id) !=
        view.side_collapsed.end();
    for (std::size_t at = 0; at < card.children.size(); ++at) {
        if (card.children[at].id != title_id) {
            continue;
        }
        Node title = std::move(card.children[at]);
        Node head = make_node(id + ".head", Kind::row);
        fill_width(head);
        head.layout.height = SizeSpec::hug();
        head.layout.align_y = Align::center;
        gap_px(head, 6.0f);
        push(head, make_chip(view, "ctl.side.collapse." + id,
                             collapsed ? "▶" : "▼", 4.0f));
        push(head, std::move(title));
        card.children[at] = std::move(head);
        if (collapsed) {
            card.children.resize(at + 1);
        }
        break;
    }
    push(scroller, std::move(card));
}

Node make_side(const ViewState &view, const qimen::ChartData &chart) {
    Node side = make_node("side", Kind::column);
    side.layout.width = SizeSpec::fixed(Length::px(side_width(view)));
    side.layout.height = SizeSpec::fill();
    pad(side, 20.0f, 18.0f, 24.0f, 18.0f);
    gap_px(side, 12.0f);
    push(side, make_text("side.title", "盘面信息", "ypq.section"));

    const std::vector<SideTab> tabs = side_tabs_for(chart.pan_type);
    std::string active = default_side_tab(chart.pan_type);
    for (const SideTab &tab : tabs) {
        if (view.side_tab == tab.key) {
            active = tab.key;
            break;
        }
    }
    Node tab_row = make_node("side.tabs", Kind::row);
    fill_width(tab_row);
    tab_row.layout.height = SizeSpec::hug();
    tab_row.layout.align_y = Align::center;
    gap_px(tab_row, 6.0f);
    for (const SideTab &tab : tabs) {
        Node chip = make_chip(view, std::string("ctl.side.tab.") + tab.key,
                              tab.label, 8.0f);
        if (active == tab.key) {
            chip.style.border = ui::ThemeColor::accent;
            chip.style.border_width = 1.5f;
        }
        push(tab_row, std::move(chip));
    }
    push(side, std::move(tab_row));

    Node scroller = make_node("side.scroll", Kind::scroll);
    fill_size(scroller);
    scroller.layout.scroll_axis = xun::ScrollAxis::vertical;
    scroller.layout.scroll_y = view.side_scroll;
    scroller.layout.scroll_y_channel = "side.scroll";
    gap_px(scroller, 12.0f);
    if (active == "detail") {
        if (chart.pan_type != qimen::PanType::MingLi) {
            push_side_card(scroller, view, make_pan_card(view, chart));
        }
        if (chart.pan_type == qimen::PanType::ChuanRen) {
            push_side_card(scroller, view, make_chuanren_card(view));
        }
        push_side_card(scroller, view, make_detail_card(view, chart));
        push_side_card(scroller, view, make_legend_card());
    } else if (active == "rotation") {
        push_side_card(scroller, view, make_rotation_card(view));
    } else if (active == "sub") {
        push_side_card(scroller, view, make_subchart_card(view, chart));
    } else if (active == "jinkou") {
        if (chart.jin_kou) {
            push_side_card(scroller, view, make_jinkou_card(view, chart));
        }
    } else if (active == "mingli") {
        push_side_card(scroller, view, make_pan_card(view, chart));
    }
    push(side, std::move(scroller));
    return side;
}

Node make_rotation_card(const ViewState &view) {
    const std::string id = "side.rotation";
    std::vector<Node> content;
    content.push_back(make_text(id + ".title", "移星换斗", "ypq.section"));

    Node list = make_node(id + ".list", Kind::column);
    fill_width(list);
    list.layout.height = SizeSpec::hug();
    gap_px(list, 12.0f);
    for (int rotation = 1; rotation <= 7; ++rotation) {
        Node item = make_node(id + ".item." + std::to_string(rotation),
                              Kind::column);
        fill_width(item);
        item.layout.height = SizeSpec::hug();
        item.layout.align_x = Align::center;
        gap_px(item, 4.0f);
        Node label = make_text(id + ".index." + std::to_string(rotation),
                               "顺转 " + std::to_string(rotation) + " 宫",
                               "ypq.label");
        single_line(label);
        push(item, std::move(label));
        Node board = make_leaf(id + ".board." + std::to_string(rotation),
                               "ypq.subchart_board");
        board.layout.width = SizeSpec::fill();
        board.layout.height = SizeSpec::hug();
        board.layout.aspect = 1.0f;
        push(item, std::move(board));
        push(list, std::move(item));
    }
    content.push_back(std::move(list));
    return make_card(id, std::move(content));
}

// 穿壬起课参数：全部是循环选项（与 Qt 版对话框同一组取值）。
Node make_chuanren_card(const ViewState &view) {
    const std::string id = "side.chuanren";
    const qimen::ChartDataOptions &request = view.request;
    std::vector<Node> content;
    content.push_back(make_text(id + ".title", "起课参数", "ypq.section"));
    struct Param {
        const char *key;
        const char *label;
        std::string value;
    };
    const std::array<Param, 5> params{{
        {"yongshen", "用神", request.yong_shen.value_or("（无）")},
        {"guiren", "贵人取法", request.gui_ren},
        {"nianming", "年命", request.nian_ming.value_or("（无）")},
        {"shike", "时家 / 刻家", request.shi_ke},
        {"ziju", "自选局", request.zi_ju},
    }};
    for (const Param &param : params) {
        const std::string row_id = std::string("ctl.cr.") + param.key;
        Node row = make_node(std::string("cr.") + param.key + ".row", Kind::row);
        fill_width(row);
        row.layout.height = SizeSpec::hug();
        row.layout.align_y = Align::center;
        gap_px(row, 8.0f);
        Node label = make_text(std::string("cr.") + param.key + ".label",
                               param.label, "ypq.label");
        fill_width(label);
        single_line(label);
        push(row, std::move(label));
        push(row, make_chip(view, row_id, param.value));
        content.push_back(std::move(row));
    }
    return make_card(id, std::move(content));
}

// 金口诀：当前课的四位、五动三动，以及十二课（点选切换地分）。
Node make_jinkou_card(const ViewState &view, const qimen::ChartData &chart) {
    const qimen::JinKouPan &pan = *chart.jin_kou;
    const std::string id = "side.jinkou";
    std::vector<Node> content;
    content.push_back(make_text(id + ".title", "金口诀", "ypq.section"));
    Node mode_row = make_node(id + ".mode.row", Kind::row);
    hug_size(mode_row);
    gap_px(mode_row, 6.0f);
    mode_row.layout.align_y = Align::center;
    push(mode_row,
         make_chip(view, "ctl.jinkou.jiang",
                   view.request.jinkou_jiang_mode == 0 ? "换将：中气"
                                                       : "换将：交节"));
    push(mode_row, make_chip(view, "ctl.jinkou.help", "说明"));
    content.push_back(std::move(mode_row));
    content.push_back(info_row(id + ".yuejiang", "月将",
                               pan.yue_jiang_name + " " + pan.yue_jiang));
    content.push_back(info_row(id + ".daynight", "昼夜",
                               pan.day_night + " · 贵人 " + pan.gui_ren_zhi +
                                   " " + pan.gui_ren_dir));
    content.push_back(info_row(id + ".sizhu", "四柱",
                               join({pan.si_zhu[0], pan.si_zhu[1],
                                     pan.si_zhu[2], pan.si_zhu[3]},
                                    " ")));

    const qimen::JinKouCourse &course = pan.current();
    content.push_back(
        info_row(id + ".renyuan", "人元",
                 course.ren_yuan + " · " + course.ren_wang_shuai,
                 "ypq.value.accent"));
    content.push_back(info_row(
        id + ".guishen", "贵神",
        course.gui_shen + " · " + course.gui_gan_zhi + " · " +
            course.gui_wang_shuai));
    content.push_back(info_row(
        id + ".jiangshen", "将神",
        course.jiang_shen + " · " + course.jiang_gan_zhi + " · " +
            course.jiang_wang_shuai));
    content.push_back(info_row(
        id + ".difen", "地分",
        course.di_fen_zhi + " · " + course.di_fen_wang_shuai));
    std::string shensha;
    static constexpr std::array<const char *, 5> shensha_labels{
        "", "人元", "贵神", "将神", "地分"};
    for (std::size_t at = 1; at < pan.shen_sha.shen_shi4.size(); ++at) {
        if (pan.shen_sha.shen_shi4[at].empty()) {
            continue;
        }
        if (!shensha.empty()) {
            shensha += " · ";
        }
        shensha += std::string(shensha_labels[at]) + "：" +
                   pan.shen_sha.shen_shi4[at];
    }
    if (!shensha.empty()) {
        content.push_back(info_row(id + ".shensha", "神煞", shensha));
    }
    if (!pan.shen_sha.si_sh.empty()) {
        content.push_back(
            info_row(id + ".sish", "四大空亡", pan.shen_sha.si_sh));
    }
    if (!pan.wu_dong.empty()) {
        content.push_back(
            info_row(id + ".wudong", "五动", join(pan.wu_dong, " ")));
    }
    if (!pan.san_dong.empty()) {
        content.push_back(
            info_row(id + ".sandong", "三动", join(pan.san_dong, " ")));
    }

    Node grid = make_node(id + ".houses", Kind::grid);
    fill_width(grid);
    grid.layout.height = SizeSpec::hug();
    grid.layout.columns = view.compact() ? 2 : 3;
    gap_px(grid, 6.0f);
    for (std::size_t index = 0; index < pan.houses.size(); ++index) {
        const qimen::JinKouCourse &house = pan.houses[index];
        const bool selected =
            static_cast<int>(index) == pan.current_index;
        const std::string cell_id = "ctl.jinkou." + std::to_string(index);
        Node inner = make_node("jinkou." + std::to_string(index) + ".inner",
                               Kind::column);
        fill_size(inner);
        inner.layout.align_x = Align::center;
        inner.layout.align_y = Align::center;
        Node text = make_text("jinkou." + std::to_string(index) + ".label",
                              house.di_fen_zhi + " " + house.ren_yuan +
                                  house.gui_shen + house.jiang_shen,
                              selected ? "ypq.control.on" : "ypq.control");
        single_line(text);
        push(inner, std::move(text));

        Node cell = make_node(cell_id, Kind::overlay);
        fill_width(cell);
        cell.layout.height = SizeSpec::fixed(Length::px(30.0f));
        push(cell, fx_base(cell_id, 6.0f,
                           selected ? ui::ThemeColor::hover
                                    : ui::ThemeColor::elevated,
                           ui::ThemeColor::surface_edge, 1.0f));
        push(cell, fx_hover(view, cell_id, 6.0f, ui::ThemeColor::hover));
        push(cell, fx_press(view, cell_id, 6.0f));
        push(cell, std::move(inner));
        push(grid, std::move(cell));
    }
    content.push_back(std::move(grid));
    return make_card(id, std::move(content));
}

// 山向副盘：13 张完整静态盘，顶部仅序号；年份/向度控件独立于主盘。
Node make_subchart_card(const ViewState &view,
                        const qimen::ChartData &chart) {
    const std::string id = "side.sub";
    std::vector<Node> content;
    content.push_back(
        make_text(id + ".title", "副盘 · 向度选局", "ypq.section"));

    // 山向副盘的独立入口：年份（今年/明年/后年）和向度。它们不修改主盘。
    Node year_row = make_node(id + ".controls.year", Kind::row);
    fill_width(year_row);
    year_row.layout.height = SizeSpec::hug();
    year_row.layout.align_y = Align::center;
    gap_px(year_row, 6.0f);
    push(year_row, make_text(id + ".controls.year.label", "年", "ypq.label"));
    static constexpr std::array<const char *, 3> years{"今年", "明年", "后年"};
    for (int offset = 0; offset < 3; ++offset) {
        Node chip = make_chip(view,
                              "ctl.subchart.year." + std::to_string(offset),
                              years[static_cast<std::size_t>(offset)], 8.0f);
        if (view.subchart_year_offset == offset) {
            chip.style.border = ui::ThemeColor::accent;
            chip.style.border_width = 1.5f;
        }
        push(year_row, std::move(chip));
    }
    content.push_back(std::move(year_row));

    const int sub_degree =
        view.subchart_degree >= 0
            ? view.subchart_degree
            : (chart.shan_xiang ? chart.shan_xiang->degree
                                : view.request.degree);
    Node angle_row = make_node(id + ".controls.degree", Kind::row);
    fill_width(angle_row);
    angle_row.layout.height = SizeSpec::hug();
    angle_row.layout.align_y = Align::center;
    gap_px(angle_row, 6.0f);
    push(angle_row,
         make_text(id + ".controls.degree.label", "向度", "ypq.label"));
    push(angle_row, make_chip(view, "ctl.subchart.degree.prev", "‹", 7.0f));
    Node angle = make_text(id + ".controls.degree.value",
                           std::to_string(sub_degree) + "°", "ypq.value");
    angle.layout.width = SizeSpec::hug();
    push(angle_row, std::move(angle));
    push(angle_row, make_chip(view, "ctl.subchart.degree.next", "›", 7.0f));
    content.push_back(std::move(angle_row));

    Node list = make_node(id + ".list", Kind::column);
    fill_width(list);
    list.layout.height = SizeSpec::hug();
    gap_px(list, 12.0f);
    for (std::size_t index = 0; index < view.subcharts.size(); ++index) {
        const qimen::ShanXiangItem &item = view.subcharts[index];
        Node item_node = make_node("side.sub.item." + std::to_string(index),
                                   Kind::column);
        fill_width(item_node);
        item_node.layout.height = SizeSpec::hug();
        item_node.layout.align_x = Align::center;
        gap_px(item_node, 0.0f);

        const auto text_or_dash = [](const std::string &text) {
            return text.empty() ? std::string("—") : text;
        };
        std::string ganzhi;
        if (!item.sx_shi_zhu_parts.empty()) {
            for (const std::string &part : item.sx_shi_zhu_parts) {
                if (!ganzhi.empty()) ganzhi += " ";
                ganzhi += part;
            }
        } else {
            ganzhi = item.sx_shi_zhu;
        }
        const std::string zhi_fu =
            item.zhi_fu.empty() ? "—" : "天" + item.zhi_fu + "星";
        const std::string zhi_shi =
            item.zhi_shi.empty() ? "—" : item.zhi_shi + "门";
        const std::string degree =
            std::to_string(item.deg) + "° " + item.sx_name + " " +
            std::to_string(item.deg_start) + "～" +
            std::to_string(item.deg_end) + "°";

        std::string part0;
        std::string part1;
        if (item.sx_shi_zhu_parts.size() >= 2) {
            part0 = item.sx_shi_zhu_parts[0];
            part1 = item.sx_shi_zhu_parts[1];
        } else {
            part0 = ganzhi;
        }

        Node info = make_node(id + ".info." + std::to_string(index),
                              Kind::column);
        fill_width(info);
        info.layout.height = SizeSpec::hug();
        gap_px(info, 0.0f);
        // 复用卡片底色；与 JS 的 panHead 一样排成四行五列表格。
        info.style.fill = ui::ThemeColor::fill;
        info.style.radius = 0.0f;

        const auto info_cell = [&](const std::string &key,
                                   const std::string &text,
                                   const char *role, float weight) {
            Node cell = make_text(id + ".info." + std::to_string(index) + "." +
                                      key,
                                  text, role);
            cell.layout.width = SizeSpec::fill(weight);
            cell.layout.height = SizeSpec::hug();
            cell.style.text_align = Align::center;
            cell.style.text_scale = 0.72f;
            cell.style.border = ui::ThemeColor::surface_edge;
            cell.style.border_width = 1.0f;
            pad(cell, 2.0f, 2.0f, 2.0f, 2.0f);
            single_line(cell);
            return cell;
        };
        const auto info_row = [&](const std::string &key,
                                  std::vector<Node> cells) {
            Node row = make_node(id + ".info." + std::to_string(index) + "." +
                                     key,
                                 Kind::row);
            fill_width(row);
            row.layout.height = SizeSpec::hug();
            gap_px(row, 0.0f);
            for (Node &cell : cells) push(row, std::move(cell));
            push(info, std::move(row));
        };

        info_row("degree",
                 {info_cell("degree.label", "度数", "ypq.label", 1.0f),
                  info_cell("degree.value", degree, "ypq.value", 3.0f),
                  info_cell("degree.year",
                            view.subchart_year > 0
                                ? std::to_string(view.subchart_year) + "年"
                                : std::string("—"),
                            "ypq.value", 1.0f)});
        info_row("ganzhi",
                 {info_cell("ganzhi.label", "干支", "ypq.label", 1.0f),
                  info_cell("ganzhi.year", text_or_dash(part0), "ypq.value",
                            1.0f),
                  info_cell("ganzhi.hour", text_or_dash(part1), "ypq.value",
                            1.0f),
                  info_cell("ganzhi.huangquan",
                            "黄泉 " + text_or_dash(item.sx_hq), "ypq.value",
                            1.0f),
                  info_cell("ganzhi.ju", text_or_dash(item.ju_label),
                            "ypq.value", 1.0f)});
        info_row("labels",
                 {info_cell("labels.xunshou", "旬首", "ypq.label", 1.0f),
                  info_cell("labels.zhifu", "值符", "ypq.label", 1.0f),
                  info_cell("labels.zhishi", "值使", "ypq.label", 1.0f),
                  info_cell("labels.kongwang", "空亡", "ypq.label", 1.0f),
                  info_cell("labels.maxing", "马星", "ypq.label", 1.0f)});
        info_row("values",
                 {info_cell("values.xunshou",
                            text_or_dash(item.xun_shou_gz), "ypq.value", 1.0f),
                  info_cell("values.zhifu", zhi_fu, "ypq.value", 1.0f),
                  info_cell("values.zhishi", zhi_shi, "ypq.value", 1.0f),
                  info_cell("values.kongwang",
                            text_or_dash(item.kong_wang_str), "ypq.value",
                            1.0f),
                  info_cell("values.maxing", text_or_dash(item.ma_str),
                            "ypq.value", 1.0f)});
        push(item_node, std::move(info));

        Node board = make_leaf(id + ".board." + std::to_string(index),
                               "ypq.subchart_board");
        board.layout.width = SizeSpec::fill();
        board.layout.height = SizeSpec::hug();
        board.layout.aspect = 1.0f;
        push(item_node, std::move(board));
        push(list, std::move(item_node));
    }
    content.push_back(std::move(list));
    return make_card(id, std::move(content));
}

// 心盘单宫编辑器弹层：参考 Qt 版 XinPanDialog 的按钮式布局——八神 / 九星 /
// 八门 / 天盘干 / 地盘干 五组按钮行，点按钮直接选值；选干会清掉寄宫的次干
//（JS/Qt 同款行为）。底部三个动作。全部只发意图。
Node make_xinpan_popup(const ViewState &view,
                       const qimen::ChartData &chart) {
    const XinPanDraft &draft = *view.xinpan;
    const std::string id = "xinpan";
    Node popup = make_node(id + ".popup", Kind::overlay);
    fill_size(popup);

    Node scrim = make_leaf("ctl.xinpan.scrim", "ypq.scrim");
    fill_size(scrim);
    push(popup, std::move(scrim));

    Node center = make_node("ctl.xinpan.center", Kind::column);
    fill_size(center);
    center.layout.align_x = Align::center;
    center.layout.align_y = Align::center;

    Node card = make_node(id + ".card", Kind::column);
    // Qt 版对话框 680×360；五行 8–9 个按钮要放得下，卡片比旧步进版加宽到 560。
    card.layout.width = SizeSpec::fixed(Length::px(560.0f));
    card.layout.height = SizeSpec::hug();
    pad(card, 20.0f, 18.0f, 20.0f, 18.0f);
    gap_px(card, 10.0f);
    card.style.fill = ui::ThemeColor::elevated;
    card.style.border = ui::ThemeColor::border;
    card.style.border_width = 1.0f;
    card.style.radius = 12.0f;

    Node head = make_node(id + ".head", Kind::row);
    fill_width(head);
    head.layout.height = SizeSpec::hug();
    head.layout.align_y = Align::center;
    gap_px(head, 10.0f);
    Node title = make_text(id + ".title",
                           chart[draft.palace].display_name() + "宫 编辑",
                           "ypq.pillar.char");
    fill_width(title);
    single_line(title);
    push(head, std::move(title));
    push(head, make_chip(view, "ctl.xinpan.close", "关闭"));
    push(card, std::move(head));

    const auto tail8 = [](const std::array<std::string_view, 9> &all) {
        return std::span<const std::string_view>(all).subspan(1);
    };
    struct ChoiceRow {
        const char *key;
        const char *label;
        std::string value;
        std::span<const std::string_view> options;
    };
    // 与 Qt 版 XinPanDialog 同序：八神 → 九星 → 八门 → 天盘干 → 地盘干。
    const std::array<ChoiceRow, 5> rows{{
        {"deity", "八神", draft.cell.deity,
         tail8(chart.yin_yang == "阴" ? qimen::names::kDeityAbbrYin
                                      : qimen::names::kDeityAbbrYang)},
        {"star", "九星", draft.cell.star, tail8(qimen::names::kStarAbbr)},
        {"gate", "八门", draft.cell.gate, tail8(qimen::names::kGateAbbr)},
        {"heaven_stem", "天盘干", draft.cell.heaven_stem,
         std::span<const std::string_view>(qimen::names::kSixYiAndThreeQi)},
        {"earth_stem", "地盘干", draft.cell.earth_stem,
         std::span<const std::string_view>(qimen::names::kSixYiAndThreeQi)},
    }};
    for (const ChoiceRow &row : rows) {
        Node line = make_node(std::string("xinpan.") + row.key + ".row",
                              Kind::row);
        fill_width(line);
        line.layout.height = SizeSpec::hug();
        line.layout.align_y = Align::center;
        gap_px(line, 4.0f);
        Node label = make_text(std::string("xinpan.") + row.key + ".label",
                               row.label, "ypq.label");
        label.layout.width = SizeSpec::fixed(Length::px(60.0f));
        push(line, std::move(label));
        for (std::size_t at = 0; at < row.options.size(); ++at) {
            const std::string value(row.options[at]);
            Node chip = make_chip(
                view,
                "ctl.xinpan." + std::string(row.key) + "." +
                    std::to_string(at),
                value, 2.0f);
            chip.layout.width = SizeSpec::fill(1.0f);
            if (row.value == value) {
                chip.style.border = ui::ThemeColor::accent;
                chip.style.border_width = 1.5f;
            }
            push(line, std::move(chip));
        }
        push(card, std::move(line));
    }

    if (draft.palace == 2 && !view.xinpan_kun2_options[0].empty()) {
        Node kun2 = make_node("xinpan.kun2.row", Kind::column);
        fill_width(kun2);
        kun2.layout.height = SizeSpec::hug();
        gap_px(kun2, 4.0f);
        Node hint = make_text("xinpan.kun2.hint",
                              "坤2取局（中5寄坤2宫）", "ypq.label");
        fill_width(hint);
        single_line(hint);
        push(kun2, std::move(hint));
        Node buttons = make_node("xinpan.kun2.buttons", Kind::row);
        fill_width(buttons);
        buttons.layout.height = SizeSpec::hug();
        buttons.layout.align_y = Align::center;
        gap_px(buttons, 6.0f);
        const std::string yinyang =
            chart.yin_yang == "阴" ? "阴遁" : "阳遁";
        push(buttons, make_chip(view, "ctl.xinpan.kun2.0",
                                yinyang + " 2局 → " +
                                    view.xinpan_kun2_options[0],
                                6.0f));
        push(buttons, make_chip(view, "ctl.xinpan.kun2.1",
                                yinyang + " 5局 → " +
                                    view.xinpan_kun2_options[1],
                                6.0f));
        push(kun2, std::move(buttons));
        push(card, std::move(kun2));
    }

    Node actions = make_node("xinpan.actions.row", Kind::row);
    hug_size(actions);
    gap_px(actions, 8.0f);
    push(actions, make_chip(view, "ctl.xinpan.apply", "应用"));
    push(actions, make_chip(view, "ctl.xinpan.fill", "推算全盘"));
    push(actions, make_chip(view, "ctl.xinpan.clear", "清除"));
    push(card, std::move(actions));

    push(center, std::move(card));
    push(popup, std::move(center));
    return popup;
}

// 术语释义弹层：遮罩 + 居中卡片（标题 / 关闭 / 可滚动正文）。
// 术语 / 详解的块渲染：blocks 优先（编号 / 段落 / 间隔），空时退回 paragraphs。
// libliui 没有字重，bold span 用强调色近似。
void push_term_blocks(const std::string &id_prefix,
                      const std::vector<TermBlock> &blocks,
                      const std::vector<std::string> &paragraphs,
                      std::vector<Node> &out, float fade) {
    const auto style = [fade](Node &node) {
        fill_width(node);
        if (fade < 1.0f) {
            node.style.opacity = fade;
            node.style.opacity_channel = "popup.fade";
        }
    };
    int index = 0;
    if (blocks.empty()) {
        for (const std::string &text : paragraphs) {
            Node node = make_text(id_prefix + std::to_string(index++), text,
                                  "ypq.value");
            style(node);
            out.push_back(std::move(node));
        }
        return;
    }
    for (const TermBlock &block : blocks) {
        if (block.kind == TermBlockKind::gap) {
            Node gap = make_node(id_prefix + std::to_string(index++),
                                 Kind::column);
            fill_width(gap);
            gap.layout.height = SizeSpec::fixed(
                Length::px(std::max(2.0f, static_cast<float>(block.height))));
            out.push_back(std::move(gap));
            continue;
        }
        if (block.kind == TermBlockKind::numbered) {
            const std::string head =
                block.title.empty()
                    ? block.number
                    : (block.number.empty() ? block.title
                                            : block.number + "、" + block.title);
            if (!head.empty()) {
                Node node = make_text(id_prefix + std::to_string(index++),
                                      head, "ypq.value.accent");
                style(node);
                out.push_back(std::move(node));
            }
            if (!block.description.empty()) {
                Node node = make_text(id_prefix + std::to_string(index++),
                                      block.description, "ypq.value");
                style(node);
                pad(node, 16.0f, 0.0f, 0.0f, 0.0f);
                out.push_back(std::move(node));
            }
            continue;
        }
        // paragraph：有粗体 span 时逐 span 拼角色 / 颜色。
        const bool rich = std::any_of(
            block.spans.begin(), block.spans.end(),
            [](const TermSpan &span) { return span.bold; });
        if (rich) {
            Node node = make_text(id_prefix + std::to_string(index++), "",
                                  "ypq.value");
            for (const TermSpan &span : block.spans) {
                node.spans.push_back(xun::TextSpan{
                    .text = span.text,
                    .text_color = span.bold
                                      ? std::optional<ui::ThemeColor>(
                                            ui::ThemeColor::accent)
                                      : std::nullopt});
            }
            style(node);
            if (block.indent) {
                pad(node, 16.0f, 0.0f, 0.0f, 0.0f);
            }
            out.push_back(std::move(node));
            continue;
        }
        std::string text;
        for (const TermSpan &span : block.spans) {
            text += span.text;
        }
        if (text.empty()) {
            continue;
        }
        Node node = make_text(id_prefix + std::to_string(index++), text,
                              "ypq.value");
        style(node);
        if (block.indent) {
            pad(node, 16.0f, 0.0f, 0.0f, 0.0f);
        }
        out.push_back(std::move(node));
    }
}

Node make_term_popup(const ViewState &view) {
    const TermPopup &term = *view.term;
    const float fade = std::clamp(view.term_fade, 0.0f, 1.0f);
    Node popup = make_node("popup", Kind::overlay);
    fill_size(popup);

    Node scrim = make_leaf("popup.scrim", "ypq.scrim");
    fill_size(scrim);
    scrim.style.opacity = fade;
    scrim.style.opacity_channel = "popup.fade";
    push(popup, std::move(scrim));

    Node center = make_node("popup.center", Kind::column);
    fill_size(center);
    center.layout.align_x = Align::center;
    center.layout.align_y = Align::center;
    // 进场：淡入 + 轻微上移。
    pad(center, 0.0f, (1.0f - fade) * 10.0f, 0.0f, 0.0f);

    Node card = make_node("popup.card", Kind::overlay);
    card.layout.width = SizeSpec::fixed(Length::px(560.0f));
    card.layout.height = SizeSpec::hug();
    card.layout.aspect = 1.4f;
    Node background = make_leaf("popup.card.bg", "ypq.card");
    fill_size(background);
    background.style.fill = ui::ThemeColor::elevated;
    background.style.border = ui::ThemeColor::border;
    background.style.border_width = 1.0f;
    background.style.radius = 12.0f;
    background.style.opacity = fade;
    background.style.opacity_channel = "popup.fade";
    push(card, std::move(background));

    Node body = make_node("popup.card.body", Kind::column);
    fill_size(body);
    pad(body, 24.0f, 20.0f, 24.0f, 20.0f);
    gap_px(body, 14.0f);

    Node head = make_node("popup.card.head", Kind::row);
    fill_width(head);
    head.layout.height = SizeSpec::hug();
    head.layout.align_y = Align::center;
    gap_px(head, 12.0f);
    Node title = make_text("popup.card.title", term.title, "ypq.pillar.char");
    fill_width(title);
    single_line(title);
    title.style.opacity = fade;
    title.style.opacity_channel = "popup.fade";
    push(head, std::move(title));
    Node close = make_chip(view, "popup.card.close", "关闭");
    close.style.opacity = fade;
    close.style.opacity_channel = "popup.fade";
    push(head, std::move(close));
    push(body, std::move(head));

    Node scroller = make_node("popup.card.scroll", Kind::scroll);
    fill_size(scroller);
    scroller.layout.scroll_axis = xun::ScrollAxis::vertical;
    scroller.layout.scroll_y = term.scroll;
    gap_px(scroller, 10.0f);
    std::vector<Node> blocks;
    push_term_blocks("popup.card.p", term.blocks, term.paragraphs, blocks,
                     fade);
    for (Node &node : blocks) {
        push(scroller, std::move(node));
    }
    push(body, std::move(scroller));

    push(card, std::move(body));
    push(center, std::move(card));
    push(popup, std::move(center));
    return popup;
}

Node make_detail_popup(const ViewState &view) {
    const DetailPopup &detail = *view.detail;
    Node popup = make_node("detail", Kind::overlay);
    fill_size(popup);

    Node scrim = make_leaf("ctl.detail.scrim", "ypq.scrim");
    fill_size(scrim);
    push(popup, std::move(scrim));

    Node center = make_node("ctl.detail.center", Kind::column);
    fill_size(center);
    center.layout.align_x = Align::center;
    center.layout.align_y = Align::center;

    Node card = make_node("detail.card", Kind::column);
    card.layout.width = SizeSpec::fixed(Length::px(640.0f));
    card.layout.height = SizeSpec::fixed(Length::px(520.0f));
    pad(card, 20.0f, 18.0f, 20.0f, 18.0f);
    gap_px(card, 10.0f);
    card.style.fill = ui::ThemeColor::elevated;
    card.style.border = ui::ThemeColor::border;
    card.style.border_width = 1.0f;
    card.style.radius = 12.0f;

    Node head = make_node("detail.head", Kind::row);
    fill_width(head);
    head.layout.height = SizeSpec::hug();
    head.layout.align_y = Align::center;
    gap_px(head, 10.0f);
    const std::string title_text =
        detail.palace > 0
            ? "宫位完整详解 · " + std::to_string(detail.palace) + " 宫"
            : std::string("宫位完整详解");
    Node title = make_text("detail.title", title_text, "ypq.pillar.char");
    fill_width(title);
    single_line(title);
    push(head, std::move(title));
    push(head, make_chip(view, "ctl.detail.close", "关闭"));
    push(card, std::move(head));

    if (detail.pages.size() > 1) {
        Node tabs = make_node("detail.tabs", Kind::row);
        fill_width(tabs);
        tabs.layout.height = SizeSpec::hug();
        tabs.layout.align_y = Align::center;
        gap_px(tabs, 6.0f);
        for (std::size_t at = 0; at < detail.pages.size(); ++at) {
            Node chip = make_chip(view,
                                  "ctl.detail.tab." + std::to_string(at),
                                  detail.pages[at].title, 8.0f);
            if (static_cast<int>(at) == detail.tab) {
                chip.style.border = ui::ThemeColor::accent;
                chip.style.border_width = 1.5f;
            }
            push(tabs, std::move(chip));
        }
        push(card, std::move(tabs));
    }

    Node scroller = make_node("detail.scroll", Kind::scroll);
    fill_size(scroller);
    scroller.layout.scroll_axis = xun::ScrollAxis::vertical;
    scroller.layout.scroll_y = detail.scroll;
    gap_px(scroller, 8.0f);
    if (detail.tab >= 0 &&
        detail.tab < static_cast<int>(detail.pages.size())) {
        const DetailPage &page = detail.pages[static_cast<std::size_t>(detail.tab)];
        std::vector<Node> blocks;
        push_term_blocks("detail.block.", page.blocks, page.paragraphs, blocks,
                         1.0f);
        for (Node &node : blocks) {
            push(scroller, std::move(node));
        }
        if (blocks.empty()) {
            Node empty = make_text("detail.empty", "暂无释义", "ypq.label");
            fill_width(empty);
            push(scroller, std::move(empty));
        }
    }
    push(card, std::move(scroller));
    push(center, std::move(card));
    push(popup, std::move(center));
    return popup;
}

std::string history_activity_text(HistoryActivity activity) {
    switch (activity) {
    case HistoryActivity::listing:
        return "正在加载历史…";
    case HistoryActivity::loading:
        return "正在读取存盘…";
    case HistoryActivity::saving:
        return "正在保存…";
    case HistoryActivity::deleting:
        return "正在删除…";
    case HistoryActivity::idle:
        break;
    }
    return {};
}

// 本地历史弹层：最近存盘列表；点击条目恢复，点击删除只移除该条。
Node make_history_popup(const ViewState &view) {
    const std::vector<HistoryEntry> &entries = *view.history;
    Node popup = make_node("history", Kind::overlay);
    fill_size(popup);

    Node scrim = make_leaf("ctl.history.scrim", "ypq.scrim");
    fill_size(scrim);
    push(popup, std::move(scrim));

    Node center = make_node("ctl.history.center", Kind::column);
    fill_size(center);
    center.layout.align_x = Align::center;
    center.layout.align_y = Align::center;

    Node card = make_node("history.card", Kind::column);
    card.layout.width = SizeSpec::fixed(Length::px(600.0f));
    card.layout.height = SizeSpec::hug();
    pad(card, 20.0f, 18.0f, 20.0f, 18.0f);
    gap_px(card, 10.0f);
    card.style.fill = ui::ThemeColor::elevated;
    card.style.border = ui::ThemeColor::border;
    card.style.border_width = 1.0f;
    card.style.radius = 12.0f;

    const int total_entries =
        view.history_total > 0 ? view.history_total
                               : static_cast<int>(entries.size());
    const std::string filter_text =
        view.history_pan_filter
            ? std::string(qimen::pan_type_display_name(
                  qimen::pan_type_from_value(*view.history_pan_filter)))
            : std::string("全部");

    Node head = make_node("history.head", Kind::row);
    fill_width(head);
    head.layout.height = SizeSpec::hug();
    head.layout.align_y = Align::center;
    gap_px(head, 10.0f);
    Node title = make_text("history.title",
                           entries.empty() && view.history_activity !=
                                                        HistoryActivity::idle
                               ? "历史"
                               : "历史 · " + std::to_string(total_entries),
                           "ypq.pillar.char");
    fill_width(title);
    single_line(title);
    push(head, std::move(title));
    push(head, make_chip(view, "ctl.history.close", "关闭"));
    push(card, std::move(head));

    // 标题搜索 + 盘型筛选（点输入框进入编辑，Enter 提交 / Esc 取消）。
    Node filter_row = make_node("history.filter.row", Kind::row);
    fill_width(filter_row);
    filter_row.layout.height = SizeSpec::hug();
    filter_row.layout.align_y = Align::center;
    gap_px(filter_row, 8.0f);
    Node search_label =
        make_text("history.search.label", "搜索", "ypq.label");
    search_label.layout.width = SizeSpec::fixed(Length::px(34.0f));
    push(filter_row, std::move(search_label));
    const bool search_editing = view.text_focus == "history.search";
    Node search =
        make_chip(view, "ctl.history.search",
                  search_editing
                      ? view.text_buffer + "▏"
                      : (view.history_query.empty()
                             ? std::string("标题（点这里输入）")
                             : view.history_query));
    if (search_editing) {
        search.style.border = ui::ThemeColor::accent;
        search.style.border_width = 1.5f;
    }
    push(filter_row, std::move(search));
    Node filter_label =
        make_text("history.filter.label", "盘型", "ypq.label");
    filter_label.layout.width = SizeSpec::fixed(Length::px(34.0f));
    push(filter_row, std::move(filter_label));
    push(filter_row, make_chip(view, "ctl.history.filter", filter_text));
    push(card, std::move(filter_row));

    // 日期范围（YYYY-MM-DD，含首尾；空 = 不限；点日期进入编辑，Enter / Esc）。
    Node date_row = make_node("history.date.row", Kind::row);
    fill_width(date_row);
    date_row.layout.height = SizeSpec::hug();
    date_row.layout.align_y = Align::center;
    gap_px(date_row, 8.0f);
    Node date_label = make_text("history.date.label", "日期", "ypq.label");
    date_label.layout.width = SizeSpec::fixed(Length::px(34.0f));
    push(date_row, std::move(date_label));
    const auto date_chip = [&view](const std::string &focus,
                                   const std::string &chip_id,
                                   const std::string &value) {
        const bool editing = view.text_focus == focus;
        Node chip = make_chip(
            view, chip_id,
            editing
                ? view.text_buffer + "▏"
                : (value.empty() ? std::string("YYYY-MM-DD") : value));
        if (editing) {
            chip.style.border = ui::ThemeColor::accent;
            chip.style.border_width = 1.5f;
        }
        return chip;
    };
    push(date_row, date_chip("history.date.from", "ctl.history.date.from",
                             view.history_date_from));
    push(date_row, make_text("history.date.sep", "~", "ypq.label"));
    push(date_row, date_chip("history.date.to", "ctl.history.date.to",
                             view.history_date_to));
    if (!view.history_date_from.empty() || !view.history_date_to.empty()) {
        push(date_row,
             make_chip(view, "ctl.history.date.clear", "清除日期", 6.0f));
    }
    push(card, std::move(date_row));

    const std::string activity_text =
        history_activity_text(view.history_activity);
    if (!activity_text.empty() || !view.history_message.empty()) {
        Node status = make_text(
            "history.status",
            !activity_text.empty() ? activity_text : view.history_message,
            "ypq.value");
        fill_width(status);
        status.style.text_color = view.history_message.empty()
                                 ? ui::ThemeColor::text_dim
                                 : ui::ThemeColor::danger;
        push(card, std::move(status));
        if (view.history_activity == HistoryActivity::idle &&
            !view.history_message.empty()) {
            Node actions = make_node("history.status.actions", Kind::row);
            fill_width(actions);
            actions.layout.height = SizeSpec::hug();
            gap_px(actions, 8.0f);
            push(actions, make_chip(view, "ctl.history.retry", "重试"));
            push(card, std::move(actions));
        }
    }

    if (entries.empty()) {
        if (view.history_activity == HistoryActivity::idle &&
            view.history_message.empty()) {
            const bool filtered = !view.history_query.empty() ||
                                  view.history_pan_filter.has_value();
            Node empty = make_text("history.empty",
                                   filtered ? "没有匹配的存盘"
                                            : "暂无存盘",
                                   "ypq.label");
            fill_width(empty);
            push(card, std::move(empty));
        }
    } else {
        Node list = make_node("history.list", Kind::scroll);
        fill_width(list);
        list.layout.height = SizeSpec::fixed(Length::px(320.0f));
        list.layout.scroll_axis = xun::ScrollAxis::vertical;
        gap_px(list, 8.0f);
        for (const HistoryEntry &entry : entries) {
            const bool editing_note =
                view.text_focus == "history.note:" + entry.id;
            Node block =
                make_node("history.row." + entry.id, Kind::column);
            fill_width(block);
            block.layout.height = SizeSpec::hug();
            gap_px(block, 4.0f);

            Node row = make_node("history.row.top." + entry.id, Kind::row);
            fill_width(row);
            row.layout.height = SizeSpec::hug();
            row.layout.align_y = Align::center;
            gap_px(row, 8.0f);
            push(row, make_chip(view, "ctl.history.fav." + entry.id,
                                entry.favorite ? "★" : "☆", 6.0f));

            Node info = make_node("history.info." + entry.id, Kind::column);
            fill_width(info);
            info.layout.height = SizeSpec::hug();
            gap_px(info, 2.0f);
            Node restore =
                make_text("ctl.history.item." + entry.id, entry.title,
                          "ypq.value");
            fill_width(restore);
            single_line(restore);
            push(info, std::move(restore));
            Node saved =
                make_text("history.saved." + entry.id, entry.saved_at,
                          "ypq.label");
            fill_width(saved);
            single_line(saved);
            push(info, std::move(saved));
            push(row, std::move(info));
            push(row, make_chip(view, "ctl.history.note." + entry.id,
                                "备注", 6.0f));
            push(row, make_chip(view, "ctl.history.delete." + entry.id,
                                "删除", 6.0f));
            push(block, std::move(row));

            if (editing_note) {
                Node edit_row = make_node("history.note.row." + entry.id,
                                          Kind::row);
                fill_width(edit_row);
                edit_row.layout.height = SizeSpec::hug();
                edit_row.layout.align_y = Align::center;
                gap_px(edit_row, 6.0f);
                Node input = make_text("history.note.input." + entry.id,
                                       view.text_buffer + "▏", "ypq.value");
                fill_width(input);
                single_line(input);
                push(edit_row, std::move(input));
                push(edit_row,
                     make_chip(view, "ctl.history.note.commit." + entry.id,
                               "保存备注", 6.0f));
                push(edit_row,
                     make_chip(view, "ctl.history.note.cancel." + entry.id,
                               "取消", 6.0f));
                push(block, std::move(edit_row));
            } else if (!entry.note.empty()) {
                Node note = make_text("history.note.text." + entry.id,
                                      "备注：" + entry.note, "ypq.label");
                fill_width(note);
                single_line(note);
                push(block, std::move(note));
            }
            push(list, std::move(block));
        }
        push(card, std::move(list));
    }

    // 分页：只有多于一页时出现。
    if (total_entries > kHistoryPageSize) {
        const int pages =
            (total_entries + kHistoryPageSize - 1) / kHistoryPageSize;
        Node pager = make_node("history.pager", Kind::row);
        fill_width(pager);
        pager.layout.height = SizeSpec::hug();
        pager.layout.align_y = Align::center;
        gap_px(pager, 8.0f);
        push(pager, make_chip(view, "ctl.history.page.prev", "‹"));
        Node page_label = make_text(
            "history.page.label",
            "第 " + std::to_string(view.history_page + 1) + " / " +
                std::to_string(pages) + " 页 · 共 " +
                std::to_string(total_entries) + " 条",
            "ypq.label");
        fill_width(page_label);
        single_line(page_label);
        push(pager, std::move(page_label));
        push(pager, make_chip(view, "ctl.history.page.next", "›"));
        push(card, std::move(pager));
    }

    // 底部动作：清空（跟随盘型筛选范围）/ 历史 JSON 导出导入。
    Node footer = make_node("history.footer", Kind::row);
    fill_width(footer);
    footer.layout.height = SizeSpec::hug();
    footer.layout.align_y = Align::center;
    gap_px(footer, 8.0f);
    Node hint = make_text("history.footer.hint",
                          "清空范围：" + filter_text, "ypq.label");
    fill_width(hint);
    single_line(hint);
    push(footer, std::move(hint));
    push(footer, make_chip(view, "ctl.history.clear", "清空"));
    push(footer, make_chip(view, "ctl.history.export", "导出"));
    push(footer, make_chip(view, "ctl.history.import", "导入"));
    push(card, std::move(footer));

    if (view.history_clear_confirm) {
        Node confirm = make_node("history.clear.confirm.row", Kind::row);
        fill_width(confirm);
        confirm.layout.height = SizeSpec::hug();
        confirm.layout.align_y = Align::center;
        gap_px(confirm, 8.0f);
        Node text = make_text("history.clear.confirm.text",
                              "确定清空「" + filter_text + "」的历史记录？",
                              "ypq.value");
        fill_width(text);
        single_line(text);
        push(confirm, std::move(text));
        push(confirm, make_chip(view, "ctl.history.clear.confirm",
                                "确认清空", 6.0f));
        push(confirm, make_chip(view, "ctl.history.clear.cancel", "取消",
                                6.0f));
        push(card, std::move(confirm));
    }

    push(center, std::move(card));
    push(popup, std::move(center));
    return popup;
}

Node make_history_save_popup(const ViewState &view) {
    const HistorySaveDraft &draft = *view.history_save;
    Node popup = make_node("history.save", Kind::overlay);
    fill_size(popup);

    Node scrim = make_leaf("ctl.history.save.scrim", "ypq.scrim");
    fill_size(scrim);
    push(popup, std::move(scrim));

    Node center = make_node("ctl.history.save.center", Kind::column);
    fill_size(center);
    center.layout.align_x = Align::center;
    center.layout.align_y = Align::center;

    Node card = make_node("history.save.card", Kind::column);
    card.layout.width = SizeSpec::fixed(Length::px(520.0f));
    card.layout.height = SizeSpec::hug();
    pad(card, 20.0f, 18.0f, 20.0f, 18.0f);
    gap_px(card, 10.0f);
    card.style.fill = ui::ThemeColor::elevated;
    card.style.border = ui::ThemeColor::border;
    card.style.border_width = 1.0f;
    card.style.radius = 12.0f;

    Node heading = make_text("history.save.heading", "存盘", "ypq.pillar.char");
    fill_width(heading);
    push(card, std::move(heading));

    const auto field_row = [&view](const std::string &key,
                                   const std::string &label,
                                   const std::string &value,
                                   const std::string &focused_text) {
        Node row = make_node("history.save." + key + ".row", Kind::row);
        fill_width(row);
        row.layout.height = SizeSpec::hug();
        row.layout.align_y = Align::center;
        gap_px(row, 8.0f);
        Node caption =
            make_text("history.save." + key + ".label", label, "ypq.label");
        caption.layout.width = SizeSpec::fixed(Length::px(40.0f));
        push(row, std::move(caption));
        push(row, make_chip(view, "ctl.history.save." + key, value));
        (void)focused_text;
        return row;
    };
    const bool title_editing = view.text_focus == "history.save.title";
    const bool note_editing = view.text_focus == "history.save.note";
    push(card, field_row("title", "标题",
                         title_editing
                             ? view.text_buffer + "▏"
                             : (draft.title.empty() ? std::string("（自动标题）")
                                                    : draft.title),
                         {}));
    push(card, field_row("note", "备注",
                         note_editing
                             ? view.text_buffer + "▏"
                             : (draft.note.empty() ? std::string("（可空）")
                                                   : draft.note),
                         {}));

    Node hint = make_text(
        "history.save.hint",
        "标题留空 =「" + draft.auto_title +
            "」；点击标题 / 备注可编辑（Enter 提交、Esc 取消）；"
            "同签名会替换旧条目并保留收藏与备注。",
        "ypq.label");
    fill_width(hint);
    push(card, std::move(hint));

    Node actions = make_node("history.save.actions", Kind::row);
    fill_width(actions);
    actions.layout.height = SizeSpec::hug();
    actions.layout.align_y = Align::center;
    gap_px(actions, 8.0f);
    Node spacer = make_node("history.save.spacer", Kind::column);
    fill_width(spacer);
    spacer.layout.height = SizeSpec::hug();
    push(actions, std::move(spacer));
    push(actions, make_chip(view, "ctl.history.save.confirm", "保存"));
    push(actions, make_chip(view, "ctl.history.save.cancel", "取消"));
    push(card, std::move(actions));

    push(center, std::move(card));
    push(popup, std::move(center));
    return popup;
}

std::string theme_display_name(std::string_view name) {
    if (name == "dark") {
        return "深色";
    }
    if (name == "contrast") {
        return "高对比";
    }
    return "浅色";
}

const std::string &font_family_value(const ViewState &view,
                                     std::string_view key) {
    if (key == "latin") {
        return view.fonts.latin;
    }
    if (key == "cjk") {
        return view.fonts.cjk;
    }
    if (key == "numeric") {
        return view.fonts.numeric;
    }
    if (key == "lyrics") {
        return view.fonts.lyrics;
    }
    return view.fonts.alt;
}

Node make_setting_font_row(const ViewState &view, const std::string &key,
                           const std::string &label) {
    Node row = make_node("settings.font." + key + ".row", Kind::row);
    fill_width(row);
    row.layout.height = SizeSpec::hug();
    row.layout.align_y = Align::center;
    gap_px(row, 8.0f);
    Node caption = make_text("settings.font." + key + ".label", label,
                             "ypq.label");
    caption.layout.width = SizeSpec::fixed(Length::px(62.0f));
    single_line(caption);
    push(row, std::move(caption));
    push(row, make_chip(view, "ctl.settings.font." + key + ".prev", "‹",
                        7.0f));
    const std::string &current = font_family_value(view, key);
    Node value = make_text("settings.font." + key + ".value",
                           current.empty() ? "默认" : current, "ypq.value");
    fill_width(value);
    single_line(value);
    push(row, std::move(value));
    push(row, make_chip(view, "ctl.settings.font." + key + ".next", "›",
                        7.0f));
    return row;
}

Node make_settings_popup(const ViewState &view) {
    Node popup = make_node("settings", Kind::overlay);
    fill_size(popup);
    Node scrim = make_leaf("ctl.settings.scrim", "ypq.scrim");
    fill_size(scrim);
    push(popup, std::move(scrim));

    Node center = make_node("ctl.settings.center", Kind::column);
    fill_size(center);
    center.layout.align_x = Align::center;
    center.layout.align_y = Align::center;

    Node card = make_node("settings.card", Kind::column);
    card.layout.width = SizeSpec::fixed(Length::px(620.0f));
    card.layout.height = SizeSpec::hug();
    pad(card, 22.0f, 18.0f, 22.0f, 18.0f);
    gap_px(card, 10.0f);
    card.style.fill = ui::ThemeColor::elevated;
    card.style.border = ui::ThemeColor::border;
    card.style.border_width = 1.0f;
    card.style.radius = 12.0f;

    Node head = make_node("settings.head", Kind::row);
    fill_width(head);
    head.layout.height = SizeSpec::hug();
    head.layout.align_y = Align::center;
    gap_px(head, 10.0f);
    Node title = make_text("settings.title", "设置", "ypq.pillar.char");
    fill_width(title);
    push(head, std::move(title));
    push(head, make_chip(view, "ctl.settings.close", "关闭"));
    push(card, std::move(head));

    Node theme_row = make_node("settings.theme.row", Kind::row);
    fill_width(theme_row);
    theme_row.layout.height = SizeSpec::hug();
    theme_row.layout.align_y = Align::center;
    gap_px(theme_row, 10.0f);
    Node theme_caption =
        make_text("settings.theme.label", "主题", "ypq.label");
    theme_caption.layout.width = SizeSpec::fixed(Length::px(62.0f));
    push(theme_row, std::move(theme_caption));
    Node theme_value = make_text(
        "settings.theme.value", theme_display_name(view.theme_name),
        "ypq.value");
    fill_width(theme_value);
    push(theme_row, std::move(theme_value));
    push(theme_row, make_chip(view, "ctl.settings.theme", "切换"));
    push(card, std::move(theme_row));

    Node font_rule = make_leaf("settings.font.rule", "ypq.hairline");
    fill_width(font_rule);
    font_rule.layout.height = SizeSpec::fixed(Length::px(1.0f));
    push(card, std::move(font_rule));

    Node font_head = make_node("settings.font.head", Kind::row);
    fill_width(font_head);
    font_head.layout.height = SizeSpec::hug();
    font_head.layout.align_y = Align::center;
    Node font_title =
        make_text("settings.font.title", "字体族（立即生效）", "ypq.label");
    fill_width(font_title);
    push(font_head, std::move(font_title));
    push(card, std::move(font_head));

    push(card, make_setting_font_row(view, "latin", "拉丁"));
    push(card, make_setting_font_row(view, "cjk", "中文"));
    push(card, make_setting_font_row(view, "numeric", "数字"));
    push(card, make_setting_font_row(view, "lyrics", "歌词"));
    push(card, make_setting_font_row(view, "alt", "备用"));

    Node backend_row = make_node("settings.backend.row", Kind::row);
    fill_width(backend_row);
    backend_row.layout.height = SizeSpec::hug();
    backend_row.layout.align_y = Align::center;
    gap_px(backend_row, 10.0f);
    Node backend_caption =
        make_text("settings.backend.label", "历史", "ypq.label");
    backend_caption.layout.width = SizeSpec::fixed(Length::px(62.0f));
    push(backend_row, std::move(backend_caption));
    Node backend_value =
        make_text("settings.backend.value",
                  view.history_backend_label.empty()
                      ? "本地 JSON"
                      : view.history_backend_label,
                  "ypq.value");
    fill_width(backend_value);
    single_line(backend_value);
    push(backend_row, std::move(backend_value));
    push(card, std::move(backend_row));

    const auto setting_line = [&card, &view](const std::string &id,
                                              std::string label,
                                              std::string value) {
        Node row = make_node(id + ".row", Kind::row);
        fill_width(row);
        row.layout.height = SizeSpec::hug();
        row.layout.align_y = Align::center;
        gap_px(row, 10.0f);
        Node caption = make_text(id + ".label", std::move(label), "ypq.label");
        caption.layout.width = SizeSpec::fixed(Length::px(62.0f));
        push(row, std::move(caption));
        Node node = make_text(id + ".value", std::move(value), "ypq.value");
        fill_width(node);
        single_line(node);
        push(row, std::move(node));
        push(card, std::move(row));
        (void)view;
    };
    setting_line("settings.export", "导出目录",
                 view.export_dir_label.empty() ? "（默认）"
                                               : view.export_dir_label);
    setting_line("settings.token", "令牌",
                 view.history_token_label.empty() ? "（未设置）"
                                                  : view.history_token_label);
    const auto path_line = [&card, &view](const std::string &id,
                                          std::string label,
                                          std::string value) {
        Node row = make_node(id + ".row", Kind::row);
        fill_width(row);
        row.layout.height = SizeSpec::hug();
        row.layout.align_y = Align::start;
        gap_px(row, 10.0f);
        Node caption = make_text(id + ".label", std::move(label), "ypq.label");
        caption.layout.width = SizeSpec::fixed(Length::px(62.0f));
        push(row, std::move(caption));
        Node node = make_text(id + ".value", std::move(value), "ypq.label");
        fill_width(node);
        push(row, std::move(node));
        push(card, std::move(row));
        (void)view;
    };
    path_line("settings.config", "配置文件",
              view.config_path_label.empty() ? "（未知）"
                                             : view.config_path_label);
    path_line("settings.history_dir", "历史文件",
              view.history_dir_label.empty() ? "（默认）"
                                             : view.history_dir_label);

    Node archive_row = make_node("settings.archive.row", Kind::row);
    fill_width(archive_row);
    archive_row.layout.height = SizeSpec::hug();
    archive_row.layout.align_y = Align::center;
    gap_px(archive_row, 8.0f);
    Node archive_caption =
        make_text("settings.archive.label", "存档", "ypq.label");
    archive_caption.layout.width = SizeSpec::fixed(Length::px(62.0f));
    push(archive_row, std::move(archive_caption));
    Node archive_hint = make_text("settings.archive.value",
                                  "chart.qimen · 导出目录", "ypq.label");
    fill_width(archive_hint);
    single_line(archive_hint);
    push(archive_row, std::move(archive_hint));
    push(archive_row, make_chip(view, "ctl.settings.archive.export",
                                "导出当前盘", 8.0f));
    push(archive_row, make_chip(view, "ctl.settings.archive.import",
                                "导入存档", 8.0f));
    push(card, std::move(archive_row));

    Node footer = make_node("settings.footer", Kind::row);
    fill_width(footer);
    footer.layout.height = SizeSpec::hug();
    footer.layout.align_y = Align::center;
    gap_px(footer, 8.0f);
    Node note = make_text(
        "settings.font.note",
        view.settings && !view.settings->font_note.empty()
            ? view.settings->font_note
            : "可选 " + std::to_string(view.font_families.size()) +
                  " 个系统字体族",
        "ypq.label");
    fill_width(note);
    single_line(note);
    push(footer, std::move(note));
    push(footer, make_chip(view, "ctl.settings.about", "关于"));
    push(footer, make_chip(view, "ctl.settings.reset", "恢复默认字体"));
    push(card, std::move(footer));

    push(center, std::move(card));
    push(popup, std::move(center));
    return popup;
}

Node make_about_popup(const ViewState &view) {
    const AboutPopup &about = *view.about;
    Node popup = make_node("about", Kind::overlay);
    fill_size(popup);

    Node scrim = make_leaf("ctl.about.scrim", "ypq.scrim");
    fill_size(scrim);
    push(popup, std::move(scrim));

    Node center = make_node("ctl.about.center", Kind::column);
    fill_size(center);
    center.layout.align_x = Align::center;
    center.layout.align_y = Align::center;

    Node card = make_node("about.card", Kind::column);
    card.layout.width = SizeSpec::fixed(Length::px(600.0f));
    card.layout.height = SizeSpec::hug();
    pad(card, 20.0f, 18.0f, 20.0f, 18.0f);
    gap_px(card, 10.0f);
    card.style.fill = ui::ThemeColor::elevated;
    card.style.border = ui::ThemeColor::border;
    card.style.border_width = 1.0f;
    card.style.radius = 12.0f;

    Node head = make_node("about.head", Kind::row);
    fill_width(head);
    head.layout.height = SizeSpec::hug();
    head.layout.align_y = Align::center;
    gap_px(head, 10.0f);
    Node title = make_text("about.title", "关于 阴盘奇门", "ypq.pillar.char");
    fill_width(title);
    single_line(title);
    push(head, std::move(title));
    push(head, make_chip(view, "ctl.about.close", "关闭"));
    push(card, std::move(head));

    for (std::size_t at = 0; at < about.rows.size(); ++at) {
        Node row = make_node("about.row." + std::to_string(at), Kind::row);
        fill_width(row);
        row.layout.height = SizeSpec::hug();
        row.layout.align_y = Align::start;
        gap_px(row, 10.0f);
        Node caption = make_text("about.row." + std::to_string(at) + ".label",
                                 about.rows[at].first, "ypq.label");
        caption.layout.width = SizeSpec::fixed(Length::px(62.0f));
        push(row, std::move(caption));
        Node node = make_text("about.row." + std::to_string(at) + ".value",
                              about.rows[at].second, "ypq.value");
        fill_width(node);
        push(row, std::move(node));
        push(card, std::move(row));
    }
    for (std::size_t at = 0; at < about.notes.size(); ++at) {
        Node note = make_text("about.note." + std::to_string(at),
                              about.notes[at], "ypq.label");
        fill_width(note);
        push(card, std::move(note));
    }
    push(center, std::move(card));
    push(popup, std::move(center));
    return popup;
}

Node make_notice_popup(const ViewState &view) {
    Node popup = make_node("notice", Kind::overlay);
    fill_size(popup);
    Node center = make_node("notice.center", Kind::column);
    fill_size(center);
    center.layout.align_x = Align::center;
    center.layout.align_y = Align::start;
    pad(center, 0.0f, 84.0f, 0.0f, 0.0f);
    Node card = make_node("notice.card", Kind::column);
    card.layout.width = SizeSpec::fixed(Length::px(520.0f));
    card.layout.height = SizeSpec::hug();
    pad(card, 14.0f, 10.0f, 14.0f, 10.0f);
    gap_px(card, 4.0f);
    card.style.fill = ui::ThemeColor::elevated;
    card.style.border = ui::ThemeColor::border;
    card.style.border_width = 1.0f;
    card.style.radius = 10.0f;
    Node text = make_text("notice.text", view.notice->text, "ypq.value");
    fill_width(text);
    if (view.notice->error) {
        text.style.text_color = ui::ThemeColor::danger;
    }
    push(card, std::move(text));
    push(center, std::move(card));
    push(popup, std::move(center));
    mark_hit_transparent(popup);
    return popup;
}

Node make_rule(const std::string &id, bool horizontal) {
    Node rule = make_leaf(id, "ypq.hairline");
    if (horizontal) {
        fill_width(rule);
        rule.layout.height = SizeSpec::fixed(Length::px(1.0f));
    } else {
        rule.layout.width = SizeSpec::fixed(Length::px(1.0f));
        rule.layout.height = SizeSpec::fill();
    }
    return rule;
}

} // namespace

// 大分块：surface 卡片 + 1px 结构边 + 淡阴影，内容叠在上面。窗口底是 bg，
// 三栏各自成块，不再靠一条细线分隔。
Node make_panel(const std::string &id, Node content, SizeSpec width) {
    Node panel = make_node(id, Kind::overlay);
    panel.layout.width = width;
    panel.layout.height = SizeSpec::fill();

    Node background = make_leaf(id + ".bg", "ypq.card");
    fill_size(background);
    background.style.fill = ui::ThemeColor::surface;
    background.style.border = ui::ThemeColor::surface_edge;
    background.style.border_width = 1.0f;
    background.style.radius = 12.0f;
    push(panel, std::move(background));
    push(panel, std::move(content));
    return panel;
}

Node make_time_picker_popup(const ViewState &view) {
    Node popup = make_node("time.picker", Kind::overlay);
    fill_size(popup);

    Node scrim = make_leaf("ctl.time.picker.scrim", "ypq.scrim");
    fill_size(scrim);
    push(popup, std::move(scrim));

    Node center = make_node("ctl.time.picker.center", Kind::column);
    fill_size(center);
    center.layout.align_x = Align::center;
    center.layout.align_y = Align::center;

    Node card = make_node("time.picker.card", Kind::column);
    card.layout.width = SizeSpec::fixed(Length::px(420.0f));
    card.layout.height = SizeSpec::hug();
    pad(card, 20.0f, 18.0f, 20.0f, 18.0f);
    gap_px(card, 10.0f);
    card.style.fill = ui::ThemeColor::elevated;
    card.style.border = ui::ThemeColor::border;
    card.style.border_width = 1.0f;
    card.style.radius = 12.0f;

    const bool birth = view.request.pan_type == qimen::PanType::MingLi;
    const qimen::CivilTime &time =
        birth && view.request.mingli_time ? *view.request.mingli_time
                                          : view.request.time;
    std::string title = birth ? "选择出生时间" : "选择时间";
    int current = 0;
    std::vector<int> options;
    if (view.time_picker == "year") {
        title = "选择年份";
        current = time.year;
        for (int year = 1900; year <= 2100; ++year) {
            options.push_back(year);
        }
    } else if (view.time_picker == "month") {
        title = "选择月份";
        current = time.month;
        for (int month = 1; month <= 12; ++month) {
            options.push_back(month);
        }
    } else if (view.time_picker == "day") {
        title = "选择日期";
        current = time.day;
        static constexpr std::array<int, 12> days{{
            31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}};
        int limit = days[static_cast<std::size_t>(time.month - 1)];
        const bool leap = (time.year % 4 == 0 && time.year % 100 != 0) ||
                          time.year % 400 == 0;
        if (leap && time.month == 2) {
            limit = 29;
        }
        for (int day = 1; day <= limit; ++day) {
            options.push_back(day);
        }
    } else if (view.time_picker == "hour") {
        title = "选择小时";
        current = time.hour;
        for (int hour = 0; hour <= 23; ++hour) {
            options.push_back(hour);
        }
    } else {
        title = "选择分钟";
        current = time.minute;
        for (int minute = 0; minute <= 59; ++minute) {
            options.push_back(minute);
        }
    }

    Node head = make_node("time.picker.head", Kind::row);
    fill_width(head);
    head.layout.height = SizeSpec::hug();
    head.layout.align_y = Align::center;
    gap_px(head, 10.0f);
    Node heading =
        make_text("time.picker.title", title, "ypq.pillar.char");
    fill_width(heading);
    single_line(heading);
    push(head, std::move(heading));
    push(head, make_chip(view, "ctl.time.picker.close", "关闭"));
    push(card, std::move(head));

    Node scroller = make_node("time.picker.list", Kind::scroll);
    fill_width(scroller);
    scroller.layout.height = SizeSpec::fixed(Length::px(300.0f));
    scroller.layout.scroll_axis = xun::ScrollAxis::vertical;
    scroller.layout.scroll_y = view.time_picker_scroll;
    scroller.layout.scroll_y_channel = "time.picker.scroll";
    gap_px(scroller, 8.0f);
    Node grid = make_node("time.picker.grid", Kind::grid);
    fill_width(grid);
    grid.layout.height = SizeSpec::hug();
    grid.layout.columns = 4;
    gap_px(grid, 8.0f);
    const auto two = [](int value) {
        return (value < 10 ? "0" : "") + std::to_string(value);
    };
    for (const int value : options) {
        const std::string label =
            view.time_picker == "year" ? std::to_string(value) : two(value);
        Node chip =
            make_chip(view, "ctl.time.option." + std::to_string(value),
                      label, 6.0f);
        if (value == current) {
            chip.style.border = ui::ThemeColor::accent;
            chip.style.border_width = 1.5f;
        }
        push(grid, std::move(chip));
    }
    push(scroller, std::move(grid));
    push(card, std::move(scroller));

    push(center, std::move(card));
    push(popup, std::move(center));
    return popup;
}

xun::Scene build_scene(const ViewState &view, const qimen::ChartData &chart) {
    xun::Scene scene;
    scene.roles = make_roles();

    Node root = make_node("root", Kind::column);
    fill_size(root);
    if (view.sheet_inset > 0.0f) {
        pad(root, view.sheet_inset, view.sheet_inset, view.sheet_inset,
            view.sheet_inset);
    }
    scene.root = std::move(root);

    push(scene.root, make_toolbar(view, chart));
    push(scene.root, make_top(view, chart));

    Node body = make_node("body", Kind::row);
    fill_size(body);
    pad(body, view.mini ? 6.0f : 12.0f, view.mini ? 0.0f : 2.0f,
        view.mini ? 6.0f : 12.0f, view.mini ? 4.0f : 8.0f);
    gap_px(body, 12.0f);
    // Mini 模式按 mini_mode.hpp 的契约隐藏左栏与右栏（工具列在 center 里）。
    const MiniModeContract contract = mini_mode_contract(view.mini);
    if (contract.show_nav) {
        push(body, make_panel("panel.nav", make_nav(view),
                              SizeSpec::fixed(Length::px(nav_width(view)))));
    }
    // 移星换斗只换显示来源：盘面与宫位详情都读旋转后的盘。
    const qimen::ChartData display = palette::rotated_chart(chart, view.rotation);
    push(body, make_panel("panel.center", make_center(view, display),
                          SizeSpec::fill()));
    if (contract.show_side) {
        push(body, make_panel("panel.side", make_side(view, display),
                              SizeSpec::fixed(Length::px(side_width(view)))));
    }
    push(scene.root, std::move(body));
    if (view.term) {
        xun::Scene popup = build_term_scene(view);
        push(scene.root, std::move(popup.root));
        scene.root.children.back().layout_exempt = true;
    }
    if (view.detail) {
        push(scene.root, make_detail_popup(view));
        scene.root.children.back().layout_exempt = true;
    }
    if (view.xinpan) {
        push(scene.root, make_xinpan_popup(view, chart));
        scene.root.children.back().layout_exempt = true;
    }
    if (view.history) {
        xun::Scene popup = build_history_scene(view);
        push(scene.root, std::move(popup.root));
        scene.root.children.back().layout_exempt = true;
    }
    if (view.settings) {
        xun::Scene popup = build_settings_scene(view);
        push(scene.root, std::move(popup.root));
        scene.root.children.back().layout_exempt = true;
    }
    if (view.history_save) {
        push(scene.root, make_history_save_popup(view));
        scene.root.children.back().layout_exempt = true;
    }
    if (view.about) {
        push(scene.root, make_about_popup(view));
        scene.root.children.back().layout_exempt = true;
    }
    if (!view.time_picker.empty()) {
        push(scene.root, make_time_picker_popup(view));
        scene.root.children.back().layout_exempt = true;
    }
    if (view.notice) {
        push(scene.root, make_notice_popup(view));
        scene.root.children.back().layout_exempt = true;
    }
    scene.animations["board.fade"].snap(
        1.0 - std::clamp(view.board_fade, 0.0f, 1.0f));
    return scene;
}

xun::Scene build_term_scene(const ViewState &view) {
    xun::Scene scene;
    scene.roles = make_roles();
    scene.root = make_term_popup(view);
    return scene;
}

xun::Scene build_history_scene(const ViewState &view) {
    xun::Scene scene;
    scene.roles = make_roles();
    scene.root = make_history_popup(view);
    return scene;
}

xun::Scene build_settings_scene(const ViewState &view) {
    xun::Scene scene;
    scene.roles = make_roles();
    scene.root = make_settings_popup(view);
    return scene;
}

void seed_scene_channels(xun::Scene &scene) {
    const auto ensure = [&](const std::optional<std::string> &name,
                            float fallback) {
        if (!name) {
            return;
        }
        auto [it, inserted] = scene.animations.try_emplace(*name);
        if (inserted) {
            it->second.snap(fallback);
        }
    };
    const auto seed_style = [&](const xun::Style &style) {
        ensure(style.opacity_channel, style.opacity.value_or(1.0f));
        const auto seed_mix = [&](const std::optional<xun::ColorMix> &mix) {
            if (mix) {
                ensure(mix->amount_channel, mix->amount);
            }
        };
        seed_mix(style.text_mix);
        seed_mix(style.fill_mix);
        seed_mix(style.border_mix);
    };
    const auto seed_node = [&](auto &&self, const xun::Node &node) -> void {
        seed_style(node.style);
        ensure(node.layout.scroll_x_channel, node.layout.scroll_x);
        ensure(node.layout.scroll_y_channel, node.layout.scroll_y);
        ensure(node.style.scale_channel, node.style.scale.value_or(1.0f));
        for (const auto *state :
             {&node.state_style.hover, &node.state_style.pressed,
              &node.state_style.focused, &node.state_style.selected,
              &node.state_style.disabled, &node.state_style.loading,
              &node.state_style.invalid}) {
            if (state != nullptr && state->has_value()) {
                seed_style(**state);
            }
        }
        for (const xun::Node &child : node.children) {
            self(self, child);
        }
    };
    seed_node(seed_node, scene.root);
}

} // namespace yinpanqimen
