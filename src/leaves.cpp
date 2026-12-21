#include "leaves.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <optional>
#include <string>

#include "libliui/ui/canvas.hpp"
#include "libliui/ui/button.hpp"
#include "libliui/ui/chip.hpp"

#include <qimen/constants/names.h>
#include <qimen/utf8.h>

#include "palette.hpp"

namespace yinpanqimen {
namespace {

namespace core = libliui::core;
namespace ui = libliui::ui;
namespace xun = libliui::xun;

libliui_rect rect_of(const xun::SolvedNode &node) {
    return libliui_rect{node.box.x, node.box.y, node.box.width, node.box.height};
}

libliui_color to_c(const core::Color &color, float opacity = 1.0f) {
    return libliui_color{color.r, color.g, color.b,
                         std::clamp(color.a * opacity, 0.0f, 1.0f)};
}

libliui_text_style to_c_text_style(const core::TextStyle &style) {
    libliui_text_style result{};
    result.struct_size = sizeof(result);
    result.size = style.size;
    result.color = to_c(style.color);
    result.flags = (style.bold ? LIBLIUI_TEXT_STYLE_BOLD : 0u) |
                   (style.underline ? LIBLIUI_TEXT_STYLE_UNDERLINE : 0u) |
                   (style.strikethrough ? LIBLIUI_TEXT_STYLE_STRIKETHROUGH : 0u) |
                   (style.overline ? LIBLIUI_TEXT_STYLE_OVERLINE : 0u);
    return result;
}

libliui_result draw_hairline(libliui_core_canvas *canvas,
                             const xun::SolvedNode &node,
                             const ui::Theme &theme) {
    if (canvas == nullptr) {
        return LIBLIUI_RESULT_INVALID_ARGUMENT;
    }
    core::Canvas base = core::Canvas::from_native(canvas);
    const ui::Canvas view{base, theme};
    const auto result = view.draw_separator(
        core::Rect{node.box.x, node.box.y, node.box.width, node.box.height});
    return result ? LIBLIUI_RESULT_OK : result.error().code;
}

// 卡片：阴影 → 填充 → 描边。fill / border / radius / opacity 都读节点解析后的
// Style，所以作者值仍然写在 Scene 里，leaf 只负责画法与层次。
libliui_result draw_card(libliui_core_canvas *canvas,
                         const xun::SolvedNode &node, const ui::Theme &theme) {
    const libliui_rect rect = rect_of(node);
    const float radius = std::max(0.0f, node.style.radius);
    const float opacity = node.style.opacity;

    if (node.style.fill) {
        if (const auto shadow = theme.color(ui::ThemeColor::shadow)) {
            libliui_color shadow_color = to_c(*shadow, 0.55f * opacity);
            shadow_color.a *= 0.35f;
            const libliui_result result = libliui_core_canvas_draw_shadow(
                canvas, rect, shadow_color, radius, 10.0f);
            if (result != LIBLIUI_RESULT_OK) {
                return result;
            }
        }
        const libliui_result result = libliui_core_canvas_fill_rect(
            canvas, rect, to_c(*node.style.fill, opacity), radius);
        if (result != LIBLIUI_RESULT_OK) {
            return result;
        }
    }
    if (node.style.border && node.style.border_width > 0.0f) {
        return libliui_core_canvas_stroke_rect(
            canvas, rect, to_c(*node.style.border, opacity), radius,
            node.style.border_width);
    }
    return LIBLIUI_RESULT_OK;
}

// 通用反馈层：填充与描边都按节点 Style，透明度取 style.opacity（弹簧值）。
libliui_result draw_fx(libliui_core_canvas *canvas, const xun::SolvedNode &node) {
    const libliui_rect rect = rect_of(node);
    const float radius = std::max(0.0f, node.style.radius);
    libliui_result result = LIBLIUI_RESULT_OK;
    if (node.style.fill && node.style.opacity > 0.003f) {
        result = libliui_core_canvas_fill_rect(
            canvas, rect, to_c(*node.style.fill, node.style.opacity), radius);
        if (result != LIBLIUI_RESULT_OK) {
            return result;
        }
    }
    if (node.style.border && node.style.border_width > 0.0f &&
        node.style.opacity > 0.003f) {
        result = libliui_core_canvas_stroke_rect(
            canvas, rect, to_c(*node.style.border, node.style.opacity), radius,
            node.style.border_width);
    }
    return result;
}

libliui_result draw_nav_indicator(libliui_core_canvas *canvas,
                                  const xun::SolvedNode &node,
                                  const ui::Theme &theme) {
    std::optional<core::Color> accent = theme.custom_color("brand");
    if (!accent) {
        if (const auto fallback = theme.color(ui::ThemeColor::accent)) {
            accent = *fallback;
        }
    }
    if (!accent) {
        return LIBLIUI_RESULT_INTERNAL;
    }
    return libliui_core_canvas_fill_rect(
        canvas, rect_of(node), to_c(*accent, node.style.opacity),
        std::min(node.box.width, node.box.height) * 0.5f);
}

libliui_result draw_ring(libliui_core_canvas *canvas,
                         const xun::SolvedNode &node, const ui::Theme &theme) {
    std::optional<core::Color> color = node.style.border;
    if (!color) {
        const auto fallback = theme.color(ui::ThemeColor::text_dim);
        if (!fallback) {
            return LIBLIUI_RESULT_INTERNAL;
        }
        color = *fallback;
    }
    const float thickness =
        node.style.border_width > 0.0f ? node.style.border_width : 1.5f;
    return libliui_core_canvas_draw_arc(canvas, rect_of(node), thickness, 0.0f,
                                        6.2831853f,
                                        to_c(*color, node.style.opacity));
}

libliui_result draw_swatch(libliui_core_canvas *canvas,
                           const xun::SolvedNode &node) {
    if (!node.style.fill) {
        return LIBLIUI_RESULT_UNSUPPORTED;
    }
    return libliui_core_canvas_fill_rect(
        canvas, rect_of(node), to_c(*node.style.fill, node.style.opacity),
        std::min(node.box.width, node.box.height) * 0.5f);
}

// 弹层遮罩：盖住下面的整块区域。
libliui_result draw_scrim(libliui_core_canvas *canvas,
                          const xun::SolvedNode &node, const ui::Theme &theme) {
    // 固定半透明黑：主题的 shadow token 在浅色下太淡，盖不出层次。
    (void)theme;
    return libliui_core_canvas_fill_rect(
        canvas, rect_of(node), libliui_color{0.0f, 0.0f, 0.0f, 0.32f}, 0.0f);
}


// 左栏项的背景：阴影 + 底色，强度跟随该盘的选中 / 悬停弹簧。
// 节点 id 形如 "nav.pan.<key>.bg"。
libliui_result draw_nav_background(libliui_core_canvas *canvas,
                                   const xun::SolvedNode &node,
                                   const ui::Theme &theme,
                                   const ViewState &view) {
    const std::size_t first = node.id.find('.', 4);
    const std::size_t second =
        first == std::string::npos ? std::string::npos
                                   : node.id.find('.', first + 1);
    if (first == std::string::npos || second == std::string::npos) {
        return LIBLIUI_RESULT_UNSUPPORTED;
    }
    const std::string key = node.id.substr(first + 1, second - first - 1);
    const int index =
        palette::pan_type_index(qimen::pan_type_from_save_mode(key));
    if (index < 0 || static_cast<std::size_t>(index) >= view.nav_anim.size()) {
        return LIBLIUI_RESULT_UNSUPPORTED;
    }
    const NavAnim &anim = view.nav_anim[static_cast<std::size_t>(index)];
    const float select = std::clamp(
        static_cast<float>(anim.select.value()), 0.0f, 1.0f);
    const float hover = std::clamp(
        static_cast<float>(anim.hover.value()), 0.0f, 1.0f);
    const libliui_rect rect = rect_of(node);
    const float radius = std::max(0.0f, node.style.radius);

    libliui_result result = LIBLIUI_RESULT_OK;
    if (select > 0.005f) {
        // 紧凑布局的左栏只有 72px 宽，阴影会糊成一团，只留底色。
        if (!view.compact()) {
        if (const auto shadow = theme.color(ui::ThemeColor::shadow)) {
            libliui_color color = to_c(*shadow);
            color.a = 0.16f * select;
            result = libliui_core_canvas_draw_shadow(canvas, rect, color,
                                                     radius, 6.0f);
            if (result != LIBLIUI_RESULT_OK) {
                return result;
            }
        }
        }
        if (const auto fill = theme.color(ui::ThemeColor::hover)) {
            result = libliui_core_canvas_fill_rect(canvas, rect,
                                                   to_c(*fill, select), radius);
            if (result != LIBLIUI_RESULT_OK) {
                return result;
            }
        }
    }
    if (hover > 0.005f && select < 0.995f) {
        if (const auto fill = theme.color(ui::ThemeColor::hover)) {
            result = libliui_core_canvas_fill_rect(
                canvas, rect, to_c(*fill, hover * (1.0f - select)), radius);
        }
    }
    return result;
}

// 盘面淡入遮罩：按节点 opacity 盖一层 surface。
libliui_result draw_board_fade(libliui_core_canvas *canvas,
                               const xun::SolvedNode &node,
                               const ui::Theme &theme) {
    if (node.style.opacity <= 0.003f) {
        return LIBLIUI_RESULT_OK;
    }
    const auto surface = theme.color(ui::ThemeColor::surface);
    if (!surface) {
        return LIBLIUI_RESULT_INTERNAL;
    }
    return libliui_core_canvas_fill_rect(
        canvas, rect_of(node), to_c(*surface, node.style.opacity), 0.0f);
}

// 一行文字，按 (cx, cy) 居中。
struct CenteredText {
    libliui_core_canvas *canvas = nullptr;
    libliui_text_style style{};
    float baseline_offset = 0.0f;

