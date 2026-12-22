#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

#include "libliui/ui/theme.hpp"

#include <qimen/constants/names.h>
#include <qimen/engine/chart_data_factory.h>
#include <qimen/types.h>
#include <qimen/utf8.h>

namespace yinpanqimen::palette {

// 显示用映射：只决定"画成什么颜色 / 叫什么名字"，不参与任何计算。

// 单字（天干、地支）→ 五行文字色。返回的是主题语义色，不写死十六进制。
inline libliui::ui::ThemeColor wuxing_color(std::string_view ch) {
    using libliui::ui::ThemeColor;
    if (ch == "甲" || ch == "乙" || ch == "寅" || ch == "卯") {
        return ThemeColor::wood;
    }
    if (ch == "丙" || ch == "丁" || ch == "巳" || ch == "午") {
        return ThemeColor::fire;
    }
    if (ch == "戊" || ch == "己" || ch == "辰" || ch == "戌" || ch == "丑" ||
        ch == "未") {
        return ThemeColor::earth;
    }
    if (ch == "庚" || ch == "辛" || ch == "申" || ch == "酉") {
        return ThemeColor::metal;
    }
    if (ch == "壬" || ch == "癸" || ch == "子" || ch == "亥") {
        return ThemeColor::water;
    }
    return ThemeColor::text;
}

// 六种盘型，按左栏切换栏的顺序。
inline constexpr std::array<qimen::PanType, 6> pan_types{
    qimen::PanType::Shi,     qimen::PanType::Ke,       qimen::PanType::Xin,
    qimen::PanType::ShanXiang, qimen::PanType::ChuanRen, qimen::PanType::MingLi,
};

inline std::string pan_name(qimen::PanType pan) {
    return std::string(qimen::pan_type_display_name(pan));
}

// 盘型在 pan_types 中的下标（0–5），用于左栏的数字键帽。
inline int pan_type_index(qimen::PanType pan) {
    for (std::size_t index = 0; index < pan_types.size(); ++index) {
        if (pan_types[index] == pan) {
            return static_cast<int>(index);
        }
    }
    return 0;
}

// 自选局索引：0 自动；1–9 阴 9..1 局；10–18 阳 1..9 局。
// 与 qimen::names::kCustomJuOptions 的顺序一致。
inline int custom_ju_index(const qimen::ChartDataOptions &request) {
    if (request.custom_ju == 0) {
        return 0;
    }
    const bool yin = request.custom_ju_yinyang.value_or("阳") == "阴";
    return yin ? 10 - request.custom_ju : 9 + request.custom_ju;
}

// 索引 → 自选局（custom_ju + 阴阳）。
inline void apply_custom_ju(qimen::ChartDataOptions &request, int index) {
    index = index < 0 ? 0 : (index > 18 ? 18 : index);
    if (index == 0) {
        request.custom_ju = 0;
        request.custom_ju_yinyang.reset();
    } else if (index <= 9) {
        request.custom_ju = 10 - index;
        request.custom_ju_yinyang = "阴";
    } else {
        request.custom_ju = index - 9;
        request.custom_ju_yinyang = "阳";
    }
}

// 宫号在 3×3 网格中的行、列（行主序）：
//   巽4 离9 坤2
//   震3 中5 兑7
//   艮8 坎1 乾6
// 与 libqimen 的 names::palace_grid_position 同一口径；这里查表只是为了
// 让 Scene 构建保持纯值、不依赖后端调用。
inline constexpr std::array<int, 9> palace_grid{4, 9, 2, 3, 5, 7, 8, 1, 6};

// 盘面几何（逻辑像素）：九宫 grid 四周的带宽（暗干带 + 外圈带）与宫格线宽。
// Scene（作者值）与 board.marks leaf（画法）共用这一份。
inline constexpr float kBoardBand = 34.0f;
// 有寄干（两字暗干）时，带内要容纳两个字同时保持字号，并统一留出
// 离外框 5px 的距离；Qt 用 58px，Mini 取 38px 以放下两字和 5px 边距。
inline constexpr float kBoardBandWide = 58.0f;
inline constexpr float kBoardBandMiniWide = 38.0f;
// 外圈与暗干同用 heading（16px）；外圈文字在阴干外侧留 3px，
// 与暗干共用同一条盘外带，不单独再占一圈环带。
inline constexpr float kBoardRingBand = 58.0f;

inline bool board_has_wide_hidden(const qimen::ChartData &chart) {
    for (const std::string &stem : chart.hidden_stems) {
        if (qimen::utf8::count(stem) > 1) {
            return true;
        }
    }
    return false;
}
inline constexpr float kBoardGap = 2.0f;

// 移星换斗：显示宫 palace 的内容来自哪一宫（与 Qt 版 BoardWidget::sourcePalace
// 同一算法）。rotation 0 = 不转。
inline int rotated_source(int palace, int rotation) {
    if (rotation == 0 || palace < 1 || palace > 9 || palace == 5) {
        return palace;
    }
    int dst = 0;
    for (int i = 1; i <= 8; ++i) {
        if (qimen::names::kRingToPalaceIndex[static_cast<std::size_t>(i)] ==
            palace) {
            dst = i;
            break;
        }
    }
    if (dst == 0) {
        return palace;
    }
    int src = (dst - rotation + 8) % 8;
    if (src == 0) {
        src = 8;
    }
    return qimen::names::kRingToPalaceIndex[static_cast<std::size_t>(src)];
}

// 按移星换斗的 rotation 重排九宫内容（只换显示来源，宫号不变）。
inline qimen::ChartData rotated_chart(const qimen::ChartData &chart,
                                      int rotation) {
    if (rotation == 0) {
        return chart;
    }
    qimen::ChartData out = chart;
    for (int palace = 1; palace <= 9; ++palace) {
        if (palace == 5) {
            continue;
        }
        const std::size_t source =
            static_cast<std::size_t>(rotated_source(palace, rotation) - 1);
        const std::size_t target = static_cast<std::size_t>(palace - 1);
        out.palaces[target] = chart.palaces[source];
        out.palaces[target].palace_number = palace;
        out.hidden_stems[target] = chart.hidden_stems[source];
    }
    return out;
}

// 神将外圈：从对应柱（0 年 / 1 月 / 2 日 / 3 时）的地支起十二天将。
// 返回 12 位文本，下标 0–11 对应外圈位置 1–12。
inline std::array<std::string, 12> general_ring(const qimen::ChartData &chart,
                                                int pillar) {
    std::array<std::string, 12> text;
    if (pillar < 0 || pillar >= static_cast<int>(chart.pillars.size())) {
        return text;
    }
    const std::string zhi =
        qimen::utf8::slice(chart.pillars[static_cast<std::size_t>(pillar)], 1, 1);
    const int index = qimen::names::zhi_index(zhi);
    if (index < 0 || index >= 12) {
        return text;
    }
    const int start_seat =
        (qimen::names::kTwelveGeneralsStartPalace[static_cast<std::size_t>(
             index)] -
         1 + 12) %
        12;
    for (int at = 0; at < 12; ++at) {
        text[static_cast<std::size_t>((start_seat + at) % 12)] =
            std::string(qimen::names::kTwelveGenerals[static_cast<std::size_t>(at)]);
    }
    return text;
}

} // namespace yinpanqimen::palette

