#include "leaves.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "libliui/ui/canvas.hpp"
#include "libliui/ui/button.hpp"
#include "libliui/ui/chip.hpp"

#include <qimen/constants/names.h>
#include <qimen/constants/sihai.h>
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

libliui_shadow to_c_shadow(const core::Shadow &shadow) {
    return libliui_shadow{
        .struct_size = sizeof(libliui_shadow),
        .color = to_c(shadow.color),
        .offset_x = shadow.offset_x,
        .offset_y = shadow.offset_y,
        .blur = shadow.blur,
    };
}

core::Shadow board_text_shadow(float blur, float alpha = 0.28f) {
    return core::Shadow{
        .color = core::Color{0.0f, 0.0f, 0.0f, alpha},
        .offset_x = 0.0f,
        .offset_y = 0.0f,
        .blur = blur,
    };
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

// 左栏盘型图标：20 单位网格线稿（形状参照 Qt 版，用 Canvas 基本图元拼）。
libliui_result draw_pan_icon(libliui_core_canvas *canvas,
                             const xun::SolvedNode &node,
                             const ui::Theme &theme, qimen::PanType type) {
    if (canvas == nullptr) {
        return LIBLIUI_RESULT_INVALID_ARGUMENT;
    }
    std::optional<core::Color> color;
    if (node.style.text) {
        color = node.style.text->color;
    } else if (node.style.fill) {
        color = node.style.fill;
    }
    if (!color) {
        const auto fallback = theme.color(ui::ThemeColor::text_dim);
        if (!fallback) {
            return LIBLIUI_RESULT_INTERNAL;
        }
        color = *fallback;
    }
    const libliui_color ink = to_c(*color, node.style.opacity);
    const float size = std::min(node.box.width, node.box.height);
    if (size <= 0.0f) {
        return LIBLIUI_RESULT_OK;
    }
    const float scale = size / 20.0f;
    const float ox = node.box.x + (node.box.width - size) * 0.5f;
    const float oy = node.box.y + (node.box.height - size) * 0.5f;
    const float thickness = std::max(1.0f, 1.5f * scale);
    const auto px = [&](float value) { return ox + value * scale; };
    const auto py = [&](float value) { return oy + value * scale; };
    const auto segment = [&](float x1, float y1, float x2, float y2) {
        const float dx = (x2 - x1) * scale;
        const float dy = (y2 - y1) * scale;
        const float length = std::sqrt(dx * dx + dy * dy);
        return libliui_core_canvas_fill_rect_rotated(
            canvas,
            libliui_rect{px((x1 + x2) * 0.5f) - length * 0.5f,
                         py((y1 + y2) * 0.5f) - thickness * 0.5f, length,
                         thickness},
            ink, thickness * 0.5f, std::atan2(dy, dx));
    };
    const auto dot = [&](float cx, float cy, float radius) {
        const float diameter = radius * 2.0f * scale;
        return libliui_core_canvas_fill_rect(
            canvas, libliui_rect{px(cx) - diameter * 0.5f,
                                 py(cy) - diameter * 0.5f, diameter, diameter},
            ink, diameter * 0.5f);
    };
    const auto ring = [&](float cx, float cy, float rx, float ry) {
        return libliui_core_canvas_draw_arc(
            canvas,
            libliui_rect{px(cx) - rx * scale, py(cy) - ry * scale,
                         rx * 2.0f * scale, ry * 2.0f * scale},
            thickness, 0.0f, 6.2831853f, ink);
    };
    libliui_result result = LIBLIUI_RESULT_OK;
    const auto segments =
        [&](std::initializer_list<std::array<float, 4>> list) {
            for (const auto &s : list) {
                const libliui_result drawn = segment(s[0], s[1], s[2], s[3]);
                if (drawn != LIBLIUI_RESULT_OK) {
                    return drawn;
                }
            }
            return LIBLIUI_RESULT_OK;
        };
    switch (type) {
    case qimen::PanType::Shi:
        result = ring(10.0f, 10.0f, 6.5f, 6.5f);
        if (result == LIBLIUI_RESULT_OK) {
            result = segments({{10.0f, 10.0f, 10.0f, 6.4f},
                               {10.0f, 10.0f, 13.1f, 11.4f}});
        }
        if (result == LIBLIUI_RESULT_OK) {
            result = dot(10.0f, 10.0f, 1.1f);
        }
        return result;
    case qimen::PanType::Ke:
        return segments({{5.2f, 4.0f, 14.8f, 4.0f},
                         {5.2f, 16.0f, 14.8f, 16.0f},
                         {5.8f, 4.6f, 10.0f, 10.0f},
                         {10.0f, 10.0f, 5.8f, 15.4f},
                         {14.2f, 4.6f, 10.0f, 10.0f},
                         {10.0f, 10.0f, 14.2f, 15.4f}});
    case qimen::PanType::Xin:
        result = libliui_core_canvas_stroke_rect(
            canvas, libliui_rect{px(4.0f), py(4.0f), 12.0f * scale,
                                 12.0f * scale},
            ink, 2.6f * scale, thickness);
        if (result == LIBLIUI_RESULT_OK) {
            result = segments({{4.0f, 10.0f, 16.0f, 10.0f},
                               {10.0f, 4.0f, 10.0f, 16.0f}});
        }
        if (result == LIBLIUI_RESULT_OK) {
            result = dot(10.0f, 10.0f, 1.2f);
        }
        return result;
    case qimen::PanType::ShanXiang:
        return segments({{3.0f, 16.0f, 7.4f, 6.6f},
                         {7.4f, 6.6f, 10.8f, 11.0f},
                         {10.8f, 11.0f, 13.2f, 7.4f},
                         {13.2f, 7.4f, 17.0f, 16.0f},
                         {4.6f, 16.0f, 15.4f, 16.0f}});
    case qimen::PanType::ChuanRen:
        result = segments({{4.0f, 5.4f, 16.0f, 5.4f},
                           {4.0f, 14.6f, 16.0f, 14.6f}});
        if (result == LIBLIUI_RESULT_OK) {
            result = ring(10.0f, 10.0f, 2.2f, 2.2f);
        }
        return result;
    case qimen::PanType::MingLi:
        result = ring(10.0f, 5.6f, 2.2f, 2.2f);
        if (result == LIBLIUI_RESULT_OK) {
            result = libliui_core_canvas_draw_arc(
                canvas,
                libliui_rect{px(4.6f), py(9.6f), 10.8f * scale, 10.0f * scale},
                thickness, -1.134464f, 2.268928f, ink);
        }
        return result;
    }
    return LIBLIUI_RESULT_OK;
}

libliui_result draw_ring(libliui_core_canvas *canvas,
                         const xun::SolvedNode &node, const ui::Theme &theme) {
    std::optional<core::Color> color = theme.custom_color("sihai.kong");
    if (!color) {
        if (const auto fallback = theme.color(ui::ThemeColor::text_dim)) {
            color = *fallback;
        }
    }
    if (!color) {
        return LIBLIUI_RESULT_INTERNAL;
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
    std::optional<core::Shadow> shadow;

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
        if (shadow) {
            const libliui_shadow c_shadow = to_c_shadow(*shadow);
            return libliui_core_canvas_draw_text_shadow(
                canvas, cx - width * 0.5f, cy + baseline_offset, text.data(),
                static_cast<std::uint32_t>(text.size()), &style, &c_shadow);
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
        std::optional<libliui_shadow> c_shadow;
        if (shadow) {
            c_shadow = to_c_shadow(*shadow);
        }
        for (std::size_t index = 0; index < count; ++index) {
            const std::string ch = qimen::utf8::at_str(text, index);
            float width = 0.0f;
            const libliui_result measured = libliui_core_canvas_measure_text(
                canvas, ch.data(), static_cast<std::uint32_t>(ch.size()),
                &style, &width);
            if (measured != LIBLIUI_RESULT_OK) {
                return measured;
            }
            const libliui_result result =
                c_shadow ? libliui_core_canvas_draw_text_shadow(
                               canvas, cx - width * 0.5f, baseline, ch.data(),
                               static_cast<std::uint32_t>(ch.size()), &style,
                               &*c_shadow)
                         : libliui_core_canvas_draw_text(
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

// 长生注音：节点 box 铺满槽位，文字按当前天盘/地盘干的绝对字宽取中心；
// 不占布局高度，也不依赖构建时的估算宽度。
libliui_result draw_palace_stage(libliui_core_canvas *canvas,
                                 const xun::SolvedNode &node,
                                 const ui::Theme &theme,
                                 const qimen::ChartData &chart,
                                 const ViewState &view) {
    if (node.text_content.empty() || !node.style.text) {
        return LIBLIUI_RESULT_OK;
    }
    const libliui_text_style style = to_c_text_style(*node.style.text);
    float stage_width = 0.0f;
    libliui_result result = libliui_core_canvas_measure_text(
        canvas, node.text_content.data(),
        static_cast<std::uint32_t>(node.text_content.size()), &style,
        &stage_width);
    if (result != LIBLIUI_RESULT_OK) {
        return result;
    }

    // id: [board.prev.board.]board.palace.<N>.(heaven|earth).stage
    const std::size_t palace_at = node.id.find("palace.");
    int number = 0;
    if (palace_at != std::string::npos) {
        number = std::atoi(node.id.c_str() + palace_at + 7);
    }
    float stem_width = node.box.width;
    bool earth = node.id.ends_with(".earth.stage");
    if (number >= 1 && number <= 9) {
        const qimen::PalaceData &palace = chart[number];
        const std::string &text =
            earth ? palace.earth_stem.value_or("")
                  : palace.heaven_stem.value_or("");
        if (!text.empty()) {
            const float stem_scale =
                view.compact() && !view.mini ? 0.9f : 1.0f;
            const auto bare =
                ui::text_style(theme, ui::TextRole::display,
                               ui::ThemeColor::text);
            if (bare) {
                libliui_text_style glyph_style = to_c_text_style(*bare);
                glyph_style.size *= stem_scale;
                stem_width = 0.0f;
                const std::size_t count = qimen::utf8::count(text);
                for (std::size_t index = 0; index < count; ++index) {
                    const std::string ch = qimen::utf8::at_str(text, index);
                    float glyph_width = 0.0f;
                    result = libliui_core_canvas_measure_text(
                        canvas, ch.data(),
                        static_cast<std::uint32_t>(ch.size()), &glyph_style,
                        &glyph_width);
                    if (result != LIBLIUI_RESULT_OK) {
                        return result;
                    }
                    stem_width += glyph_width;
                    if (index > 0) {
                        stem_width += 2.0f;
                    }
                }
            }
        }
    }
    const float center =
        node.box.x + (number >= 1 && number <= 9 ? stem_width * 0.5f
                                                 : node.box.width * 0.5f);
    if (node.style.text->shadow.color.a > 0.0f) {
        const libliui_shadow c_shadow =
            to_c_shadow(node.style.text->shadow);
        return libliui_core_canvas_draw_text_shadow(
            canvas, center - stage_width * 0.5f, node.box.y - 2.0f,
            node.text_content.data(),
            static_cast<std::uint32_t>(node.text_content.size()), &style,
            &c_shadow);
    }
    return libliui_core_canvas_draw_text(
        canvas, center - stage_width * 0.5f, node.box.y - 2.0f,
        node.text_content.data(),
        static_cast<std::uint32_t>(node.text_content.size()), &style);
}


std::optional<core::Color> hidden_stem_color(const ui::Theme &theme,
                                             qimen::SiHai state) {
    const char *name = nullptr;
    switch (state) {
    case qimen::SiHai::Xing:
        name = "sihai.xing";
        break;
    case qimen::SiHai::Mu:
        name = "sihai.mu";
        break;
    case qimen::SiHai::XingMu:
        name = "sihai.xingmu";
        break;
    case qimen::SiHai::Po:
        name = "sihai.po";
        break;
    case qimen::SiHai::Kong:
        name = "sihai.kong";
        break;
    case qimen::SiHai::Ma:
        name = "sihai.ma";
        break;
    case qimen::SiHai::None:
        break;
    }
    if (name != nullptr) {
        if (const auto custom = theme.custom_color(name)) {
            return *custom;
        }
    }
    if (const auto text = theme.color(ui::ThemeColor::text)) {
        return *text;
    }
    return std::nullopt;
}

libliui_result draw_board_frame(libliui_core_canvas *canvas,
                                const xun::SolvedNode &node,
                                const ui::Theme &theme,
                                const qimen::ChartData &chart,
                                const ViewState &view) {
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
    const float width = node.box.width - band * 2.0f;
    const float height = node.box.height - band * 2.0f;
    if (width <= 0.0f || height <= 0.0f) {
        return LIBLIUI_RESULT_OK;
    }
    const auto black = theme.color(ui::ThemeColor::text);
    if (!black) {
        return LIBLIUI_RESULT_INTERNAL;
    }
    return libliui_core_canvas_stroke_rect(
        canvas,
        libliui_rect{node.box.x + band, node.box.y + band, width, height},
        to_c(*black), 0.0f, 2.0f);
}

libliui_result draw_board_marks(libliui_core_canvas *canvas,
                                const xun::SolvedNode &node,
                                const ui::Theme &theme,
                                const qimen::ChartData &chart,
                                const ViewState &view) {
    const bool has_ring =
        !view.mini &&
        (chart.chuan_ren.has_value() || view.ring_mode != RingMode::none);
    const float inner = palette::board_has_wide_hidden(chart)
                            ? (view.mini ? palette::kBoardBandMiniWide
                                         : palette::kBoardBandWide)
                            : palette::kBoardBand;
    const float band =
        view.mini ? inner
        : view.compact() ? 0.0f
                         : (has_ring
                                ? std::max(inner, palette::kBoardRingBand)
                                : inner);
    const float gap = palette::kBoardGap;
    const float grid_w = node.box.width - band * 2.0f;
    const float grid_h = node.box.height - band * 2.0f;
    if (grid_w <= 0.0f || grid_h <= 0.0f) {
        return LIBLIUI_RESULT_OK;
    }
    const float cell_w = (grid_w - gap * 2.0f) / 3.0f;
    const float cell_h = (grid_h - gap * 2.0f) / 3.0f;

    // 盘外带不铺独立底色：与 Qt 一样，环带直接落在盘区底色上。
    // 外圈开关只改变文字层与宫格占用，不能出现淡色外圈底板。

    auto hidden_style =
        ui::text_style(theme, ui::TextRole::heading, ui::ThemeColor::text);
    auto ring_style =
        ui::text_style(theme, ui::TextRole::heading, ui::ThemeColor::text_dim);
    auto horse_style = ui::text_style(
        theme,
        view.mini ? ui::TextRole::heading : ui::TextRole::body,
        ui::ThemeColor::danger);
    // 外圈文字色：玄女金、穿壬主题色、其余默认弱色（按 Qt 口径）。
    const ui::ThemeColor ring_color =
        chart.chuan_ren.has_value()
            ? ui::ThemeColor::accent
            : (view.ring_mode == RingMode::xuannv ? ui::ThemeColor::metal
                                                  : ui::ThemeColor::text_dim);
    auto ring_main_style =
        ui::text_style(theme, ui::TextRole::heading, ring_color);
    if (!hidden_style || !ring_style || !horse_style || !ring_main_style) {
        return LIBLIUI_RESULT_INTERNAL;
    }
    hidden_style->shadow = board_text_shadow(4.0f, 0.26f);
    ring_style->shadow = board_text_shadow(2.0f, 0.16f);
    horse_style->shadow = board_text_shadow(4.0f, 0.26f);
    ring_main_style->shadow = board_text_shadow(2.0f, 0.16f);

    const auto make_text = [&](const core::TextStyle &style) {
        CenteredText text;
        text.canvas = canvas;
        text.style = to_c_text_style(style);
        if (style.shadow.color.a > 0.0f) {
            text.shadow = style.shadow;
        }
        libliui_core_text_metrics metrics{};
        metrics.struct_size = sizeof(metrics);
        if (libliui_core_canvas_text_metrics(canvas, &text.style, &metrics) ==
            LIBLIUI_RESULT_OK) {
            text.baseline_offset = (metrics.ascent - metrics.descent) * 0.5f;
        }
        return text;
    };
    core::TextStyle horse_base = *horse_style;
    if (const auto ma = theme.custom_color("sihai.ma")) {
        horse_base.color = *ma;
    }
    const CenteredText horse = make_text(horse_base);
    const CenteredText ring_main = make_text(*ring_main_style);
    float ring_line_height = ring_style->size * 1.2f;
    {
        const libliui_text_style c_style = to_c_text_style(*ring_style);
        libliui_core_text_metrics metrics{};
        metrics.struct_size = sizeof(metrics);
        if (libliui_core_canvas_text_metrics(canvas, &c_style, &metrics) ==
            LIBLIUI_RESULT_OK) {
            ring_line_height = metrics.line_height;
        }
    }

    const auto column_center = [&](int column) {
        return node.box.x + band + (static_cast<float>(column) + 0.5f) * cell_w +
               static_cast<float>(column) * gap;
    };
    const auto row_center = [&](int row) {
        return node.box.y + band + (static_cast<float>(row) + 0.5f) * cell_h +
               static_cast<float>(row) * gap;
    };
    // 暗干紧贴宫格外框，外圈文字再叠在阴干外侧；两者共用一条盘外带。
    const float grid_left = node.box.x + band;
    const float grid_top = node.box.y + band;
    const float grid_right = node.box.x + node.box.width - band;
    const float grid_bottom = node.box.y + node.box.height - band;
    const float inner_center = band - inner * 0.5f;
    const float left = node.box.x + inner_center;
    const float right = node.box.x + node.box.width - inner_center;
    const float top = node.box.y + inner_center;
    const float bottom = node.box.y + node.box.height - inner_center;

    // 暗干：上=离9、下=坎1、左=巽4/震3/艮8、右=坤2/兑7/乾6。
    const auto hidden = [&](int palace) {
        return chart.hidden_stems[static_cast<std::size_t>(palace - 1)];
    };
    float hidden_line_height = hidden_style->size * 1.2f;
    {
        const libliui_text_style c_style = to_c_text_style(*hidden_style);
        libliui_core_text_metrics metrics{};
        metrics.struct_size = sizeof(metrics);
        if (libliui_core_canvas_text_metrics(canvas, &c_style, &metrics) ==
            LIBLIUI_RESULT_OK) {
            hidden_line_height = metrics.line_height;
        }
    }
    const auto hidden_width = [&](int palace) {
        const std::string &stem = hidden(palace);
        const libliui_text_style c_style = to_c_text_style(*hidden_style);
        float total = 0.0f;
        const std::size_t count = qimen::utf8::count(stem);
        for (std::size_t index = 0; index < count; ++index) {
            const std::string ch = qimen::utf8::at_str(stem, index);
            float width = 0.0f;
            if (libliui_core_canvas_measure_text(
                    canvas, ch.data(),
                    static_cast<std::uint32_t>(ch.size()), &c_style,
                    &width) == LIBLIUI_RESULT_OK) {
                total += width;
            }
        }
        return total;
    };
    // 暗干按字着四害色（无四害用正文色），并与暗干带一起放大。
    const auto draw_hidden = [&](int palace, float x, float y) {
        const std::string &text = hidden(palace);
        if (text.empty()) {
            return LIBLIUI_RESULT_OK;
        }
        struct Piece {
            std::string ch;
            CenteredText text;
            float width = 0.0f;
        };
        std::vector<Piece> pieces;
        float total = 0.0f;
        const std::size_t count = qimen::utf8::count(text);
        for (std::size_t index = 0; index < count; ++index) {
            const std::string ch = qimen::utf8::at_str(text, index);
            core::TextStyle style = *hidden_style;
            if (const auto color = hidden_stem_color(
                    theme, qimen::sihai::for_hidden_stem(palace, ch))) {
                style.color = *color;
            }
            Piece piece{ch, make_text(style), 0.0f};
            if (libliui_core_canvas_measure_text(
                    canvas, piece.ch.data(),
                    static_cast<std::uint32_t>(piece.ch.size()),
                    &piece.text.style, &piece.width) != LIBLIUI_RESULT_OK) {
                return LIBLIUI_RESULT_INTERNAL;
            }
            total += piece.width;
            pieces.push_back(std::move(piece));
        }
        float cursor = x - total * 0.5f;
        for (const Piece &piece : pieces) {
            const libliui_result result =
                piece.text.draw(piece.ch, cursor + piece.width * 0.5f, y);
            if (result != LIBLIUI_RESULT_OK) {
                return result;
            }
            cursor += piece.width;
        }
        return LIBLIUI_RESULT_OK;
    };
    // 暗干统一离九宫格外框 5px：单字与双字寄干同侧边缘对齐。
    constexpr float kHiddenOuterGap = 5.0f;
    constexpr float kRingHiddenGap = 3.0f;
    const float top_y = grid_top - kHiddenOuterGap - hidden_line_height * 0.5f;
    const float bottom_y =
        grid_bottom + kHiddenOuterGap + hidden_line_height * 0.5f;
    libliui_result result = draw_hidden(9, column_center(1), top_y);
    if (result != LIBLIUI_RESULT_OK) {
        return result;
    }
    result = draw_hidden(1, column_center(1), bottom_y);
    if (result != LIBLIUI_RESULT_OK) {
        return result;
    }
    const std::array<int, 3> left_palaces{4, 3, 8};
    const std::array<int, 3> right_palaces{2, 7, 6};
    for (int row = 0; row < 3; ++row) {
        const int lp = left_palaces[static_cast<std::size_t>(row)];
        const int rp = right_palaces[static_cast<std::size_t>(row)];
        const float lx = grid_left - kHiddenOuterGap -
                         hidden_width(lp) * 0.5f;
        const float rx = grid_right + kHiddenOuterGap +
                         hidden_width(rp) * 0.5f;
        result = draw_hidden(lp, lx, row_center(row));
        if (result != LIBLIUI_RESULT_OK) {
            return result;
        }
        result = draw_hidden(rp, rx, row_center(row));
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
    // 外圈文字在阴干外侧再留 3px，和阴干共用盘外带，不单独占环带。
    const float ring_glyph_half = ring_style->size * 0.5f;
    float max_left_hidden = 0.0f;
    float max_right_hidden = 0.0f;
    for (int palace : {4, 3, 8}) {
        max_left_hidden =
            std::max(max_left_hidden, hidden_width(palace));
    }
    for (int palace : {2, 7, 6}) {
        max_right_hidden =
            std::max(max_right_hidden, hidden_width(palace));
    }
    const float ring_top = grid_top - kHiddenOuterGap - hidden_line_height -
                           kRingHiddenGap - ring_line_height * 0.5f;
    const float ring_bottom = grid_bottom + kHiddenOuterGap +
                              hidden_line_height + kRingHiddenGap +
                              ring_line_height * 0.5f;
    const float ring_left = grid_left - kHiddenOuterGap - max_left_hidden -
                            kRingHiddenGap - ring_glyph_half;
    const float ring_right = grid_right + kHiddenOuterGap + max_right_hidden +
                             kRingHiddenGap + ring_glyph_half;
    struct Slot {
        int position;
        float x;
        float y;
        bool vertical;
    };
    const std::array<Slot, 12> slots{{
        {2, column_center(0), ring_bottom, false},
        {1, column_center(1), ring_bottom, false},
        {12, column_center(2), ring_bottom, false},
        {3, ring_left, row_center(2), true},
        {4, ring_left, row_center(1), true},
        {5, ring_left, row_center(0), true},
        {6, column_center(0), ring_top, false},
        {7, column_center(1), ring_top, false},
        {8, column_center(2), ring_top, false},
        {9, ring_right, row_center(0), true},
        {10, ring_right, row_center(1), true},
        {11, ring_right, row_center(2), true},
    }};
    const auto draw_piece = [&](const CenteredText &text,
                                const std::string &piece, float left,
                                float baseline) -> libliui_result {
        if (piece.empty()) {
            return LIBLIUI_RESULT_OK;
        }
        return libliui_core_canvas_draw_text(
            canvas, left, baseline, piece.data(),
            static_cast<std::uint32_t>(piece.size()), &text.style);
    };
    const auto measure = [&](const CenteredText &text,
                             const std::string &piece) -> float {
        if (piece.empty()) {
            return 0.0f;
        }
        float width = 0.0f;
        if (libliui_core_canvas_measure_text(
                canvas, piece.data(),
                static_cast<std::uint32_t>(piece.size()), &text.style,
                &width) != LIBLIUI_RESULT_OK) {
            return 0.0f;
        }
        return width;
    };
    for (const Slot &slot : slots) {
        const std::string full = ring_label(slot.position);
        std::string head = full;
        std::string branch;
        std::string duty;
        // 天门地户：月将全名（末字为地支）+ 建除；只给地支按五行着色。
        if (view.ring_mode == RingMode::tianmen && !chart.chuan_ren) {
            const std::string separator = "·";
            const std::size_t split = full.find(separator);
            const std::string jiang =
                split == std::string::npos ? full : full.substr(0, split);
            duty = split == std::string::npos
                       ? std::string{}
                       : full.substr(split + separator.size());
            const std::size_t count = qimen::utf8::count(jiang);
            if (count > 1) {
                head = qimen::utf8::prefix(jiang, count - 1);
                branch = qimen::utf8::at_str(jiang, count - 1);
            } else {
                head = jiang;
            }
        }
        std::optional<CenteredText> branch_text;
        if (!branch.empty()) {
            const auto style = ui::text_style(
                theme, ui::TextRole::heading,
                palette::wuxing_color(qimen::utf8::at_str(branch, 0)));
            if (!style) {
                return LIBLIUI_RESULT_INTERNAL;
            }
            branch_text = make_text(*style);
        }
        const CenteredText &tail = branch_text ? *branch_text : ring_main;
        if (slot.vertical) {
            // 竖排位与外圈带加宽后，月将 + 地支 + 建除共四字同字号排下。
            if (branch.empty()) {
                head = qimen::utf8::prefix(head, 3);
            } else if (qimen::utf8::count(head) > 2) {
                head = qimen::utf8::prefix(head, 2);
            }
            const std::size_t head_chars = qimen::utf8::count(head);
            const std::size_t duty_chars = qimen::utf8::count(duty);
            const float pitch = ring_style->size * 1.08f;
            const std::size_t total =
                head_chars + (branch.empty() ? 0 : 1) + duty_chars;
            float baseline =
                slot.y -
                pitch * (static_cast<float>(total) - 1.0f) * 0.5f +
                ring_main.baseline_offset;
            for (std::size_t at = 0; at < head_chars; ++at) {
                const std::string piece = qimen::utf8::at_str(head, at);
                const float width = measure(ring_main, piece);
                result = draw_piece(ring_main, piece, slot.x - width * 0.5f,
                                    baseline);
                if (result != LIBLIUI_RESULT_OK) {
                    return result;
                }
                baseline += pitch;
            }
            if (!branch.empty()) {
                const float width = measure(tail, branch);
                result = draw_piece(tail, branch, slot.x - width * 0.5f,
                                    baseline);
                if (result != LIBLIUI_RESULT_OK) {
                    return result;
                }
                baseline += pitch;
            }
            for (std::size_t at = 0; at < duty_chars; ++at) {
                const std::string piece = qimen::utf8::at_str(duty, at);
                const float width = measure(ring_main, piece);
                result = draw_piece(ring_main, piece, slot.x - width * 0.5f,
                                    baseline);
                if (result != LIBLIUI_RESULT_OK) {
                    return result;
                }
                baseline += pitch;
            }
            continue;
        }
        const float head_width = measure(ring_main, head);
        const float branch_width = measure(tail, branch);
        const float duty_width = measure(ring_main, duty);
        float left = slot.x - (head_width + branch_width + duty_width) * 0.5f;
        result = draw_piece(ring_main, head, left,
                            slot.y + ring_main.baseline_offset);
        if (result != LIBLIUI_RESULT_OK) {
            return result;
        }
        left += head_width;
        result = draw_piece(tail, branch, left,
                            slot.y + tail.baseline_offset);
        if (result != LIBLIUI_RESULT_OK) {
            return result;
        }
        left += branch_width;
        result = draw_piece(ring_main, duty, left,
                            slot.y + ring_main.baseline_offset);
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

// ---- 静态完整副盘（移星换斗 1–7 / 山向 13 盘共用）----------------------
// 只负责视觉：一个 leaf 画完整的基础盘面，不产生宫位节点、不参与命中。
struct SubBoardCell {
    std::string shen;
    std::string tian;
    std::string di;
    std::string xing;
    std::string men;
    std::string an_gan;
    bool kong = false;
    bool gate_po = false;
};

struct SubBoardData {
    std::array<SubBoardCell, 9> cells;
    std::array<bool, 4> ma{};
};

enum class BoardAnchor { start, center, end };

libliui_result draw_subchart_board(libliui_core_canvas *canvas,
                                   const xun::SolvedNode &node,
                                   const ui::Theme &theme,
                                   const qimen::ChartData &chart,
                                   const ViewState &view) {
    const bool rotation_board =
        node.id.rfind("side.rotation.board.", 0) == 0;
    const bool shanxiang_board =
        node.id.rfind("side.sub.board.", 0) == 0;
    if (!rotation_board && !shanxiang_board) {
        return LIBLIUI_RESULT_UNSUPPORTED;
    }
    const std::size_t dot = node.id.rfind('.');
    const int index = dot == std::string::npos
                          ? -1
                          : std::atoi(node.id.substr(dot + 1).c_str());
    if (index < 0) {
        return LIBLIUI_RESULT_UNSUPPORTED;
    }

    SubBoardData data;
    if (rotation_board) {
        const qimen::ChartData rotated =
            palette::rotated_chart(chart, index);
        for (int g = 1; g <= 9; ++g) {
            const qimen::PalaceData &src = rotated[g];
            SubBoardCell &dst = data.cells[static_cast<std::size_t>(g - 1)];
            dst.shen = src.deity.value_or("");
            dst.tian = src.heaven_stem.value_or("");
            dst.di = src.earth_stem.value_or("");
            dst.xing = src.star.value_or("");
            dst.men = src.gate.value_or("");
            dst.an_gan = rotated.hidden_stems[static_cast<std::size_t>(g - 1)];
            dst.kong = src.is_kong;
            dst.gate_po = src.is_gate_po();
        }
        for (std::size_t at = 0; at < data.ma.size(); ++at) {
            data.ma[at] = !rotated.ma_markers[at].empty();
        }
    } else {
        if (static_cast<std::size_t>(index) >= view.subcharts.size()) {
            return LIBLIUI_RESULT_UNSUPPORTED;
        }
        const qimen::ShanXiangItem &item =
            view.subcharts[static_cast<std::size_t>(index)];
        for (int g = 1; g <= 9; ++g) {
            const qimen::ShanXiangPalace &src =
                item.palaces[static_cast<std::size_t>(g)];
            SubBoardCell &dst = data.cells[static_cast<std::size_t>(g - 1)];
            dst.shen = src.shen;
            dst.tian = src.tian;
            dst.di = src.di;
            dst.xing = src.xing;
            dst.men = src.men;
            dst.an_gan = src.an_gan;
            dst.kong = item.kong_palaces[static_cast<std::size_t>(g)];
            dst.gate_po = src.is_men_po;
        }
        if (!item.ma_str.empty()) {
            int slot = -1;
            if (item.ma_pos_id == "ma1") slot = 0;
            else if (item.ma_pos_id == "ma2") slot = 1;
            else if (item.ma_pos_id == "ma3") slot = 2;
            else if (item.ma_pos_id == "ma4") slot = 3;
            if (slot >= 0) data.ma[static_cast<std::size_t>(slot)] = true;
        }
    }

    const auto surface = theme.color(ui::ThemeColor::surface);
    const auto ink = theme.color(ui::ThemeColor::text);
    if (!surface || !ink) {
        return LIBLIUI_RESULT_INTERNAL;
    }
    const libliui_rect box = rect_of(node);
    if (box.width <= 1.0f || box.height <= 1.0f) {
        return LIBLIUI_RESULT_OK;
    }
    const float scale = box.width / 600.0f;
    // 与主盘一致的盘外带：两字暗干加宽，不使用外圈。
    bool wide_hidden = false;
    for (int g = 1; g <= 9; ++g) {
        if (qimen::utf8::count(data.cells[static_cast<std::size_t>(g - 1)].an_gan) > 1) {
            wide_hidden = true;
            break;
        }
    }
    const float band = (wide_hidden ? 58.0f : 34.0f) * scale;
    const float gap = 2.0f * scale;
    const libliui_rect grid{box.x + band, box.y + band,
                            box.width - band * 2.0f,
                            box.height - band * 2.0f};
    const float cell_w = (grid.width - gap * 2.0f) / 3.0f;
    const float cell_h = (grid.height - gap * 2.0f) / 3.0f;
    if (cell_w <= 0.0f || cell_h <= 0.0f) {
        return LIBLIUI_RESULT_OK;
    }

    libliui_result result = libliui_core_canvas_fill_rect(
        canvas, box, to_c(*surface), std::max(0.0f, node.style.radius));
    if (result != LIBLIUI_RESULT_OK) return result;

    const auto measure = [&](const core::TextStyle &style,
                             const std::string &text, float *width) {
        const libliui_text_style c_style = to_c_text_style(style);
        return libliui_core_canvas_measure_text(
            canvas, text.data(), static_cast<std::uint32_t>(text.size()),
            &c_style, width);
    };
    const auto centered = [&](const core::TextStyle &style) {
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
    const auto draw_chars = [&](const std::string &text,
                                const core::TextStyle &base,
                                float anchor_x, float center_y,
                                BoardAnchor anchor,
                                const std::function<core::Color(std::size_t, const std::string &)> &color_at) -> libliui_result {
        if (text.empty()) return LIBLIUI_RESULT_OK;
        const std::size_t count = qimen::utf8::count(text);
        std::vector<float> widths(count, 0.0f);
        float total = 0.0f;
        for (std::size_t at = 0; at < count; ++at) {
            const std::string ch = qimen::utf8::at_str(text, at);
            core::TextStyle style = base;
            style.color = color_at(at, ch);
            if (measure(style, ch, &widths[at]) != LIBLIUI_RESULT_OK) {
                return LIBLIUI_RESULT_INTERNAL;
            }
            total += widths[at];
        }
        float cursor = anchor_x;
        if (anchor == BoardAnchor::center) cursor -= total * 0.5f;
        else if (anchor == BoardAnchor::end) cursor -= total;
        for (std::size_t at = 0; at < count; ++at) {
            const std::string ch = qimen::utf8::at_str(text, at);
            core::TextStyle style = base;
            style.color = color_at(at, ch);
            const CenteredText glyph = centered(style);
            const libliui_result drawn =
                glyph.draw(ch, cursor + widths[at] * 0.5f, center_y);
            if (drawn != LIBLIUI_RESULT_OK) return drawn;
            cursor += widths[at];
        }
        return LIBLIUI_RESULT_OK;
    };
    const auto state_color = [&](qimen::SiHai state) -> core::Color {
        if (const auto custom = hidden_stem_color(theme, state)) {
            return *custom;
        }
        return *ink;
    };

    // 盘外带与网格：沿用主盘的深浅和几何关系，全部按 600 基准缩放。
    const libliui_color line_color = to_c(*ink);
    const float grid_line = std::max(1.0f, 1.6f * scale);
    result = libliui_core_canvas_stroke_rect(
        canvas, grid, line_color, 0.0f, grid_line);
    if (result != LIBLIUI_RESULT_OK) return result;
    for (int at = 1; at < 3; ++at) {
        result = libliui_core_canvas_fill_rect(
            canvas,
            libliui_rect{grid.x + static_cast<float>(at) * (cell_w + gap) - gap * 0.5f,
                         grid.y, gap, grid.height},
            line_color, 0.0f);
        if (result != LIBLIUI_RESULT_OK) return result;
        result = libliui_core_canvas_fill_rect(
            canvas,
            libliui_rect{grid.x, grid.y + static_cast<float>(at) * (cell_h + gap) - gap * 0.5f,
                         grid.width, gap},
            line_color, 0.0f);
        if (result != LIBLIUI_RESULT_OK) return result;
    }

    auto symbol_style = ui::text_style(theme, ui::TextRole::display,
                                       ui::ThemeColor::text);
    if (!symbol_style) return LIBLIUI_RESULT_INTERNAL;
    symbol_style->size *= scale;
    auto hidden_style = ui::text_style(theme, ui::TextRole::heading,
                                       ui::ThemeColor::text);
    if (!hidden_style) return LIBLIUI_RESULT_INTERNAL;
    hidden_style->size *= scale;
    auto ma_style = ui::text_style(theme, ui::TextRole::body,
                                   ui::ThemeColor::danger);
    if (!ma_style) return LIBLIUI_RESULT_INTERNAL;
    ma_style->size *= scale;
    if (const auto ma_color = theme.custom_color("sihai.ma")) {
        ma_style->color = *ma_color;
    }

    const float pad_x = 8.0f * scale;
    const float pad_y = 4.0f * scale;
    const float symbol_h = symbol_style->size;
    for (std::size_t position = 0; position < palette::palace_grid.size();
         ++position) {
        const int g = palette::palace_grid[position];
        if (g == 5) continue;
        const SubBoardCell &cell =
            data.cells[static_cast<std::size_t>(g - 1)];
        const libliui_rect c{
            grid.x + static_cast<float>(position % 3) * (cell_w + gap),
            grid.y + static_cast<float>(position / 3) * (cell_h + gap),
            cell_w, cell_h};
        const float left = c.x + pad_x;
        const float right = c.x + c.width - pad_x;
        const float top = c.y + pad_y + symbol_h * 0.55f;
        const float middle = c.y + c.height * 0.5f;
        const float bottom = c.y + c.height - pad_y - symbol_h * 0.55f;
        const auto solid = [&](const std::string &text, float x, float y,
                               BoardAnchor anchor,
                               const core::TextStyle &base) -> libliui_result {
            return draw_chars(text, base, x, y, anchor,
                              [&](std::size_t, const std::string &) {
                                  return base.color;
                              });
        };
        result = solid(cell.shen, left, top, BoardAnchor::start,
                       *symbol_style);
        if (result != LIBLIUI_RESULT_OK) return result;
        result = solid(cell.xing, right, middle, BoardAnchor::end,
                       *symbol_style);
        if (result != LIBLIUI_RESULT_OK) return result;
        result = draw_chars(cell.tian, *symbol_style, left, middle,
                            BoardAnchor::start,
                            [&](std::size_t, const std::string &ch) {
                                return state_color(qimen::sihai::for_palace_stem(
                                    g, ch));
                            });
        if (result != LIBLIUI_RESULT_OK) return result;
        result = draw_chars(cell.di, *symbol_style, left, bottom,
                            BoardAnchor::start,
                            [&](std::size_t, const std::string &ch) {
                                return state_color(qimen::sihai::for_palace_stem(
                                    g, ch));
                            });
        if (result != LIBLIUI_RESULT_OK) return result;
        core::TextStyle gate_style = *symbol_style;
        if (cell.gate_po) {
            gate_style.color = state_color(qimen::SiHai::Po);
        }
        result = solid(cell.men, right, bottom, BoardAnchor::end, gate_style);
        if (result != LIBLIUI_RESULT_OK) return result;
        if (cell.kong) {
            if (const auto kong_color = hidden_stem_color(
                    theme, qimen::SiHai::Kong)) {
                const float ring = symbol_h * 0.82f;
                result = libliui_core_canvas_draw_arc(
                    canvas,
                    libliui_rect{right - ring, top - ring * 0.5f, ring, ring},
                    std::max(1.0f, 1.5f * scale), 0.0f, 6.2831853f,
                    to_c(*kong_color));
                if (result != LIBLIUI_RESULT_OK) return result;
            }
        }
    }

    // 暗干：上离9、下坎1、左巽4/震3/艮8、右坤2/兑7/乾6。
    const auto hidden_at = [&](int g, float x, float y, BoardAnchor anchor)
        -> libliui_result {
        const SubBoardCell &cell = data.cells[static_cast<std::size_t>(g - 1)];
        if (cell.an_gan.empty()) return LIBLIUI_RESULT_OK;
        return draw_chars(cell.an_gan, *hidden_style, x, y, anchor,
                          [&](std::size_t, const std::string &ch) {
                              return state_color(
                                  qimen::sihai::for_hidden_stem(g, ch));
                          });
    };
    const float hidden_line = hidden_style->size * 1.2f;
    const float top_hidden = grid.y - 5.0f * scale - hidden_line * 0.5f;
    const float bottom_hidden =
        grid.y + grid.height + 5.0f * scale + hidden_line * 0.5f;
    const auto column_center = [&](int col) {
        return grid.x + static_cast<float>(col) * (cell_w + gap) + cell_w * 0.5f;
    };
    const auto row_center = [&](int row) {
        return grid.y + static_cast<float>(row) * (cell_h + gap) + cell_h * 0.5f;
    };
    result = hidden_at(9, column_center(1), top_hidden, BoardAnchor::center);
    if (result != LIBLIUI_RESULT_OK) return result;
    result = hidden_at(1, column_center(1), bottom_hidden, BoardAnchor::center);
    if (result != LIBLIUI_RESULT_OK) return result;
    const std::array<int, 3> left_palaces{4, 3, 8};
    const std::array<int, 3> right_palaces{2, 7, 6};
    for (int row = 0; row < 3; ++row) {
        const int lp = left_palaces[static_cast<std::size_t>(row)];
        const int rp = right_palaces[static_cast<std::size_t>(row)];
        result = hidden_at(lp, grid.x - 5.0f * scale, row_center(row),
                           BoardAnchor::end);
        if (result != LIBLIUI_RESULT_OK) return result;
        result = hidden_at(rp, grid.x + grid.width + 5.0f * scale,
                           row_center(row), BoardAnchor::start);
        if (result != LIBLIUI_RESULT_OK) return result;
    }

    // 驿马：四角一个「马」字。
    const std::array<std::pair<float, float>, 4> corners{{
        {box.x + band * 0.5f, box.y + band * 0.5f},
        {box.x + box.width - band * 0.5f, box.y + band * 0.5f},
        {box.x + band * 0.5f, box.y + box.height - band * 0.5f},
        {box.x + box.width - band * 0.5f,
         box.y + box.height - band * 0.5f}}};
    for (std::size_t at = 0; at < corners.size(); ++at) {
        if (!data.ma[at]) continue;
        result = draw_chars(
            "马", *ma_style, corners[at].first, corners[at].second,
            BoardAnchor::center,
            [&](std::size_t, const std::string &) {
                return ma_style->color;
            });
        if (result != LIBLIUI_RESULT_OK) return result;
    }

    return LIBLIUI_RESULT_OK;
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
    const auto add_pan_icon = [&resources, &theme](
                                  const char *name, qimen::PanType type) {
        (void)resources.leaves.add(
            name, [&theme, type](libliui_core_canvas *canvas,
                                 const xun::SolvedNode &node)
                      -> libliui_result {
                return draw_pan_icon(canvas, node, theme, type);
            });
    };
    add_pan_icon("ypq.icon.shi", qimen::PanType::Shi);
    add_pan_icon("ypq.icon.ke", qimen::PanType::Ke);
    add_pan_icon("ypq.icon.xin", qimen::PanType::Xin);
    add_pan_icon("ypq.icon.shanxiang", qimen::PanType::ShanXiang);
    add_pan_icon("ypq.icon.chuanren", qimen::PanType::ChuanRen);
    add_pan_icon("ypq.icon.mingli", qimen::PanType::MingLi);
    (void)resources.leaves.add(
        "ypq.ring",
        [&theme](libliui_core_canvas *canvas,
                 const xun::SolvedNode &node) -> libliui_result {
            return draw_ring(canvas, node, theme);
        });
    (void)resources.leaves.add(
        "ypq.palace.stage",
        [&theme, &chart, &view](libliui_core_canvas *canvas,
                                const xun::SolvedNode &node)
            -> libliui_result {
            return draw_palace_stage(canvas, node, theme, chart, view);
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
        "ypq.subchart_board",
        [&theme, &chart, &view](libliui_core_canvas *canvas,
                                const xun::SolvedNode &node) -> libliui_result {
            return draw_subchart_board(canvas, node, theme, chart, view);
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
    (void)resources.leaves.add(
        "ypq.board.frame",
        [&theme, &chart, &view](libliui_core_canvas *canvas,
                                const xun::SolvedNode &node) -> libliui_result {
            return draw_board_frame(canvas, node, theme, chart, view);
        });
}

} // namespace yinpanqimen