    libliui_result draw(const std::string &text, float cx, float cy) const {
        if (text.empty()) {
            return LIBLIUI_RESULT_OK;
        }
        float width = 0.0f;
        const libliui_result measured = libliui_core_canvas_measure_text(
            canvas, text.data(), static_cast<std::uint32_t>(text.size()),
            &style, &width);
        if (measured != LIBLIUI_RESULT_OK) {
            return measured;
        }
        return libliui_core_canvas_draw_text(
            canvas, cx - width * 0.5f, cy + baseline_offset, text.data(),
            static_cast<std::uint32_t>(text.size()), &style);
    }

    // 竖排：逐字自上而下，整体按 (cx, cy) 居中。
    libliui_result draw_vertical(const std::string &text, float cx,
                                 float cy) const {
        const std::size_t count = qimen::utf8::count(text);
        if (count == 0) {
            return LIBLIUI_RESULT_OK;
        }
        const float pitch = style.size * 1.08f;
        float baseline = cy - pitch * (static_cast<float>(count) - 1.0f) * 0.5f +
                         baseline_offset;
        for (std::size_t index = 0; index < count; ++index) {
            const std::string ch = qimen::utf8::at_str(text, index);
            float width = 0.0f;
            const libliui_result measured = libliui_core_canvas_measure_text(
                canvas, ch.data(), static_cast<std::uint32_t>(ch.size()),
                &style, &width);
            if (measured != LIBLIUI_RESULT_OK) {
                return measured;
            }
            const libliui_result result = libliui_core_canvas_draw_text(
                canvas, cx - width * 0.5f, baseline, ch.data(),
                static_cast<std::uint32_t>(ch.size()), &style);
            if (result != LIBLIUI_RESULT_OK) {
                return result;
            }
            baseline += pitch;
        }
        return LIBLIUI_RESULT_OK;
    }
};

libliui_result draw_board_marks(libliui_core_canvas *canvas,
                                const xun::SolvedNode &node,
                                const ui::Theme &theme,
                                const qimen::ChartData &chart,
                                const ViewState &view) {
    const bool has_ring =
        chart.chuan_ren.has_value() || view.ring_mode != RingMode::none;
    const float ring = has_ring ? palette::kBoardRing : 0.0f;
    const float inner = palette::kBoardBand;
    const float band = ring + inner;
    const float gap = palette::kBoardGap;
    const float grid_w = node.box.width - band * 2.0f;
    const float grid_h = node.box.height - band * 2.0f;
    if (grid_w <= 0.0f || grid_h <= 0.0f) {
        return LIBLIUI_RESULT_OK;
    }
    const float cell_w = (grid_w - gap * 2.0f) / 3.0f;
    const float cell_h = (grid_h - gap * 2.0f) / 3.0f;

    // 盘外带盖回"窗口底色与卡片底色的中间色"：grid 的底色只该出现在宫格线上；
    // 比窗口底色淡一点，让九宫更浮起来。
    if (const auto background = theme.color(ui::ThemeColor::bg)) {
        libliui_color fill = to_c(*background);
        if (const auto surface = theme.color(ui::ThemeColor::surface)) {
            fill = libliui_color{background->r + (surface->r - background->r) * 0.5f,
                                 background->g + (surface->g - background->g) * 0.5f,
                                 background->b + (surface->b - background->b) * 0.5f,
                                 1.0f};
        }
        const std::array<libliui_rect, 4> bands{{
            {node.box.x, node.box.y, node.box.width, band},
            {node.box.x, node.box.y + node.box.height - band, node.box.width,
             band},
            {node.box.x, node.box.y + band, band, grid_h},
            {node.box.x + node.box.width - band, node.box.y + band, band,
             grid_h},
        }};
        for (const libliui_rect &rect : bands) {
            const libliui_result result =
                libliui_core_canvas_fill_rect(canvas, rect, fill, 0.0f);
            if (result != LIBLIUI_RESULT_OK) {
                return result;
            }
        }
    }

    const auto dim_style =
        ui::text_style(theme, ui::TextRole::caption, ui::ThemeColor::text_dim);
    const auto ring_style =
        ui::text_style(theme, ui::TextRole::micro, ui::ThemeColor::text_dim);
    const auto horse_style =
        ui::text_style(theme, ui::TextRole::caption, ui::ThemeColor::danger);
    if (!dim_style || !ring_style || !horse_style) {
        return LIBLIUI_RESULT_INTERNAL;
    }

    const auto make_text = [&](const core::TextStyle &style) {
        CenteredText text;
        text.canvas = canvas;
        text.style = to_c_text_style(style);
        libliui_core_text_metrics metrics{};
        metrics.struct_size = sizeof(metrics);
        if (libliui_core_canvas_text_metrics(canvas, &text.style, &metrics) ==
            LIBLIUI_RESULT_OK) {
            text.baseline_offset = (metrics.ascent - metrics.descent) * 0.5f;
        }
        return text;
    };
    const CenteredText dim = make_text(*dim_style);
    const CenteredText ring_text = make_text(*ring_style);
    const CenteredText horse = make_text(*horse_style);

    const auto column_center = [&](int column) {
        return node.box.x + band + (static_cast<float>(column) + 0.5f) * cell_w +
               static_cast<float>(column) * gap;
    };
    const auto row_center = [&](int row) {
        return node.box.y + band + (static_cast<float>(row) + 0.5f) * cell_h +
               static_cast<float>(row) * gap;
    };
    // 暗干带与驿马角标在内层（紧贴宫格），外圈在更外一层。
    const float inner_center = ring + inner * 0.5f;
    const float left = node.box.x + inner_center;
    const float right = node.box.x + node.box.width - inner_center;
    const float top = node.box.y + inner_center;
    const float bottom = node.box.y + node.box.height - inner_center;

    // 暗干：上=离9、下=坎1、左=巽4/震3/艮8、右=坤2/兑7/乾6。
    const auto hidden = [&](int palace) {
        return chart.hidden_stems[static_cast<std::size_t>(palace - 1)];
    };
    // 寄宫暗干有两个字，带宽放不下 caption，换 micro。
    const auto draw_hidden = [&](int palace, float x, float y) {
        const std::string &text = hidden(palace);
        return qimen::utf8::count(text) > 1 ? ring_text.draw(text, x, y)
                                            : dim.draw(text, x, y);
    };
    libliui_result result = draw_hidden(9, column_center(1), top);
    if (result != LIBLIUI_RESULT_OK) {
        return result;
    }
    result = draw_hidden(1, column_center(1), bottom);
    if (result != LIBLIUI_RESULT_OK) {
        return result;
    }
    const std::array<int, 3> left_palaces{4, 3, 8};
    const std::array<int, 3> right_palaces{2, 7, 6};
    for (int row = 0; row < 3; ++row) {
        result = draw_hidden(left_palaces[static_cast<std::size_t>(row)], left,
                             row_center(row));
        if (result != LIBLIUI_RESULT_OK) {
            return result;
        }
        result = draw_hidden(right_palaces[static_cast<std::size_t>(row)],
                             right, row_center(row));
        if (result != LIBLIUI_RESULT_OK) {
            return result;
        }
    }

    // 驿马：四角 ma1..ma4（ma1 左上、ma2 右上、ma3 左下、ma4 右下）。
    const std::array<std::pair<float, float>, 4> corners{{
        {left, top}, {right, top}, {left, bottom}, {right, bottom}}};
    for (std::size_t index = 0; index < corners.size(); ++index) {
        if (chart.ma_markers[index].empty()) {
            continue;
        }
        result = horse.draw("马", corners[index].first, corners[index].second);
        if (result != LIBLIUI_RESULT_OK) {
            return result;
        }
    }

    if (!has_ring) {
        return LIBLIUI_RESULT_OK;
    }

    // 外圈 12 位：下边 2,1,12；左边 3,4,5（自下而上）；上边 6,7,8；
    // 右边 9,10,11（自上而下）。左右两侧竖排。
    const std::array<std::string, 12> general =
        view.ring_mode == RingMode::general_year
            ? palette::general_ring(chart, 0)
        : view.ring_mode == RingMode::general_month
            ? palette::general_ring(chart, 1)
        : view.ring_mode == RingMode::general_day
            ? palette::general_ring(chart, 2)
        : view.ring_mode == RingMode::general_hour
            ? palette::general_ring(chart, 3)
            : std::array<std::string, 12>{};

    const auto ring_label = [&chart, &view, &general](int position) {
        const std::size_t index = static_cast<std::size_t>(position - 1);
        if (chart.chuan_ren) {
            return chart.chuan_ren->ring_generals[index] +
                   chart.chuan_ren->ring_branches[index];
        }
        switch (view.ring_mode) {
        case RingMode::xuannv:
            return chart.xuan_nv_ring[index];
        case RingMode::general_year:
        case RingMode::general_month:
        case RingMode::general_day:
        case RingMode::general_hour:
            return general[index];
        case RingMode::tianmen:
            return chart.outer_ring[index];
        case RingMode::none:
            break;
        }
        return std::string();
    };
    const float ring_center = ring * 0.5f;
    const float third_w = node.box.width / 3.0f;
    const float third_h = node.box.height / 3.0f;
    const float ring_top = node.box.y + ring_center;
    const float ring_bottom = node.box.y + node.box.height - ring_center;
    const float ring_left = node.box.x + ring_center;
    const float ring_right = node.box.x + node.box.width - ring_center;
    struct Slot {
        int position;
        float x;
        float y;
        bool vertical;
    };
    const std::array<Slot, 12> slots{{
        {2, node.box.x + third_w * 0.5f, ring_bottom, false},
        {1, node.box.x + third_w * 1.5f, ring_bottom, false},
        {12, node.box.x + third_w * 2.5f, ring_bottom, false},
        {3, ring_left, node.box.y + third_h * 2.5f, true},
        {4, ring_left, node.box.y + third_h * 1.5f, true},
        {5, ring_left, node.box.y + third_h * 0.5f, true},
        {6, node.box.x + third_w * 0.5f, ring_top, false},
        {7, node.box.x + third_w * 1.5f, ring_top, false},
        {8, node.box.x + third_w * 2.5f, ring_top, false},
        {9, ring_right, node.box.y + third_h * 0.5f, true},
        {10, ring_right, node.box.y + third_h * 1.5f, true},
        {11, ring_right, node.box.y + third_h * 2.5f, true},
    }};
    for (const Slot &slot : slots) {
        // 竖排位只有 44px 高：取前 3 个字（月将全名 / 天将 + 地支）。
        std::string label = ring_label(slot.position);
        if (slot.vertical) {
            label = qimen::utf8::prefix(label, 3);
        }
        result = slot.vertical ? ring_text.draw_vertical(label, slot.x, slot.y)
                               : ring_text.draw(label, slot.x, slot.y);
        if (result != LIBLIUI_RESULT_OK) {
            return result;
        }
    }
    return LIBLIUI_RESULT_OK;
}

// 移星换斗缩略图：节点 id 末尾是 rotation（1–7），按旋转后的来源画九星 + 八门。
libliui_result draw_mini_chart(libliui_core_canvas *canvas,
                               const xun::SolvedNode &node,
                               const ui::Theme &theme,
                               const qimen::ChartData &chart) {
    const std::size_t dot = node.id.rfind('.');
    const int rotation =
        dot == std::string::npos
            ? 0
            : std::atoi(node.id.substr(dot + 1).c_str());
    const qimen::ChartData rotated = palette::rotated_chart(chart, rotation);

    const auto surface = theme.color(ui::ThemeColor::surface);
    const auto line = theme.color(ui::ThemeColor::line);
    auto text_style =
        ui::text_style(theme, ui::TextRole::micro, ui::ThemeColor::text);
    if (!surface || !line || !text_style) {
        return LIBLIUI_RESULT_INTERNAL;
    }
    text_style->size = 8.0f;
    const libliui_rect box = rect_of(node);
    libliui_result result = libliui_core_canvas_fill_rect(
        canvas, box, to_c(*surface), std::max(0.0f, node.style.radius));
    if (result != LIBLIUI_RESULT_OK) {
        return result;
    }
    CenteredText text;
    text.canvas = canvas;
    text.style = to_c_text_style(*text_style);
    libliui_core_text_metrics metrics{};
    metrics.struct_size = sizeof(metrics);
    if (libliui_core_canvas_text_metrics(canvas, &text.style, &metrics) ==
        LIBLIUI_RESULT_OK) {
        text.baseline_offset = (metrics.ascent - metrics.descent) * 0.5f;
    }
    const float cell_w = box.width / 3.0f;
    const float cell_h = box.height / 3.0f;
    for (std::size_t position = 0; position < palette::palace_grid.size();
         ++position) {
        const int number = palette::palace_grid[position];
        if (number == 5) {
            continue;
        }
        const qimen::PalaceData &palace = rotated[number];
        const float x = box.x + static_cast<float>(position % 3) * cell_w;
        const float y = box.y + static_cast<float>(position / 3) * cell_h;
        result = text.draw(palace.star.value_or("") + palace.gate.value_or(""),
                           x + cell_w * 0.5f, y + cell_h * 0.5f);
        if (result != LIBLIUI_RESULT_OK) {
            return result;
        }
    }
    const libliui_color line_color = to_c(*line);
    for (int at = 1; at < 3; ++at) {
        result = libliui_core_canvas_fill_rect(
            canvas,
            libliui_rect{box.x + cell_w * static_cast<float>(at) - 0.5f, box.y,
                         1.0f, box.height},
            line_color, 0.0f);
        if (result != LIBLIUI_RESULT_OK) {
            return result;
        }
        result = libliui_core_canvas_fill_rect(
            canvas,
            libliui_rect{box.x, box.y + cell_h * static_cast<float>(at) - 0.5f,
                         box.width, 1.0f},
            line_color, 0.0f);
        if (result != LIBLIUI_RESULT_OK) {
            return result;
        }
    }
    if (node.style.border && node.style.border_width > 0.0f) {
        result = libliui_core_canvas_stroke_rect(
            canvas, box, to_c(*node.style.border), node.style.radius,
            node.style.border_width);
    }
    return result;
}

// 山向副盘缩略图：3×3 小盘，每宫只放九星 + 八门两个字（56px 的格子放不下更多）。
// 节点 id 末尾是副盘索引。
libliui_result draw_mini_board(libliui_core_canvas *canvas,
                               const xun::SolvedNode &node,
                               const ui::Theme &theme, const ViewState &view) {
    const std::size_t dot = node.id.rfind('.');
    const int index =
        dot == std::string::npos
            ? -1
            : std::atoi(node.id.substr(dot + 1).c_str());
    if (index < 0 || static_cast<std::size_t>(index) >= view.subcharts.size()) {
        return LIBLIUI_RESULT_UNSUPPORTED;
    }
    const qimen::ShanXiangItem &item =
        view.subcharts[static_cast<std::size_t>(index)];

    const auto surface = theme.color(ui::ThemeColor::surface);
    const auto line = theme.color(ui::ThemeColor::line);
    auto text_style =
        ui::text_style(theme, ui::TextRole::micro, ui::ThemeColor::text);
    auto dim_style =
        ui::text_style(theme, ui::TextRole::micro, ui::ThemeColor::text_dim);
    if (!surface || !line || !text_style || !dim_style) {
        return LIBLIUI_RESULT_INTERNAL;
    }
    text_style->size = 8.0f;
    dim_style->size = 8.0f;
    const libliui_rect box = rect_of(node);
    libliui_result result = libliui_core_canvas_fill_rect(
        canvas, box, to_c(*surface), std::max(0.0f, node.style.radius));
    if (result != LIBLIUI_RESULT_OK) {
        return result;
    }

    const float cell_w = box.width / 3.0f;
    const float cell_h = box.height / 3.0f;
    for (int number = 1; number <= 9; ++number) {
        if (number == 5) {
            continue;
        }
        const std::size_t slot = static_cast<std::size_t>(number - 1);
        std::size_t position = 0;
        for (; position < palette::palace_grid.size(); ++position) {
            if (palette::palace_grid[position] == number) {
                break;
            }
        }
        const float x = box.x + static_cast<float>(position % 3) * cell_w;
        const float y = box.y + static_cast<float>(position / 3) * cell_h;
        const qimen::ShanXiangPalace &palace =
            item.palaces[static_cast<std::size_t>(number)];
        const bool kong = item.kong_palaces[static_cast<std::size_t>(number)];

        const auto make_text = [&](const core::TextStyle &style) {
            CenteredText text;
            text.canvas = canvas;
            text.style = to_c_text_style(style);
            libliui_core_text_metrics metrics{};
            metrics.struct_size = sizeof(metrics);
            if (libliui_core_canvas_text_metrics(canvas, &text.style,
                                                &metrics) == LIBLIUI_RESULT_OK) {
                text.baseline_offset = (metrics.ascent - metrics.descent) * 0.5f;
            }
            return text;
        };
        const CenteredText strong = make_text(*text_style);
        const CenteredText dim = make_text(*dim_style);
        const CenteredText &first = kong ? dim : strong;
        result = first.draw(palace.xing + palace.men, x + cell_w * 0.5f,
                            y + cell_h * 0.5f);
        if (result != LIBLIUI_RESULT_OK) {
            return result;
        }
    }

    const libliui_color line_color = to_c(*line);
    for (int at = 1; at < 3; ++at) {
        // 用 1px 填充而不是 draw_hairline：后者对零宽 / 零高的 rect 语义不明。
        result = libliui_core_canvas_fill_rect(
            canvas,
            libliui_rect{box.x + cell_w * static_cast<float>(at) - 0.5f,
                         box.y, 1.0f, box.height},
            line_color, 0.0f);
        if (result != LIBLIUI_RESULT_OK) {
            return result;
        }
        result = libliui_core_canvas_fill_rect(
            canvas,
            libliui_rect{box.x,
                         box.y + cell_h * static_cast<float>(at) - 0.5f,
                         box.width, 1.0f},
            line_color, 0.0f);
        if (result != LIBLIUI_RESULT_OK) {
            return result;
        }
    }
    if (node.style.border && node.style.border_width > 0.0f) {
        result = libliui_core_canvas_stroke_rect(
            canvas, box, to_c(*node.style.border), node.style.radius,
            node.style.border_width);
    }
    return result;
}

} // namespace

void register_leaves(xun::DrawResources &resources, const ui::Theme &theme,
                     const qimen::ChartData &chart, const ViewState &view) {
    resources.ui.set_theme(&theme);
    (void)resources.ui.add(
        "button",
        [&view](ui::Canvas &canvas,
                const xun::SolvedNode &node) -> libliui_result {
            ui::ButtonState state = ui::ButtonState::none;
            if (view.hovered_id == node.id) {
                state = state | ui::ButtonState::hovered;
            }
            if (view.pressed_id == node.id) {
                state = state | ui::ButtonState::pressed;
            }
            const ui::ButtonDesc desc{
                .label = node.text_content,
                .kind = ui::ButtonKind::secondary,
                .state = state,
                .height = node.box.height,
            };
            const auto result = ui::draw_button(
                canvas,
                core::Rect{node.box.x, node.box.y, node.box.width,
                           node.box.height},
                desc);
            return result ? LIBLIUI_RESULT_OK : result.error().code;
        });
    (void)resources.ui.add(
        "chip",
        [&view](ui::Canvas &canvas,
                const xun::SolvedNode &node) -> libliui_result {
            ui::ChipState state = ui::ChipState::none;
            if (view.hovered_id == node.id) {
                state = state | ui::ChipState::hovered;
            }
            if (view.pressed_id == node.id) {
                state = state | ui::ChipState::pressed;
            }
            const ui::ChipDesc desc{
                .label = node.text_content,
                .state = state,
                .selected = false,
                .height = node.box.height,
            };
            const auto result = ui::draw_chip(
                canvas,
                core::Rect{node.box.x, node.box.y, node.box.width,
                           node.box.height},
                desc);
            return result ? LIBLIUI_RESULT_OK : result.error().code;
        });
    (void)resources.leaves.add(
        "ypq.hairline",
        [&theme](libliui_core_canvas *canvas,
                 const xun::SolvedNode &node) -> libliui_result {
            return draw_hairline(canvas, node, theme);
        });
    (void)resources.leaves.add(
        "ypq.card",
        [&theme](libliui_core_canvas *canvas,
                 const xun::SolvedNode &node) -> libliui_result {
            return draw_card(canvas, node, theme);
        });
    (void)resources.leaves.add(
        "ypq.nav.indicator",
        [&theme](libliui_core_canvas *canvas,
                 const xun::SolvedNode &node) -> libliui_result {
            return draw_nav_indicator(canvas, node, theme);
        });
    (void)resources.leaves.add(
        "ypq.ring",
        [&theme](libliui_core_canvas *canvas,
                 const xun::SolvedNode &node) -> libliui_result {
            return draw_ring(canvas, node, theme);
        });
    (void)resources.leaves.add(
        "ypq.swatch",
        [](libliui_core_canvas *canvas,
           const xun::SolvedNode &node) -> libliui_result {
            return draw_swatch(canvas, node);
        });
    (void)resources.leaves.add(
        "ypq.scrim",
        [&theme](libliui_core_canvas *canvas,
                 const xun::SolvedNode &node) -> libliui_result {
            return draw_scrim(canvas, node, theme);
        });
    (void)resources.leaves.add(
        "ypq.fx",
        [](libliui_core_canvas *canvas,
           const xun::SolvedNode &node) -> libliui_result {
            return draw_fx(canvas, node);
        });
    (void)resources.leaves.add(
        "ypq.nav.bg",
        [&theme, &view](libliui_core_canvas *canvas,
                        const xun::SolvedNode &node) -> libliui_result {
            return draw_nav_background(canvas, node, theme, view);
        });
    (void)resources.leaves.add(
        "ypq.board.fade",
        [&theme](libliui_core_canvas *canvas,
                 const xun::SolvedNode &node) -> libliui_result {
            return draw_board_fade(canvas, node, theme);
        });
    (void)resources.leaves.add(
        "ypq.mini_chart",
        [&theme, &chart](libliui_core_canvas *canvas,
                         const xun::SolvedNode &node) -> libliui_result {
            return draw_mini_chart(canvas, node, theme, chart);
        });
    (void)resources.leaves.add(
        "ypq.mini_board",
        [&theme, &view](libliui_core_canvas *canvas,
                        const xun::SolvedNode &node) -> libliui_result {
            return draw_mini_board(canvas, node, theme, view);
        });
    (void)resources.leaves.add(
        "ypq.board.marks",
        [&theme, &chart, &view](libliui_core_canvas *canvas,
                                const xun::SolvedNode &node) -> libliui_result {
            return draw_board_marks(canvas, node, theme, chart, view);
        });
}

} // namespace yinpanqimen