namespace yinpanqimen::palette {

// ---- 稳定节点 id ----------------------------------------------------------
//
// 命中的是叶子节点（文字、符号…），向上归到可交互的稳定 id。
// 鼠标、LAP 的 action 与节点投影共用这一份。

inline std::string interactive_id(std::string_view id) {
    constexpr std::size_t kPalacePrefix = 13; // "board.palace."
    constexpr std::size_t kNavPrefix = 8;     // "nav.pan."
    constexpr std::size_t kActionPrefix = 13; // "side.actions."
    const auto prefix = [](std::string_view text, std::string_view head) {
        return text.size() > head.size() && text.substr(0, head.size()) == head;
    };
    // 弹层：遮罩与"卡片外的居中容器"都算遮罩；卡片里只有关闭可点。
    if (id == "popup.scrim" || id == "popup.center") {
        return "popup.scrim";
    }
    if (id.starts_with("popup.card.close")) {
        return "popup.card.close";
    }
    if (id.starts_with("popup.")) {
        return {};
    }
    if (prefix(id, "board.prev.")) {
        return {}; // 交叉淡化用的旧盘副本，不参与命中与 World 投影。
    }
    if (prefix(id, "board.palace.")) {
        std::size_t end = kPalacePrefix;
        while (end < id.size() && id[end] >= '0' && id[end] <= '9') {
            ++end;
        }
        return std::string(id.substr(0, end));
    }
    if (prefix(id, "nav.pan.")) {
        const std::size_t end = id.find('.', kNavPrefix);
        return std::string(id.substr(0, end));
    }
    if (prefix(id, "side.actions.")) {
        const std::size_t end = id.find('.', kActionPrefix);
        return std::string(id.substr(0, end));
    }
    if (prefix(id, "win.")) {
        const std::size_t end = id.find('.', 4);
        return std::string(id.substr(0, end));
    }
    if (prefix(id, "ctl.")) {
        // 先去掉 .label / .value / .holder 叶子段；其余原样保留
        // （4 段的 "ctl.field.year.prev" 不能截成 3 段）。
        std::string_view base = id;
        for (const std::string_view suffix :
             {".label", ".value", ".holder", ".base", ".fx.hover", ".fx.press",
              ".fx.sel"}) {
            if (base.size() > suffix.size() &&
                base.substr(base.size() - suffix.size()) == suffix) {
                base.remove_suffix(suffix.size());
            }
        }
        // 字段步进器与心盘字段的容器行本身不可点，只有 .prev / .next 与动作按钮可点。
        if (base.starts_with("ctl.field.") || base.starts_with("ctl.xinpan.")) {
            if (base == "ctl.xinpan.close" ||
                base == "ctl.xinpan.scrim" ||
                base == "ctl.xinpan.center") {
                return std::string(base);
            }
            for (const std::string_view action :
                 {".prev", ".next", ".pick", ".apply", ".fill", ".clear",
                  ".close"}) {
                if (base.ends_with(action)) {
                    return std::string(base);
                }
            }
            // 坤 2 取局的两个选项（ctl.xinpan.kun2.0 / .1）。
            if (base.starts_with("ctl.xinpan.kun2.")) {
                return std::string(base);
            }
            // 心盘按钮式字段选项：ctl.xinpan.<field>.<选项下标>（Qt 五组按钮）。
            for (const std::string_view field :
                 {"deity", "star", "gate", "heaven_stem", "earth_stem"}) {
                const std::string prefix =
                    std::string("ctl.xinpan.") + std::string(field) + ".";
                if (base.size() > prefix.size() &&
                    base.substr(0, prefix.size()) == prefix) {
                    const std::string_view index = base.substr(prefix.size());
                    bool digits = true;
                    for (const char ch : index) {
                        digits = digits && ch >= '0' && ch <= '9';
                    }
                    if (digits) {
                        return std::string(base);
                    }
                }
            }
            return {};
        }
        return std::string(base);
    }
    return {};
}

inline int palace_of(std::string_view target) {
    constexpr std::size_t kPalacePrefix = 13; // "board.palace."
    if (target.size() <= kPalacePrefix ||
        target.substr(0, kPalacePrefix) != "board.palace.") {
        return 0;
    }
    return std::atoi(std::string(target.substr(kPalacePrefix)).c_str());
}

} // namespace yinpanqimen::palette
