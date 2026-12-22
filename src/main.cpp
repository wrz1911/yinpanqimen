// yinpanqimen · 前端宿主
//
// 窗口、输入与绘制循环，以及一层最小状态：
//   输入 → 巽为风 hit_test → 稳定节点 id → Intent → 控制器（默认 mock）→ ViewState
//   ViewState + ChartData → Scene（scene.cpp）→ 巽为风 solve → draw_plan
//
// 前端不含任何业务：Intent 之后发生什么由后端决定。

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "libliui/core/application.hpp"
#include "libliui/core/canvas.hpp"
#include "libliui/core/font.hpp"
#include "libliui/core/path.hpp"
#include "libliui/core/window.hpp"
#include "libliui/ui/theme.hpp"
#include "libliui/ui/theme_file.hpp"
#include "libliui/xun.hpp"

#include "agency.hpp"
#include "backend.hpp"
#include "history.hpp"
#include "history_http.hpp"
#include "instance.hpp"
#include "intent.hpp"
#include "leaves.hpp"
#include "mini_mode.hpp"
#include "palette.hpp"
#include "png.hpp"
#include "scene.hpp"
#include "terms.hpp"
#include "view.hpp"

#include <qimen/constants/names.h>
#include <qimen/content/data.h>
#include <qimen/engine/xinpan.h>
#include <qimen/utf8.h>

namespace {

using libliui::core::Application;
using libliui::core::Backend;
using libliui::core::Canvas;
using libliui::core::KeyEvent;
using libliui::core::PointerButton;
using libliui::core::PointerEvent;
using libliui::core::PointerEventType;
using libliui::core::Window;
namespace ui = libliui::ui;
namespace xun = libliui::xun;

using namespace yinpanqimen;
using palette::interactive_id;
using palette::palace_of;

struct Options {
    std::string screenshot;
    std::string term;
    std::string agency;
    bool sheet = false;
    bool csd = true;
    bool stats = false;
    RingMode ring_mode = RingMode::none;
    unsigned quit_after_ms = 0;
    qimen::PanType pan = qimen::PanType::Shi;
    qimen::CivilTime time{2026, 9, 23, 14, 0, 0};
    int selected_palace = 0;
    bool dark = false;
    std::string theme_name = "light";
    std::optional<libliui::core::Color> accent;
    std::string font_latin;
    std::string font_cjk;
    std::string font_numeric;
    std::string font_lyrics;
    std::string font_alt;
    std::optional<libliui::core::Color> brand;
    std::string theme_file;
    std::optional<std::string> theme_text;
    std::string state_dir;
    std::string export_dir;
    bool explicit_export_dir = false;
    std::string history_url;
    bool explicit_history_url = false;
    std::string history_token;
    bool selftest = false;
    // 显式 --time：普通启动也以它为准，不回到当下。
    bool explicit_time = false;
    // 任一显式状态参数（时间/盘型/选中/主题/字体/外圈）出现时跳过自动恢复。
    bool explicit_state = false;
    float width = 1440.0f;
    float height = 900.0f;
    bool explicit_size = false;
};

FontSelection font_selection_from_options(const Options &options) {
    return FontSelection{.latin = options.font_latin,
                         .cjk = options.font_cjk,
                         .numeric = options.font_numeric,
                         .lyrics = options.font_lyrics,
                         .alt = options.font_alt};
}

bool has_font_options(const FontSelection &fonts) {
    return !fonts.latin.empty() || !fonts.cjk.empty() ||
           !fonts.numeric.empty() || !fonts.lyrics.empty() ||
           !fonts.alt.empty();
}

libliui_core_font_desc font_desc_for(const FontSelection &fonts) {
    libliui_core_font_desc desc{};
    desc.struct_size = sizeof(desc);
    const auto set = [](const std::string &text, const char *&data,
                        std::uint32_t &length) {
        data = text.empty() ? nullptr : text.c_str();
        length = static_cast<std::uint32_t>(text.size());
    };
    set(fonts.latin, desc.latin, desc.latin_length);
    set(fonts.cjk, desc.cjk, desc.cjk_length);
    set(fonts.numeric, desc.numeric, desc.numeric_length);
    set(fonts.lyrics, desc.lyrics, desc.lyrics_length);
    set(fonts.alt, desc.alternate, desc.alternate_length);
    return desc;
}

void run_main_task(void *userdata) {
    auto *task = static_cast<std::function<void()> *>(userdata);
    (*task)();
    delete task;
}

bool parse_time(std::string_view text, qimen::CivilTime &time) {
    int year = 0, month = 0, day = 0, hour = 0, minute = 0;
    if (std::sscanf(std::string(text).c_str(), "%d-%d-%d %d:%d", &year, &month,
                    &day, &hour, &minute) != 5) {
        return false;
    }
    time = qimen::CivilTime{year, month, day, hour, minute, 0};
    return true;
}

std::vector<std::string> system_font_families(bool cjk_only = false) {
    std::vector<std::string> families;
    auto listed = libliui::core::list_system_fonts();
    if (!listed) {
        std::fprintf(stderr, "font enumeration failed: %.*s\n",
                     static_cast<int>(listed.error().message.size()),
                     listed.error().message.data());
        return families;
    }
    std::set<std::string> unique;
    for (const libliui::core::FontFamilyInfo &family : *listed) {
        if ((!cjk_only || family.cjk) && !family.family.empty()) {
            unique.insert(family.family);
        }
    }
    families.assign(unique.begin(), unique.end());
    return families;
}

std::optional<libliui::core::Color> parse_hex_color(std::string_view text) {
    if (!text.empty() && text.front() == '#') {
        text.remove_prefix(1);
    }
    if (text.size() != 6) {
        return std::nullopt;
    }
    const auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') {
            return c - '0';
        }
        if (c >= 'a' && c <= 'f') {
            return c - 'a' + 10;
        }
        if (c >= 'A' && c <= 'F') {
            return c - 'A' + 10;
        }
        return -1;
    };
    int channels[3] = {};
    for (int channel = 0; channel < 3; ++channel) {
        const int high = nibble(text[static_cast<std::size_t>(channel * 2)]);
        const int low =
            nibble(text[static_cast<std::size_t>(channel * 2 + 1)]);
        if (high < 0 || low < 0) {
            return std::nullopt;
        }
        channels[channel] = high * 16 + low;
    }
    return libliui::core::Color{
        static_cast<float>(channels[0]) / 255.0f,
        static_cast<float>(channels[1]) / 255.0f,
        static_cast<float>(channels[2]) / 255.0f, 1.0f};
}

bool parse_options(int argc, char **argv, Options &options) {
    for (int i = 1; i < argc; ++i) {
        const std::string_view argument(argv[i]);
        const auto next = [&]() -> const char * {
            return i + 1 < argc ? argv[++i] : nullptr;
        };
        if (argument == "--screenshot") {
            const char *value = next();
            if (value == nullptr) {
                std::fprintf(stderr, "--screenshot needs a path\n");
                return false;
            }
            options.screenshot = value;
        } else if (argument == "--quit-after-ms") {
            const char *value = next();
            char *end = nullptr;
            const unsigned long parsed =
                value != nullptr ? std::strtoul(value, &end, 10) : 0;
            if (value == nullptr || end == value || *end != '\0' ||
                parsed > 600000ul) {
                std::fprintf(stderr, "invalid --quit-after-ms value\n");
                return false;
            }
            options.quit_after_ms = static_cast<unsigned>(parsed);
        } else if (argument == "--pan") {
            const char *value = next();
            const int number = value != nullptr ? std::atoi(value) : 0;
            if (number < 1 || number > 6) {
                std::fprintf(stderr, "--pan expects 1..6\n");
                return false;
            }
            options.pan = qimen::pan_type_from_value(number);
            options.explicit_state = true;
        } else if (argument == "--time") {
            const char *value = next();
            if (value == nullptr || !parse_time(value, options.time)) {
                std::fprintf(stderr, "--time expects \"YYYY-MM-DD HH:MM\"\n");
                return false;
            }
            options.explicit_time = true;
            options.explicit_state = true;
        } else if (argument == "--select") {
            const char *value = next();
            const int number = value != nullptr ? std::atoi(value) : 0;
            if (number < 0 || number > 9) {
                std::fprintf(stderr, "--select expects 0..9\n");
                return false;
            }
            options.selected_palace = number;
            options.explicit_state = true;
        } else if (argument == "--theme") {
            const char *value = next();
            const std::string_view theme = value != nullptr ? value : "";
            if (theme == "dark") {
                options.dark = true;
                options.theme_name = "dark";
                options.explicit_state = true;
            } else if (theme == "light") {
                options.dark = false;
                options.theme_name = "light";
                options.explicit_state = true;
            } else if (theme == "contrast") {
                options.dark = true;
                options.theme_name = "contrast";
                options.explicit_state = true;
            } else {
                std::fprintf(stderr,
                             "--theme expects light|dark|contrast\n");
                return false;
            }
        } else if (argument == "--accent") {
            const char *value = next();
            const auto parsed =
                value != nullptr
                    ? parse_hex_color(std::string_view(value))
                    : std::nullopt;
            if (!parsed) {
                std::fprintf(stderr, "--accent expects #RRGGBB\n");
                return false;
            }
            options.accent = *parsed;
            options.explicit_state = true;
        } else if (argument == "--brand") {
            const char *value = next();
            const auto parsed =
                value != nullptr
                    ? parse_hex_color(std::string_view(value))
                    : std::nullopt;
            if (!parsed) {
                std::fprintf(stderr, "--brand expects #RRGGBB\n");
                return false;
            }
            options.brand = *parsed;
            options.explicit_state = true;
        } else if (argument == "--theme-file") {
            const char *value = next();
            if (value == nullptr || *value == '\0') {
                std::fprintf(stderr, "--theme-file needs a path\n");
                return false;
            }
            options.theme_file = value;
            options.explicit_state = true;
        } else if (argument == "--state-dir") {
            const char *value = next();
            if (value == nullptr || *value == '\0') {
                std::fprintf(stderr, "--state-dir needs a path\n");
                return false;
            }
            options.state_dir = value;
        } else if (argument == "--export-dir") {
            const char *value = next();
            if (value == nullptr || *value == '\0') {
                std::fprintf(stderr, "--export-dir needs a path\n");
                return false;
            }
            options.export_dir = value;
            options.explicit_export_dir = true;
        } else if (argument == "--history-url") {
            const char *value = next();
            if (value == nullptr || *value == '\0') {
                std::fprintf(stderr, "--history-url needs a URL\n");
                return false;
            }
            options.history_url = value;
            options.explicit_history_url = true;
        } else if (argument == "--history-token") {
            const char *value = next();
            if (value == nullptr || *value == '\0') {
                std::fprintf(stderr, "--history-token needs a token\n");
                return false;
            }
            options.history_token = value;
        } else if (argument == "--font-latin" ||
                   argument == "--font-cjk" ||
                   argument == "--font-numeric" ||
                   argument == "--font-lyrics" ||
                   argument == "--font-alt") {
            const char *value = next();
            if (value == nullptr) {
                std::fprintf(stderr, "%.*s needs a font family\n",
                             static_cast<int>(argument.size()),
                             argument.data());
                return false;
            }
            if (argument == "--font-latin") {
                options.font_latin = value;
            } else if (argument == "--font-cjk") {
                options.font_cjk = value;
            } else if (argument == "--font-numeric") {
                options.font_numeric = value;
            } else if (argument == "--font-lyrics") {
                options.font_lyrics = value;
            } else {
                options.font_alt = value;
            }
            options.explicit_state = true;
        } else if (argument == "--size") {
            const char *value = next();
            int width = 0, height = 0;
            if (value == nullptr ||
                std::sscanf(value, "%dx%d", &width, &height) != 2 ||
                width < 640 || height < 480) {
                std::fprintf(stderr, "--size expects WxH (>= 640x480)\n");
                return false;
            }
            options.width = static_cast<float>(width);
            options.height = static_cast<float>(height);
            options.explicit_size = true;
        } else if (argument == "--selftest") {
            options.selftest = true;
        } else if (argument == "--term") {
            const char *value = next();
            if (value == nullptr) {
                std::fprintf(stderr, "--term needs a key, e.g. \"xing:任\"\n");
                return false;
            }
            options.term = value;
        } else if (argument == "--sheet") {
            options.sheet = true;
        } else if (argument == "--ssd") {
            options.csd = false;
        } else if (argument == "--stats") {
            options.stats = true;
        } else if (argument == "--agency") {
            const char *value = next();
            if (value == nullptr) {
                std::fprintf(stderr, "--agency needs a socket path\n");
                return false;
            }
            options.agency = value;
        } else if (argument == "--ring") {
            const char *ring = next();
            const std::string_view name = ring != nullptr ? ring : "";
            if (name == "none") {
                options.ring_mode = RingMode::none;
                options.explicit_state = true;
            } else if (name == "tianmen") {
                options.ring_mode = RingMode::tianmen;
                options.explicit_state = true;
            } else if (name == "xuannv") {
                options.ring_mode = RingMode::xuannv;
                options.explicit_state = true;
            } else if (name == "year") {
                options.ring_mode = RingMode::general_year;
                options.explicit_state = true;
            } else if (name == "month") {
                options.ring_mode = RingMode::general_month;
                options.explicit_state = true;
            } else if (name == "day") {
                options.ring_mode = RingMode::general_day;
                options.explicit_state = true;
            } else if (name == "hour") {
                options.ring_mode = RingMode::general_hour;
                options.explicit_state = true;
            } else {
                std::fprintf(stderr,
                             "--ring expects none|tianmen|xuannv|year|month|"
                             "day|hour\n");
                return false;
            }
        } else {
            std::fprintf(stderr,
                         "usage: %s [--pan 1..6] [--time \"YYYY-MM-DD HH:MM\"]\n"
                         "          [--select 0..9] [--theme light|dark|contrast]\n"
                         "          [--accent #RRGGBB]\n"
                         "          [--brand #RRGGBB] [--theme-file PATH]\n"
                         "          [--state-dir PATH] [--export-dir PATH]\n"
                         "          [--history-url URL] [--history-token TOKEN]\n"
                         "          [--font-latin FAM] [--font-cjk FAM]\n"
                         "          [--font-numeric FAM] [--font-lyrics FAM]\n"
                         "          [--font-alt FAM]\n"
                         "          [--size WxH] [--screenshot PATH]\n"
                         "          [--term \"xing:任\"] [--agency SOCKET] [--sheet]\n"
                         "          [--ssd] [--stats]\n"
                         "          [--quit-after-ms N]\n"
                         "          [--selftest]\n",
                         argv[0]);
            return false;
        }
    }
    return true;
}



// 宫内符号 / 详情里的值 → 术语 key。宫本身（没有字段段）返回空。
std::string term_key_of(std::string_view node, const qimen::ChartData &chart,
                        const ViewState &view) {
    constexpr std::size_t kPalacePrefix = 13;  // "board.palace."
    constexpr std::size_t kDetailPrefix = 12;  // "side.detail."
    int palace = 0;
    std::string_view field;
    if (node.size() > kPalacePrefix &&
        node.substr(0, kPalacePrefix) == "board.palace.") {
        palace = std::atoi(std::string(node.substr(kPalacePrefix, 1)).c_str());
        const std::size_t dot = node.find('.', kPalacePrefix);
        if (dot == std::string_view::npos) {
            return {};
        }
        field = node.substr(dot + 1);
    } else if (node.size() > kDetailPrefix &&
               node.substr(0, kDetailPrefix) == "side.detail.") {
        // 详情卡的值：side.detail.<deity|star|gate|heaven|earth>.value
        palace = view.selected_palace;
        const std::size_t dot = node.find('.', kDetailPrefix);
        if (dot == std::string_view::npos) {
            return {};
        }
        const std::string_view name =
            node.substr(kDetailPrefix, dot - kDetailPrefix);
        field = name == "deity"    ? std::string_view("deity")
                : name == "star"   ? std::string_view("star")
                : name == "gate"   ? std::string_view("gate")
                : name == "heaven" ? std::string_view("heaven.chars.0")
                : name == "earth"  ? std::string_view("earth.chars.0")
                : name == "geju"   ? std::string_view("geju")
                                   : std::string_view();
    }
    if (palace < 1 || palace > 9 || field.empty()) {
        return {};
    }

    const qimen::PalaceData &live = chart[palace];
    const bool ghost =
        !live.has_any_symbol() && chart.background_palaces.has_value();
    const qimen::PalaceData &data =
        ghost ? (*chart.background_palaces)[static_cast<std::size_t>(palace - 1)]
              : live;
    const auto key = [](std::string_view kind, const std::string &name) {
        return name.empty() ? std::string()
                            : std::string(kind) + ":" + name;
    };
    if (field == "deity") {
        return key("shen", data.deity.value_or(""));
    }
    if (field == "star") {
        return key("xing", data.star.value_or(""));
    }
    if (field == "gate") {
        return key("men", data.gate.value_or(""));
    }
    if (field == "geju") {
        if (!data.heaven_stem || !data.earth_stem) {
            return {};
        }
        return key("geju",
                   std::string(qimen::utf8::first(*data.heaven_stem)) +
                       std::string(qimen::utf8::first(*data.earth_stem)));
    }
    const bool heaven = field.starts_with("heaven");
    if (field.starts_with("heaven.chars.") ||
        field.starts_with("earth.chars.")) {
        const std::string text =
            heaven ? data.heaven_stem.value_or("")
                   : data.earth_stem.value_or("");
        const std::size_t index = static_cast<std::size_t>(
            std::atoi(std::string(field.substr(field.rfind('.') + 1)).c_str()));
        if (index >= qimen::utf8::count(text)) {
            return {};
        }
        return key("gan", qimen::utf8::at_str(text, index));
    }
    if (field.ends_with(".stage")) {
        const std::string text =
            heaven ? data.heaven_stem.value_or("")
                   : data.earth_stem.value_or("");
        const std::size_t separator = text.find("、");
        return key("stage", separator == std::string::npos
                               ? text
                               : text.substr(0, separator));
    }
    return {};
}

// 前端自测：通过公开的 inject_pointer / inject_key 把输入送回同一个窗口回调，
// 验证 命中 → 稳定 id → Intent → 状态变化 这条链路。不依赖任何业务。
// 快照字段边界：last.json / 历史快照都按这个校验（坏文件 / 手改文件按无效处理）。
// 尤其是 rotation：rotated_chart 对越界值会算出负下标。
bool snapshot_fields_valid(const ViewSnapshot &snapshot) {
    if (snapshot.ring_mode < 0 || snapshot.ring_mode > 5 ||
        snapshot.selected_palace < 0 || snapshot.selected_palace > 9 ||
        snapshot.rotation < 0 || snapshot.rotation > 7 ||
        snapshot.jinkou_difen < -1 || snapshot.jinkou_difen > 11 ||
        (snapshot.theme_name != "light" &&
         snapshot.theme_name != "dark" &&
         snapshot.theme_name != "contrast")) {
        return false;
    }
    const auto valid_time = [](const qimen::CivilTime &time) {
        const std::chrono::year year{time.year};
        const std::chrono::month month{
            static_cast<unsigned>(time.month)};
        const std::chrono::day day{static_cast<unsigned>(time.day)};
        return year.ok() && month.ok() && day.ok() &&
               std::chrono::year_month_day{year, month, day}.ok() &&
               time.hour >= 0 && time.hour <= 23 && time.minute >= 0 &&
               time.minute <= 59 && time.second >= 0 && time.second <= 59;
    };
    if (!valid_time(snapshot.request.time)) {
        return false;
    }
    if (snapshot.request.mingli_time &&
        !valid_time(*snapshot.request.mingli_time)) {
        return false;
    }
    return true;
}

struct SelfTest {
    bool enabled = false;
    unsigned frame = 0;
    int scroll_intents = 0;
    std::vector<std::string> failures;
    std::string last_activate;
    std::string xinpan_expected_star;

    void expect(bool ok, const std::string &what) {
        std::fprintf(stderr, "  %s: %s\n", ok ? "ok" : "FAIL", what.c_str());
        if (!ok) {
            failures.push_back(what);
        }
    }
};

} // namespace

// A15：窗口尺寸跨启动恢复（前端自有 window.json，不放进 ViewSnapshot：
// 窗口尺寸是前端外壳的状态，不属于排盘快照，也不参与历史去重）。
struct SavedWindowSize {
    int width = 0;
    int height = 0;
};

std::optional<SavedWindowSize> load_window_size(
    const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    SavedWindowSize size;
    if (!(in >> size.width >> size.height)) {
        return std::nullopt;
    }
    if (size.width < 1024 || size.height < 680 || size.width > 8192 ||
        size.height > 8192) {
        return std::nullopt;
    }
    return size;
}

bool save_window_size(const std::filesystem::path &path, int width,
                      int height) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        return false;
    }
    out << width << " " << height << "\n";
    return static_cast<bool>(out);
}

// 历史日期范围输入的规范化 / 校验（YYYY-MM-DD，含首尾；空串允许）。
std::string trim_text(std::string text) {
    const auto is_space = [](char c) {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r';
    };
    std::size_t begin = 0;
    while (begin < text.size() && is_space(text[begin])) {
        ++begin;
    }
    std::size_t end = text.size();
    while (end > begin && is_space(text[end - 1])) {
        --end;
    }
    return text.substr(begin, end - begin);
}

bool valid_history_date(std::string_view text) {
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') {
        return false;
    }
    for (const std::size_t at : {0u, 1u, 2u, 3u, 5u, 6u, 8u, 9u}) {
        if (text[at] < '0' || text[at] > '9') {
            return false;
        }
    }
    const int month = (text[5] - '0') * 10 + (text[6] - '0');
    const int day = (text[8] - '0') * 10 + (text[9] - '0');
    return month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

qimen::CivilTime local_civil_now() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    return qimen::CivilTime{local.tm_year + 1900, local.tm_mon + 1,
                            local.tm_mday, local.tm_hour, local.tm_min, 0};
}

int local_civil_year() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    return local.tm_year + 1900;
}

int main(int argc, char **argv) {
    Options options;
    if (!parse_options(argc, argv, options)) {
        return 2;
    }
    // 普通交互启动默认落在“当下”：时盘取当前时辰，刻盘取当前刻。
    // 显式 --time 不被覆盖；截图 / 自测 / 自动化（--agency）仍用固定基准，
    // 保持黄金图与脚本可重复。
    const bool live_start_time = options.screenshot.empty() &&
                                 !options.selftest &&
                                 options.agency.empty();
    if (live_start_time && !options.explicit_time) {
        options.time = local_civil_now();
    }

    const std::filesystem::path state_dir =
        options.state_dir.empty()
            ? default_state_dir()
            : std::filesystem::path(options.state_dir);
    std::optional<InstanceService> instance;
    if (!options.selftest && options.screenshot.empty()) {
        instance.emplace(std::filesystem::absolute(state_dir) /
                         "instance.sock");
        auto started = instance->start();
        if (!started) {
            std::fprintf(stderr, "instance setup failed: %s\n",
                         started.error().c_str());
            return 1;
        }
        if (!*started) {
            return 0; // 已通知现有实例并请求激活
        }
    }
    // 窗口尺寸恢复：显式 --size / 自测 / 截图时不覆盖（后两者要确定性尺寸）。
    if (!options.explicit_size && !options.selftest &&
        options.screenshot.empty()) {
        if (const auto saved = load_window_size(state_dir / "window.json")) {
            options.width = static_cast<float>(saved->width);
            options.height = static_cast<float>(saved->height);
        }
    }
    const std::pair<float, float> startup_full_size{options.width,
                                                    options.height};
    // 普通用户启动默认进入最常用的 Mini 时盘；自动化 / 截图 / 显式 --size
    // 保持原完整窗口，便于探针与回归。
    const bool start_in_mini =
        options.screenshot.empty() && !options.selftest &&
        !options.explicit_size && options.agency.empty();
    if (start_in_mini) {
        const MiniModeContract contract = mini_mode_contract(true);
        options.width = contract.width;
        options.height = contract.height;
    }
    const auto valid_snapshot = [](const ViewSnapshot &snapshot) {
        return snapshot_fields_valid(snapshot);
    };
    std::optional<ViewSnapshot> startup_snapshot;
    if (!options.selftest && options.screenshot.empty() &&
        !options.explicit_state) {
        const auto last_path = state_dir / "last.json";
        std::error_code exists_error;
        if (std::filesystem::exists(last_path, exists_error)) {
            auto loaded = load_snapshot_file(last_path);
            if (!loaded) {
                std::fprintf(stderr, "last state ignored: %s\n",
                             loaded.error().c_str());
            } else if (!valid_snapshot(*loaded)) {
                std::fprintf(stderr, "last state ignored: invalid fields\n");
            } else {
                startup_snapshot = std::move(*loaded);
            }
        }
    }
    FontSelection initial_fonts =
        startup_snapshot
            ? FontSelection{.latin = startup_snapshot->font_latin,
                            .cjk = startup_snapshot->font_cjk,
                            .numeric = startup_snapshot->font_numeric,
                            .lyrics = startup_snapshot->font_lyrics,
                            .alt = startup_snapshot->font_alt}
            : font_selection_from_options(options);
    if (startup_snapshot) {
        options.dark = startup_snapshot->dark;
        options.theme_name = startup_snapshot->theme_name;
        options.theme_text = startup_snapshot->theme_text;
        options.accent.reset();
        options.brand.reset();
        options.theme_file.clear();
    }
    if (startup_snapshot) {
        if (!options.explicit_export_dir &&
            !startup_snapshot->export_dir.empty()) {
            options.export_dir = startup_snapshot->export_dir;
        }
        if (!options.explicit_history_url &&
            !startup_snapshot->history_url.empty()) {
            options.history_url = startup_snapshot->history_url;
        }
    }

    auto application = Application::create(Backend::Wayland);
    if (!application) {
        std::fprintf(stderr, "application creation failed\n");
        return 1;
    }
    bool custom_fonts = has_font_options(initial_fonts);
    libliui_core_font_desc font_desc{};
    if (custom_fonts) {
        font_desc = font_desc_for(initial_fonts);
        auto applied = application->set_fonts(font_desc);
        if (!applied && startup_snapshot) {
            std::fprintf(stderr,
                         "restored fonts unavailable, using defaults\n");
            initial_fonts = FontSelection{};
            custom_fonts = false;
            font_desc = libliui_core_font_desc{};
        } else if (!applied) {
            std::fprintf(stderr, "font setup failed\n");
            return 1;
        }
    }
    const auto standard_themes = ui::ThemeSet::standard();
    if (!standard_themes) {
        std::fprintf(stderr, "standard theme set failed\n");
        return 1;
    }
    const auto make_theme = [&options, &standard_themes](
                                bool dark) -> std::optional<ui::Theme> {
        const std::string name =
            dark ? (options.theme_name == "contrast" ? "contrast" : "dark")
                 : "light";
        const ui::Theme *base = standard_themes->find(name);
        if (base == nullptr) {
            return std::nullopt;
        }
        auto cloned = base->clone();
        if (!cloned) {
            return std::nullopt;
        }
        ui::Theme theme = std::move(*cloned);
        bool saved_theme_applied = false;
        if (options.theme_text) {
            auto applied = ui::apply_theme_text(theme, *options.theme_text);
            if (!applied) {
                std::fprintf(stderr,
                             "saved theme error at line %zu: %s\n",
                             applied.error().line,
                             applied.error().message.c_str());
                options.theme_text.reset();
            } else {
                theme = std::move(*applied);
                saved_theme_applied = true;
            }
        }
        if (!saved_theme_applied) {
            if (!options.theme_file.empty()) {
                auto loaded = ui::load_theme_file(theme, options.theme_file);
                if (!loaded) {
                    std::fprintf(stderr,
                                 "theme file error at line %zu: %s\n",
                                 loaded.error().line,
                                 loaded.error().message.c_str());
                    return std::nullopt;
                }
                theme = std::move(*loaded);
            }
            if (options.accent) {
                auto custom = theme.with_color(ui::ThemeColor::accent,
                                               *options.accent);
                if (!custom) {
                    return std::nullopt;
                }
                theme = std::move(*custom);
            }
        }
        // 四害配色（按 Qt 版口径，light/dark 两套）。旧版保存的 theme_text
        // 可能没有 custom.sihai.*；缺失时补默认值，已有自定义色则保留。
        {
            struct SihaiColor {
                const char *name;
                const char *light;
                const char *dark;
            };
            static constexpr std::array<SihaiColor, 6> sihai_colors{{
                {"sihai.xing", "#8E2A9E", "#D08CE8"},
                {"sihai.mu", "#9A4A08", "#E8945A"},
                {"sihai.xingmu", "#0A6FA8", "#57B9FF"},
                {"sihai.po", "#C0392B", "#E0705F"},
                {"sihai.kong", "#6F685D", "#8E877B"},
                {"sihai.ma", "#C0392B", "#E0705F"},
            }};
            const bool dark_theme = theme.is_dark();
            for (const SihaiColor &entry : sihai_colors) {
                if (theme.custom_color(entry.name)) {
                    continue;
                }
                const auto parsed = parse_hex_color(
                    dark_theme ? entry.dark : entry.light);
                if (!parsed) {
                    continue;
                }
                auto custom =
                    theme.with_custom_color(entry.name, *parsed);
                if (!custom) {
                    return std::nullopt;
                }
                theme = std::move(*custom);
            }
        }
        if (options.brand) {
            auto custom = theme.with_custom_color("brand", *options.brand);
            if (!custom) {
                return std::nullopt;
            }
            theme = std::move(*custom);
        } else if (!theme.custom_color("brand")) {
            const auto accent = theme.color(ui::ThemeColor::accent);
            if (!accent) {
                return std::nullopt;
            }
            auto custom = theme.with_custom_color("brand", *accent);
            if (!custom) {
                return std::nullopt;
            }
            theme = std::move(*custom);
        }
        return std::move(theme);
    };
    auto theme_created = make_theme(options.dark);
    if (!theme_created) {
        std::fprintf(stderr, "theme creation failed\n");
        return 1;
    }
    std::optional<ui::Theme> theme = std::move(*theme_created);
    bool theme_dirty = false;
    // --sheet：窗口内衬页（内缩 + 圆角 + 投影），近似"圆角窗口 + 外框阴影"。
    const float sheet_inset = options.sheet ? 14.0f : 0.0f;
    auto engine = custom_fonts
        ? xun::Engine::create_with_fonts({}, &font_desc)
        : xun::Engine::create();
    if (!engine) {
        std::fprintf(stderr, "xun engine creation failed\n");
        return 1;
    }

    ViewState view;
    view.fonts = initial_fonts;
    view.font_families = system_font_families();
    view.cjk_font_families = system_font_families(true);
    if (startup_snapshot) {
        view.request = startup_snapshot->request;
        if (live_start_time && !options.explicit_time) {
            // 盘型、主题、选中宫照旧恢复；时间回到当下，避免昨天/上次的
            // 时辰被当成今天的默认。
            view.request.time = options.time;
            view.request.now_year = options.time.year;
        }
        view.jinkou_difen = startup_snapshot->jinkou_difen;
        view.rotation = startup_snapshot->rotation;
        view.ring_mode = static_cast<RingMode>(startup_snapshot->ring_mode);
        view.show_life_stage = startup_snapshot->show_life_stage;
        // 旧 last.json 没有 deity_defaults_v2：人 / 地八神按新默认关闭；
        // 新存盘保留用户的开关状态。
        view.show_earth_deity = startup_snapshot->deity_defaults_v2 &&
                                startup_snapshot->show_earth_deity;
        view.show_human_deity = startup_snapshot->deity_defaults_v2 &&
                                startup_snapshot->show_human_deity;
        view.selected_palace = startup_snapshot->selected_palace == 5
                                   ? 0
                                   : startup_snapshot->selected_palace;
        view.side_scroll = startup_snapshot->side_scroll;
        view.side_scroll_target = startup_snapshot->side_scroll;
        view.dark = startup_snapshot->dark;
        view.theme_name = startup_snapshot->theme_name;
    } else {
        view.request.time = options.time;
        view.request.pan_type = options.pan;
        view.request.now_year = options.time.year;
        view.selected_palace = options.selected_palace;
        view.dark = options.dark;
        view.theme_name = options.theme_name;
        view.ring_mode = options.ring_mode;
    }
    // 普通启动的默认盘型是时盘；显式 --pan 不会进入这个分支。
    const bool reset_startup_pan = start_in_mini && startup_snapshot.has_value();
    if (reset_startup_pan) {
        view.request.pan_type = qimen::PanType::Shi;
    }
    view.mini = start_in_mini;
    view.viewport_width = options.width;
    view.viewport_height = options.height;
    view.sheet_inset = options.sheet ? 14.0f : 0.0f;
    view.csd = options.csd;

    QimenChartSource base_source;
    ChartSession source(base_source);
    QimenMingLiSource mingli_source;
    QimenXinPanSource xinpan_source;
    QimenTermSource terms;
    // LAP：World 节点投影 + action / command / input + render.snapshot。
    AgencyRuntime agency;
    std::optional<qimen::ChartData> chart;
    std::optional<XinPanOverlay> xinpan_overlay;
    std::optional<XinPanOverlay> pending_xinpan;
    xun::Scene scene;
    std::unique_ptr<HistorySource> history_backend;
    if (options.history_url.empty()) {
        history_backend =
            std::make_unique<HistoryStore>(state_dir / "history");
        view.history_token_label = "（本地不需要）";
    } else {
        std::string token = options.history_token;
        if (token.empty()) {
            if (const char *environment =
                    std::getenv("YINPANQIMEN_HISTORY_TOKEN");
                environment != nullptr) {
                token = environment;
            }
        }
        view.history_token_label =
            token.empty() ? "未设置（服务端可关认证）" : "已设置（不落盘）";
        history_backend = std::make_unique<HttpHistorySource>(
            options.history_url, std::move(token),
            state_dir / "history-outbox.json");
    }
    HistorySource &history_store = *history_backend;
    const bool remote_history = !options.history_url.empty();
    view.history_backend_label =
        remote_history ? options.history_url : "本地 JSON";
    view.export_dir_label =
        (options.export_dir.empty() ? state_dir / "exports"
                                    : std::filesystem::path(options.export_dir))
            .string();
    view.config_path_label = (state_dir / "last.json").string();
    view.history_dir_label =
        remote_history ? options.history_url : (state_dir / "history").string();
    std::function<void()> request_frame_cb;
    std::optional<std::jthread> history_worker;
    std::uint64_t history_generation = 0;
    int pending_exports = 0;
    std::set<std::string> export_reserved; // 已排队、尚未落盘的导出路径
    std::optional<Notice> pending_notice;
    std::uint64_t rebuild_count = 0;
    std::uint64_t needs_rebuild_count = 0;
    // 布局缓存：悬停 / 按下等只改少数节点的帧不必全量重算。
    // libliui B-740 起缓存键包含动画通道当前值，动画帧也可安全复用。
    xun::LayoutCache layout_cache;
    xun::DrawResources resources;
    std::optional<xun::Plan> plan;
    SelfTest selftest;
    selftest.enabled = options.selftest;

    // 动画时钟：弹簧按真实时间推进，盘面淡入按时间曲线重放。LAP 开启后用
    // World 时间（time.control 的 pause / step / rate 才能驱动动画），加偏移
    // 保持与开启前的单调时钟连续。
    using Clock = std::chrono::steady_clock;
    const Clock::time_point boot = Clock::now();
    const auto seconds = [&boot]() {
        return std::chrono::duration<double>(Clock::now() - boot).count();
    };
    double clock_offset = 0.0;
    const auto clock_now = [&]() {
        if (agency.active()) {
            return agency.world_seconds() + clock_offset;
        }
        return seconds();
    };
    double last_frame_time = 0.0;
    double board_fade_start = -1.0;
    double term_fade_start = -1.0;
    // 截图 / 自测不做过渡：弹簧直接到位。
    const bool animate = options.screenshot.empty() && !options.selftest;
    std::set<std::string> anim_ids;
    const auto nav_id = [](qimen::PanType pan) {
        return "nav.pan." + std::string(qimen::pan_type_save_mode(pan));
    };
    for (std::size_t index = 0; index < palette::pan_types.size(); ++index) {
        view.nav_anim[index].select.snap(
            palette::pan_types[index] == view.request.pan_type ? 1.0 : 0.0);
    }

    // 视图状态或盘面数据变了：重新取数、重新注册 leaf、重建 Scene。
    const auto request_key = [&view]() {
        return chart_request_key(view.request, view.jinkou_difen);
    };
    std::string fetched_key;
    const auto rebuild = [&]() {
        const std::string key = request_key();
        if (!chart || key != fetched_key) {
            const auto fetched = source.fetch(view.request, view.jinkou_difen);
            if (!fetched) {
                std::fprintf(stderr, "后端排盘失败: %s\n",
                             fetched.error().c_str());
                return;
            }
            // 盘面内容换了：有旧盘且允许动画时做交叉淡化（旧盘叠在上层淡出）；
            // 首次取数或截图 / 自测模式仍按原来的淡入处理（截图直接到位）。
            const bool allow_transition =
                options.screenshot.empty() && !options.selftest;
            if (allow_transition && chart) {
                view.previous_display =
                    palette::rotated_chart(*chart, view.rotation);
                view.crossfade = 1.0f;
                view.board_fade = 1.0f;
                board_fade_start = -1.0;
            } else {
                view.previous_display.reset();
                view.crossfade = 0.0f;
                if (allow_transition) {
                    board_fade_start = clock_now();
                }
            }
            chart = *fetched;
            fetched_key = key;
            // 换盘 / 换命理出生时间：下钻选择回到自动，面板密集表回到最左。
            view.mingli_drill = MingLiDrill{};
            view.mingli_panel_scroll.fill(0.0f);
            std::fprintf(stderr, "chart: %s %s %s\n", chart->solar_text.c_str(),
                         chart->ju_label().c_str(),
                         qimen::pan_type_display_name(chart->pan_type).data());
            resources = xun::DrawResources{};
            register_leaves(resources, *theme, *chart, view);
            if (view.request.pan_type == qimen::PanType::ShanXiang) {
                // 主盘时间选择器 / 山向向度变化后，副盘重新以主盘向度为中心，
                // 年份偏移回到 0（今年），一次性重算 13 张；副盘自己的控件
                // 改变时不会走这里，也不会改动主盘。
                view.subchart_degree =
                    chart->shan_xiang
                        ? chart->shan_xiang->degree
                        : view.request.degree;
                view.subchart_year_offset = 0;
                view.subchart_year = local_civil_year();
                view.subcharts =
                    qimen::compute_shanxiang(view.subchart_degree,
                                             view.subchart_year);
            } else {
                view.subchart_degree = -1;
                view.subchart_year_offset = 0;
                view.subchart_year = 0;
                view.subcharts.clear();
            }
        }
        if (chart && pending_xinpan && pending_xinpan->request_key == key) {
            for (const XinPanOperation &operation :
                 pending_xinpan->operations) {
                if (operation.fill) {
                    (void)qimen::apply_xinpan_fill(*chart,
                                                   operation.fill_result);
                } else {
                    (void)qimen::apply_xinpan_cell(*chart, operation.palace,
                                                   operation.cell);
                }
            }
            source.remember(view.request, view.jinkou_difen, *chart);
            xinpan_overlay = pending_xinpan;
            pending_xinpan.reset();
        }
        // 命理下钻视图：MingLiSource 只做纯领域计算，选择变了或有新盘都重算。
        if (chart->pan_type == qimen::PanType::MingLi && chart->ming_li) {
            const MingLiQuery query{
                .dayun = view.mingli_drill.dayun,
                .year = view.mingli_drill.year,
                .month = view.mingli_drill.month,
                .day = view.mingli_drill.day,
                .day_index = view.mingli_drill.day_index,
                .hour = view.mingli_drill.hour,
                .current_year = view.request.now_year};
            auto drilled = mingli_source.view(*chart, query);
            if (drilled) {
                view.mingli_drill_view = std::move(*drilled);
            } else {
                view.mingli_drill_view.reset();
            }
            auto panelled = mingli_source.panel(*chart, query);
            if (panelled) {
                view.mingli_panel = std::move(*panelled);
            } else {
                view.mingli_panel.reset();
            }
        } else {
            view.mingli_drill_view.reset();
            view.mingli_panel.reset();
        }
        // 心盘坤 2 取局选项（XinPanSource；只在选中坤2宫出编辑草稿时需要）。
        if (view.xinpan && view.xinpan->palace == 2 && chart) {
            const auto options = xinpan_source.kun2_options(chart->yin_yang == "阴");
            view.xinpan_kun2_options = {options.first, options.second};
        } else {
            view.xinpan_kun2_options = {};
        }
        const bool previous_clock_started = scene.animation_clock_started;
        const double previous_clock_time = scene.animation_time;
        auto previous_channels = std::move(scene.animations);
        scene = build_scene(view, *chart);
        scene.animation_clock_started = previous_clock_started;
        scene.animation_time = previous_clock_time;
        for (auto &[name, channel] : previous_channels) {
            if (!scene.animations.contains(name)) {
                scene.animations.emplace(std::move(name),
                                         std::move(channel));
            }
        }
        seed_scene_channels(scene);
        ++rebuild_count;
    };
    if (startup_snapshot) {
        pending_xinpan = startup_snapshot->xinpan;
    }
    if (reset_startup_pan) {
        pending_xinpan.reset();
    }
    rebuild();
    if (!chart) {
        return 1;
    }
    if (selftest.enabled) {
        const auto check_state = [&](const ViewState &state,
                                     const std::string &label) {
            xun::Scene check_scene = build_scene(state, *chart);
            seed_scene_channels(check_scene);
            const auto solved = engine->solve(
                *theme, check_scene,
                xun::Viewport{options.width, options.height});
            selftest.expect(solved.has_value() &&
                                solved->diagnostics.empty(),
                            "场景诊断: " + label);
        };
        ViewState base = view;
        for (int palace = 0; palace <= 9; ++palace) {
            base.selected_palace = palace;
            check_state(base, "选中宫 " + std::to_string(palace));
        }
        ViewState popup = view;
        popup.term = TermPopup{
            .key = "selftest",
            .title = "术语",
            .paragraphs = {"一"},
        };
        popup.term_fade = 1.0f;
        check_state(popup, "术语弹层");
        // 小窗口：字号收缩（text_scale）与缩略图 aspect 之后，紧凑与最小尺寸
        // 也不应再有溢出诊断。
        for (const auto &[width, height] :
             {std::pair{1100.0f, 720.0f}, std::pair{1024.0f, 680.0f}}) {
            ViewState sized = view;
            sized.viewport_width = width;
            sized.viewport_height = height;
            xun::Scene check_scene = build_scene(sized, *chart);
            seed_scene_channels(check_scene);
            const auto solved =
                engine->solve(*theme, check_scene, xun::Viewport{width, height});
            selftest.expect(solved.has_value() &&
                                solved->diagnostics.empty(),
                            "场景诊断: " +
                                std::to_string(static_cast<int>(width)) + "x" +
                                std::to_string(static_cast<int>(height)));
        }
        // 命理下钻：单独取一张命理盘（当前盘可能是时盘），把下钻选择放到流日，
        // 三档尺寸都不应有溢出诊断。
        {
            qimen::ChartDataOptions drill_options = view.request;
            drill_options.pan_type = qimen::PanType::MingLi;
            drill_options.mingli_time = qimen::CivilTime{1990, 5, 20, 8, 30, 0};
            drill_options.gender = "乾造";
            drill_options.now_year = 2026;
            const auto drill_chart = source.fetch(drill_options, -1);
            if (!drill_chart) {
                selftest.expect(false, "场景诊断: 命理下钻取盘");
            } else {
                ViewState drilled = view;
                drilled.request = drill_options;
                drilled.mingli_drill =
                    MingLiDrill{.dayun = 1, .year = 2026, .month = 6, .day = 15};
                const MingLiQuery query{.dayun = 1,
                                        .year = 2026,
                                        .month = 6,
                                        .day = 15,
                                        .current_year = 2026};
                auto drill_view = mingli_source.view(*drill_chart, query);
                if (drill_view) {
                    drilled.mingli_drill_view = std::move(*drill_view);
                }
                if (auto drill_panel = mingli_source.panel(*drill_chart, query)) {
                    drilled.mingli_panel = std::move(*drill_panel);
                }
                for (const auto &[width, height] :
                     {std::pair{1440.0f, 900.0f}, std::pair{1100.0f, 720.0f},
                      std::pair{1024.0f, 680.0f}}) {
                    drilled.viewport_width = width;
                    drilled.viewport_height = height;
                    xun::Scene check_scene =
                        build_scene(drilled, *drill_chart);
                    seed_scene_channels(check_scene);
                    const auto solved = engine->solve(
                        *theme, check_scene, xun::Viewport{width, height});
                    if (solved && !solved->diagnostics.empty()) {
                        for (const xun::Diagnostic &diagnostic :
                             solved->diagnostics) {
                            std::fprintf(stderr,
                                         "    %s: %s (need %.0f, have %.0f)\n",
                                         diagnostic.node.c_str(),
                                         diagnostic.message.c_str(),
                                         diagnostic.required,
                                         diagnostic.available);
                        }
                    }
                    selftest.expect(
                        solved.has_value() && solved->diagnostics.empty(),
                        "场景诊断: 命理下钻 " +
                            std::to_string(static_cast<int>(width)) + "x" +
                            std::to_string(static_cast<int>(height)));
                }
            }
        }
        // Mini：隐藏左右栏后的各尺寸。
        for (const auto &[width, height] :
             {std::pair{1440.0f, 900.0f}, std::pair{1200.0f, 680.0f},
              std::pair{1024.0f, 680.0f}, std::pair{900.0f, 680.0f},
              std::pair{680.0f, 680.0f}}) {
            ViewState mini_view = view;
            mini_view.mini = true;
            mini_view.viewport_width = width;
            mini_view.viewport_height = height;
            xun::Scene check_scene = build_scene(mini_view, *chart);
            seed_scene_channels(check_scene);
            const auto solved =
                engine->solve(*theme, check_scene, xun::Viewport{width, height});
            if (solved && !solved->diagnostics.empty()) {
                for (const xun::Diagnostic &diagnostic : solved->diagnostics) {
                    std::fprintf(stderr, "    %s: %s (need %.0f, have %.0f)\n",
                                 diagnostic.node.c_str(),
                                 diagnostic.message.c_str(),
                                 diagnostic.required, diagnostic.available);
                }
            }
            selftest.expect(
                solved.has_value() && solved->diagnostics.empty(),
                "场景诊断: Mini " +
                    std::to_string(static_cast<int>(width)) + "x" +
                    std::to_string(static_cast<int>(height)));
        }
        // 历史弹层：搜索编辑态 + 多页（分页条）。
        {
            ViewState history_view = view;
            history_view.history = std::vector<HistoryEntry>{
                HistoryEntry{.id = "20261221-100000-001",
                             .title = "2026-09-23 时盘",
                             .saved_at = "2026-12-21T10:00:00Z",
                             .note = "示例备注",
                             .favorite = true,
                             .pan_type = qimen::PanType::Shi},
                HistoryEntry{.id = "20261221-100001-002",
                             .title = "2026-09-23 刻盘",
                             .saved_at = "2026-12-21T10:01:00Z",
                             .pan_type = qimen::PanType::Ke}};
            history_view.history_total = 20;
            history_view.history_page = 1;
            history_view.history_query = "2026";
            history_view.history_pan_filter =
                qimen::pan_type_value(qimen::PanType::Shi);
            history_view.text_focus = "history.search";
            history_view.text_buffer = "2026";
            history_view.history_date_from = "2026-12-01";
            history_view.history_date_to = "2026-12-31";
            history_view.history_clear_confirm = true;
            check_state(history_view, "历史弹层（搜索 + 分页）");
            ViewState save_view = view;
            save_view.history_save = HistorySaveDraft{
                .title = "2026-09-23 时盘", .note = "示例备注",
                .auto_title = "2026-09-23 14:00:00 时盘"};
            check_state(save_view, "存盘对话框");
            ViewState picker_view = view;
            picker_view.time_picker = "hour";
            check_state(picker_view, "时间下拉");
            ViewState tab_view = view;
            tab_view.side_tab = "rotation";
            check_state(tab_view, "右栏·移星换斗页签");
            tab_view.side_tab = "jinkou";
            check_state(tab_view, "右栏·金口诀页签");
            tab_view.side_tab = "detail";
            tab_view.side_collapsed = {"side.detail", "side.legend"};
            check_state(tab_view, "右栏·折叠卡片");
            ViewState about_view = view;
            about_view.about = AboutPopup{
                .rows = {{"应用", "阴盘奇门 · yinpanqimen"},
                         {"配置文件", "/tmp/state/last.json"},
                         {"历史文件", "/tmp/state/history"}},
                .notes = {"单用户排盘程序；时间按输入的本地时间。"}};
            check_state(about_view, "关于弹层");
            ViewState detail_view = view;
            DetailPopup detail_popup;
            detail_popup.palace = 4;
            detail_popup.pages.push_back(DetailPage{
                .title = "宫位",
                .blocks = {TermBlock{.kind = TermBlockKind::paragraph,
                                     .spans = {TermSpan{.text = "示例段落"}}},
                           TermBlock{.kind = TermBlockKind::numbered,
                                     .number = "1",
                                     .title = "示例条目",
                                     .description = "示例说明"},
                           TermBlock{.kind = TermBlockKind::gap,
                                     .height = 6.0}},
                .paragraphs = {"示例段落"}});
            detail_popup.pages.push_back(
                DetailPage{.title = "八神 · 值符", .paragraphs = {"示例"}});
            detail_view.detail = std::move(detail_popup);
            check_state(detail_view, "宫位完整详解");
        }
    }

    const auto apply_fonts = [&](const FontSelection &desired) {
        const bool custom = has_font_options(desired);
        libliui_core_font_desc desc{};
        desc.struct_size = sizeof(desc);
        if (custom) {
            desc = font_desc_for(desired);
        }
        auto app_fonts = application->set_fonts(desc);
        if (!app_fonts) {
            std::fprintf(stderr, "live font setup failed\n");
            return false;
        }
        auto engine_fonts = engine->set_fonts(&desc);
        if (!engine_fonts) {
            std::fprintf(stderr, "measurement font setup failed\n");
            return false;
        }
        layout_cache = xun::LayoutCache{};
        std::fprintf(stderr,
                     "fonts: latin='%s' cjk='%s' numeric='%s' lyrics='%s' "
                     "alt='%s'\n",
                     desired.latin.c_str(), desired.cjk.c_str(),
                     desired.numeric.c_str(), desired.lyrics.c_str(),
                     desired.alt.c_str());
        return true;
    };
    const auto snapshot_now = [&]() {
        ViewSnapshot snapshot;
        snapshot.request = view.request;
        snapshot.jinkou_difen = view.jinkou_difen;
        snapshot.rotation = view.rotation;
        snapshot.ring_mode = static_cast<int>(view.ring_mode);
        snapshot.show_life_stage = view.show_life_stage;
        snapshot.show_earth_deity = view.show_earth_deity;
        snapshot.show_human_deity = view.show_human_deity;
        snapshot.deity_defaults_v2 = true;
        snapshot.selected_palace = view.selected_palace;
        snapshot.side_scroll = view.side_scroll;
        snapshot.theme_name = view.theme_name;
        snapshot.dark = view.dark;
        if (theme) {
            snapshot.theme_text = ui::theme_to_text(*theme);
        }
        snapshot.font_latin = view.fonts.latin;
        snapshot.font_cjk = view.fonts.cjk;
        snapshot.font_numeric = view.fonts.numeric;
        snapshot.font_lyrics = view.fonts.lyrics;
        snapshot.font_alt = view.fonts.alt;
        snapshot.export_dir = options.export_dir;
        snapshot.history_url = options.history_url;
        if (xinpan_overlay &&
            xinpan_overlay->request_key ==
                chart_request_key(view.request, view.jinkou_difen)) {
            snapshot.xinpan = *xinpan_overlay;
        }
        snapshot.title =
            chart
                ? chart->solar_text + " " +
                      std::string(qimen::pan_type_display_name(chart->pan_type))
                : "存盘";
        return snapshot;
    };
    const auto apply_snapshot = [&](const ViewSnapshot &snapshot) {
        if (!snapshot_fields_valid(snapshot)) {
            return false;
        }
        view.request = snapshot.request;
        view.jinkou_difen = snapshot.jinkou_difen;
        view.rotation = snapshot.rotation;
        view.ring_mode = static_cast<RingMode>(snapshot.ring_mode);
        view.show_life_stage = snapshot.show_life_stage;
        view.show_earth_deity = snapshot.deity_defaults_v2 &&
                                snapshot.show_earth_deity;
        view.show_human_deity = snapshot.deity_defaults_v2 &&
                                snapshot.show_human_deity;
        view.selected_palace =
            snapshot.selected_palace == 5 ? 0 : snapshot.selected_palace;
        view.side_scroll = snapshot.side_scroll;
        view.side_scroll_target = snapshot.side_scroll;
        view.side_tab.clear();
        view.side_collapsed.clear();
        view.time_picker.clear();
        view.time_picker_scroll = 0.0f;
        view.about.reset();
        view.history_date_from.clear();
        view.history_date_to.clear();
        view.mingli_panel_scroll.fill(0.0f);
        view.hovered_id.clear();
        view.pressed_id.clear();
        view.anims.clear();
        view.term.reset();
        view.term_closing = false;
        view.term_fade = 1.0f;
        view.xinpan.reset();
        view.history.reset();
        view.detail.reset();
        view.settings.reset();
        view.notice.reset();
        view.history_activity = HistoryActivity::idle;
        view.history_message.clear();
        xinpan_overlay.reset();
        pending_xinpan = snapshot.xinpan;
        view.text_focus.clear();
        view.text_buffer.clear();
        view.history_save.reset();
        view.history_pan_filter.reset();
        view.history_clear_confirm = false;
        view.history_query.clear();
        view.history_page = 0;
        view.history_total = 0;
        view.board_fade = 1.0f;
        view.crossfade = 0.0f;
        view.previous_display.reset();
        view.dark = snapshot.dark;
        const FontSelection restored_fonts{
            .latin = snapshot.font_latin,
            .cjk = snapshot.font_cjk,
            .numeric = snapshot.font_numeric,
            .lyrics = snapshot.font_lyrics,
            .alt = snapshot.font_alt};
        const bool fonts_changed = view.fonts != restored_fonts;
        view.fonts = restored_fonts;
        if (fonts_changed && !apply_fonts(view.fonts)) {
            return false;
        }
        options.dark = snapshot.dark;
        options.theme_name = snapshot.theme_name;
        view.theme_name = snapshot.theme_name;
        options.theme_text = snapshot.theme_text;
        options.accent.reset();
        options.brand.reset();
        options.theme_file.clear();
        theme_dirty = true;
        rebuild();
        return true;
    };
    const auto post_main = [&](std::function<void()> task) {
        auto *heap = new std::function<void()>(std::move(task));
        const auto posted = application->post(&run_main_task, heap);
        if (!posted) {
            delete heap;
            // 应用快退出、post 失败：别让界面一直停在"存盘中 / 历史…"。
            view.history_activity = HistoryActivity::idle;
        }
    };
    const auto start_history_job = [&](HistoryActivity activity,
                                       std::function<void()> job) {
        view.history_activity = activity;
        view.history_message.clear();
        rebuild();
        if (request_frame_cb) {
            request_frame_cb();
        }
        history_worker.emplace(std::move(job));
    };
    // 顶部提示会自动消散（默认 3 秒）：新的提示会作废旧计时。
    std::uint64_t notice_generation = 0;
    std::optional<std::jthread> notice_timer;
    const auto show_notice = [&](std::string text, bool error = false) {
        view.notice = Notice{std::move(text), error};
        const auto generation = ++notice_generation;
        notice_timer.emplace([&, generation](std::stop_token stop) {
            const auto deadline = std::chrono::steady_clock::now() +
                                  std::chrono::milliseconds(3000);
            while (!stop.stop_requested() &&
                   std::chrono::steady_clock::now() < deadline) {
                std::this_thread::sleep_for(std::chrono::milliseconds(25));
            }
            if (stop.stop_requested()) {
                return;
            }
            post_main([&, generation] {
                if (generation != notice_generation || !view.notice) {
                    return;
                }
                view.notice.reset();
                rebuild();
                if (request_frame_cb) {
                    request_frame_cb();
                }
            });
        });
    };
    const auto history_list_query = [&]() {
        return HistoryListQuery{
            .query = view.history_query,
            .limit = kHistoryPageSize,
            .offset = view.history_page * kHistoryPageSize,
            .pan_type = view.history_pan_filter
                            ? std::optional<qimen::PanType>(
                                  qimen::pan_type_from_value(
                                      *view.history_pan_filter))
                            : std::nullopt,
            .from = view.history_date_from,
            .to = view.history_date_to};
    };
    std::function<void()> open_history;
    open_history = [&]() {
        view.detail.reset();
        view.about.reset();
        if (!remote_history) {
            auto page = history_store.list_page(history_list_query());
            if (page && page->entries.empty() && page->total > 0 &&
                view.history_page > 0) {
                // 页码越界（删完最后一页的条目）：收拢到最后一页再取一次。
                view.history_page = (page->total - 1) / kHistoryPageSize;
                page = history_store.list_page(history_list_query());
            }
            if (!page) {
                view.history_message = page.error();
                show_notice("历史加载失败：" + page.error(), true);
                std::fprintf(stderr, "history list failed: %s\n",
                             page.error().c_str());
            } else {
                view.history = page->entries;
                view.history_total = page->total;
                view.history_message.clear();
                view.history_activity = HistoryActivity::idle;
                view.notice.reset();
            }
            view.term.reset();
            view.term_closing = false;
            view.term_fade = 1.0f;
            view.settings.reset();
            rebuild();
            return;
        }
        view.term.reset();
        view.term_closing = false;
        view.term_fade = 1.0f;
        view.settings.reset();
        if (view.history_activity != HistoryActivity::idle) {
            // 后台任务仍在跑：只重新打开弹层，不并发第二个请求。
            if (!view.history) {
                view.history = std::vector<HistoryEntry>{};
            }
            rebuild();
            if (request_frame_cb) {
                request_frame_cb();
            }
            return;
        }
        const auto generation = ++history_generation;
        view.history = std::vector<HistoryEntry>{};
        view.notice.reset();
        start_history_job(
            HistoryActivity::listing,
            [&, generation, query = history_list_query()] {
                auto page = history_store.list_page(query);
                post_main([&, generation, page = std::move(page)]() mutable {
                    if (generation != history_generation) {
                        return;
                    }
                    view.history_activity = HistoryActivity::idle;
                    if (!page) {
                        view.history_message = page.error();
                        show_notice("历史加载失败：" + page.error(), true);
                        std::fprintf(stderr, "history list failed: %s\n",
                                     page.error().c_str());
                    } else if (page->entries.empty() && page->total > 0 &&
                               view.history_page > 0) {
                        // 页码越界（删除后）：收拢到最后一页再取。
                        view.history_page =
                            (page->total - 1) / kHistoryPageSize;
                        open_history();
                        return;
                    } else {
                        view.history_message.clear();
                        view.notice.reset();
                        if (view.history) {
                            view.history = page->entries;
                            view.history_total = page->total;
                        }
                    }
                    rebuild();
                    if (request_frame_cb) {
                        request_frame_cb();
                    }
                });
            });
    };
    const auto refresh_history = [&]() {
        auto page = history_store.list_page(history_list_query());
        if (page && page->entries.empty() && page->total > 0 &&
            view.history_page > 0) {
            view.history_page = (page->total - 1) / kHistoryPageSize;
            page = history_store.list_page(history_list_query());
        }
        if (!page) {
            std::fprintf(stderr, "history list failed: %s\n",
                         page.error().c_str());
            return;
        }
        view.history = page->entries;
        view.history_total = page->total;
        view.history_message.clear();
        rebuild();
    };
    // 统一的历史写操作：本地同步执行；远端进 worker（generation 防过期）。
    // op 在 worker 线程执行并返回「在主线程应用结果」的 lambda（可为空）。
    const auto submit_history_op =
        [&](HistoryActivity activity,
            std::function<std::function<void()>()> op) {
            if (!remote_history) {
                if (auto apply = op()) {
                    apply();
                }
                rebuild();
                if (request_frame_cb) {
                    request_frame_cb();
                }
                return;
            }
            if (view.history_activity != HistoryActivity::idle) {
                show_notice("正在处理历史请求，请稍候");
                rebuild();
                return;
            }
            const auto generation = ++history_generation;
            start_history_job(
                activity, [&, generation, op = std::move(op)]() mutable {
                    auto apply = op();
                    post_main(
                        [&, generation, apply = std::move(apply)]() mutable {
                            if (generation != history_generation) {
                                return;
                            }
                            view.history_activity = HistoryActivity::idle;
                            if (apply) {
                                apply();
                            }
                            rebuild();
                            if (request_frame_cb) {
                                request_frame_cb();
                            }
                        });
                });
        };
    const auto apply_history_entry = [&](const std::string &id,
                                         const std::string &title,
                                         const std::string &note,
                                         bool favorite) {
        if (!view.history) {
            return;
        }
        for (HistoryEntry &entry : *view.history) {
            if (entry.id == id) {
                if (!title.empty()) {
                    entry.title = title;
                }
                entry.note = note;
                entry.favorite = favorite;
            }
        }
    };
    const auto history_update_meta = [&](const std::string &id,
                                         const std::string &title,
                                         const std::string &note,
                                         bool favorite) {
        submit_history_op(
            HistoryActivity::saving,
            [&, id, title, note, favorite] {
                auto updated = history_store.update_meta(
                    id, HistoryMeta{title, note, favorite});
                return [&, id, title, note, favorite,
                        updated = std::move(updated)]() mutable {
                    if (!updated) {
                        show_notice("更新失败：" + updated.error(), true);
                    } else {
                        apply_history_entry(id, title, note, favorite);
                        show_notice("已更新");
                    }
                };
            });
    };
    const auto export_root_dir = [&]() -> std::filesystem::path {
        return options.export_dir.empty()
                   ? state_dir / "exports"
                   : std::filesystem::path(options.export_dir);
    };
    const auto ensure_export_dir = [&]() {
        std::error_code error;
        std::filesystem::create_directories(export_root_dir(), error);
        if (error) {
            return error.message();
        }
        return std::string{};
    };
    const auto history_file_path = [&]() {
        return export_root_dir() / "qimen-history.json";
    };
    const auto archive_file_path = [&]() {
        return export_root_dir() / "chart.qimen";
    };
    const auto open_save_dialog = [&]() {
        if (view.history_activity != HistoryActivity::idle) {
            show_notice("正在处理历史请求，请稍候");
            rebuild();
            return;
        }
        const ViewSnapshot snapshot = snapshot_now();
        view.detail.reset();
        view.about.reset();
        view.history_save =
            HistorySaveDraft{.title = {}, .note = {}, .auto_title = snapshot.title};
        view.text_focus.clear();
        view.text_buffer.clear();
        rebuild();
        if (request_frame_cb) {
            request_frame_cb();
        }
    };
    const auto confirm_save = [&]() {
        if (!view.history_save) {
            return;
        }
        ViewSnapshot snapshot = snapshot_now();
        const std::string title = view.history_save->title.empty()
                                      ? view.history_save->auto_title
                                      : view.history_save->title;
        if (!title.empty()) {
            snapshot.title = title;
        }
        snapshot.note = view.history_save->note;
        snapshot.favorite = false;
        view.history_save.reset();
        view.text_focus.clear();
        view.text_buffer.clear();
        submit_history_op(HistoryActivity::saving, [&, snapshot] {
            auto saved = history_store.save_unique(snapshot);
            return [&, saved = std::move(saved)]() mutable {
                if (!saved) {
                    view.history_message = saved.error();
                    show_notice("保存失败：" + saved.error(), true);
                    std::fprintf(stderr, "save failed: %s\n",
                                 saved.error().c_str());
                    return;
                }
                view.history_message.clear();
                show_notice("已保存");
                std::fprintf(stderr, "saved %s\n", saved->id.c_str());
                if (view.history) {
                    if (remote_history) {
                        open_history();
                    } else {
                        refresh_history();
                    }
                }
            };
        });
    };
    const auto confirm_clear_history = [&]() {
        view.history_clear_confirm = false;
        const std::optional<qimen::PanType> pan =
            view.history_pan_filter
                ? std::optional<qimen::PanType>(qimen::pan_type_from_value(
                      *view.history_pan_filter))
                : std::nullopt;
        submit_history_op(HistoryActivity::deleting, [&, pan] {
            auto cleared = history_store.clear(pan);
            return [&, pan, cleared = std::move(cleared)]() mutable {
                if (!cleared) {
                    show_notice("清空失败：" + cleared.error(), true);
                    return;
                }
                view.history_page = 0;
                show_notice(pan ? "已清空该盘型的历史" : "已清空全部历史");
                open_history();
            };
        });
    };
    const auto export_history_json = [&]() {
        const std::string problem = ensure_export_dir();
        if (!problem.empty()) {
            show_notice("导出目录不可写：" + problem, true);
            rebuild();
            return;
        }
        const std::filesystem::path path = history_file_path();
        submit_history_op(HistoryActivity::listing, [&, path] {
            auto exported = history_store.export_json();
            return [&, path, exported = std::move(exported)]() mutable {
                if (!exported) {
                    show_notice("导出历史失败：" + exported.error(), true);
                    return;
                }
                std::ofstream out(path, std::ios::binary);
                out << *exported;
                if (!out) {
                    show_notice("导出历史失败：写入 " + path.string() +
                                    " 失败",
                                true);
                    return;
                }
                show_notice("已导出历史 → " + path.string());
            };
        });
    };
    const auto import_history_json = [&]() {
        const std::filesystem::path path = history_file_path();
        std::ifstream in(path, std::ios::binary);
        if (!in) {
            show_notice("找不到 " + path.string() +
                            "（先导出历史，或把文件放到这里）",
                        true);
            rebuild();
            return;
        }
        const std::string text((std::istreambuf_iterator<char>(in)),
                               std::istreambuf_iterator<char>());
        submit_history_op(HistoryActivity::saving, [&, text] {
            auto imported = history_store.import_json(text);
            return [&, imported = std::move(imported)]() mutable {
                if (!imported) {
                    show_notice("导入历史失败：" + imported.error(), true);
                    return;
                }
                view.history_page = 0;
                view.history_query.clear();
                view.history_pan_filter.reset();
                show_notice("已导入 " + std::to_string(*imported) + " 条历史");
                open_history();
            };
        });
    };
    const auto export_archive = [&]() {
        const std::string problem = ensure_export_dir();
        if (!problem.empty()) {
            show_notice("导出目录不可写：" + problem, true);
            rebuild();
            return;
        }
        const std::filesystem::path path = archive_file_path();
        std::ofstream out(path, std::ios::binary);
        out << archive_json(snapshot_now());
        if (!out) {
            show_notice("导出存档失败：写入 " + path.string() + " 失败", true);
        } else {
            show_notice("已导出存档 → " + path.string());
        }
        rebuild();
    };
    const auto import_archive = [&]() {
        const std::filesystem::path path = archive_file_path();
        std::ifstream in(path, std::ios::binary);
        if (!in) {
            show_notice("找不到 " + path.string() +
                            "（先导出存档，或把 .qimen 放到这里）",
                        true);
            rebuild();
            return;
        }
        const std::string text((std::istreambuf_iterator<char>(in)),
                               std::istreambuf_iterator<char>());
        auto parsed = parse_archive(text);
        if (!parsed) {
            show_notice("导入存档失败：" + parsed.error(), true);
            rebuild();
            return;
        }
        if (!apply_snapshot(*parsed)) {
            show_notice("导入存档失败：字段越界", true);
            rebuild();
            return;
        }
        show_notice("已导入存档");
    };
    const auto open_detail = [&](int palace, bool geju_tab) {
        if (!chart || palace < 1 || palace > 9) {
            return;
        }
        DetailPopup popup;
        popup.palace = palace;
        const auto add_page = [&](std::string title,
                                  const std::vector<std::string> &keys) {
            DetailPage page;
            page.title = std::move(title);
            for (const std::string &key : keys) {
                const auto entry = terms.lookup(key);
                if (!entry) {
                    continue;
                }
                if (entry->blocks.empty()) {
                    for (const std::string &text : entry->paragraphs) {
                        TermBlock block;
                        block.kind = TermBlockKind::paragraph;
                        block.spans.push_back(TermSpan{.text = text});
                        page.blocks.push_back(std::move(block));
                    }
                } else {
                    page.blocks.insert(page.blocks.end(),
                                       entry->blocks.begin(),
                                       entry->blocks.end());
                }
                if (!entry->paragraphs.empty()) {
                    page.paragraphs.insert(page.paragraphs.end(),
                                           entry->paragraphs.begin(),
                                           entry->paragraphs.end());
                }
            }
            popup.pages.push_back(std::move(page));
        };
        if (palace == 5) {
            DetailPage page;
            page.title = "提示";
            page.paragraphs.push_back("中宫不排主盘符号；选中 1–9 宫里的普通宫查看完整详解。");
            popup.pages.push_back(std::move(page));
        } else {
            const qimen::ChartData display =
                palette::rotated_chart(*chart, view.rotation);
            const qimen::PalaceData &p = display[palace];
            add_page("宫位", {"gong:" + std::to_string(palace)});
            if (p.deity) {
                const std::string full(
                    qimen::names::deity_full_name(*p.deity));
                add_page("八神 · " + full,
                         {"shen:" + *p.deity, "wu_cheng:shen:" + full});
            }
            if (p.star) {
                const std::string full(
                    qimen::names::star_full_name(*p.star));
                add_page("九星 · " + full,
                         {"xing:" + *p.star, "wu_cheng:xing:" + full});
            }
            if (p.gate) {
                const std::string full(
                    qimen::names::gate_full_name(*p.gate));
                add_page("八门 · " + full,
                         {"men:" + *p.gate, "wu_cheng:men:" + full});
            }
            if (p.heaven_stem || p.earth_stem) {
                std::vector<std::string> keys;
                const auto add_stem = [&keys](const std::string &stem) {
                    if (stem.empty()) {
                        return;
                    }
                    const std::string first =
                        std::string(qimen::utf8::first(stem));
                    keys.push_back("gan:" + first);
                    keys.push_back("wu_cheng:san_qi:" + first);
                };
                if (p.heaven_stem) {
                    add_stem(*p.heaven_stem);
                }
                if (p.earth_stem &&
                    (!p.heaven_stem || *p.earth_stem != *p.heaven_stem)) {
                    add_stem(*p.earth_stem);
                }
                add_page("干支", keys);
            }
            if (p.heaven_stem && p.earth_stem) {
                const std::string tian(qimen::utf8::first(*p.heaven_stem));
                const std::string di(qimen::utf8::first(*p.earth_stem));
                add_page("格局", {"geju:" + tian + di,
                                  "wu_cheng:gan_ke_ying:" + tian});
            }
        }
        if (geju_tab) {
            for (std::size_t at = 0; at < popup.pages.size(); ++at) {
                if (popup.pages[at].title.starts_with("格局")) {
                    popup.tab = static_cast<int>(at);
                    break;
                }
            }
        }
        view.term.reset();
        view.history.reset();
        view.settings.reset();
        view.history_save.reset();
        view.about.reset();
        view.text_focus.clear();
        view.text_buffer.clear();
        view.detail = std::move(popup);
        rebuild();
        if (request_frame_cb) {
            request_frame_cb();
        }
    };
    const auto open_about = [&]() {
        AboutPopup popup;
        popup.rows = {
            {"应用", "阴盘奇门 · yinpanqimen（独立前端）"},
            {"界面", "libliui 巽为风（Scene + Canvas）"},
            {"排盘 / 规则", "libqimen"},
            {"配置文件", view.config_path_label},
            {"历史文件", view.history_dir_label},
            {"导出目录", view.export_dir_label},
            {"窗口尺寸", (state_dir / "window.json").string()},
        };
        popup.notes = {
            "单用户排盘程序；时间按输入的本地时间（不做真太阳时 / 时区换算）。",
            "历史支持本地 JSON 与 HTTP 两种后端；令牌不落盘。",
        };
        view.term.reset();
        view.detail.reset();
        view.history.reset();
        view.history_save.reset();
        view.time_picker.clear();
        view.text_focus.clear();
        view.text_buffer.clear();
        // 设置弹层保留在下面：关掉关于后回到设置（Qt 的设置右键「关于」同感觉）。
        view.about = std::move(popup);
        rebuild();
        if (request_frame_cb) {
            request_frame_cb();
        }
    };
    const auto open_settings = [&]() {
        if (view.font_families.empty()) {
            view.font_families = system_font_families();
        }
        if (view.cjk_font_families.empty()) {
            view.cjk_font_families = system_font_families(true);
        }
        view.term.reset();
        view.term_closing = false;
        view.term_fade = 1.0f;
        view.history.reset();
        view.detail.reset();
        view.about.reset();
        view.notice.reset();
        view.history_message.clear();
        view.history_save.reset();
        view.history_clear_confirm = false;
        view.text_focus.clear();
        view.text_buffer.clear();
        SettingsPopup popup;
        popup.font_note =
            view.font_families.empty()
                ? "未找到系统字体族；仍可使用默认字体"
                : "可选 " + std::to_string(view.font_families.size()) +
                      " 个系统字体族";
        view.settings = std::move(popup);
        rebuild();
    };
    const auto cycle_theme = [&]() {
        const std::string next =
            view.theme_name == "light"
                ? "dark"
                : (view.theme_name == "dark" ? "contrast" : "light");
        view.theme_name = next;
        view.dark = next != "light";
        options.theme_name = next;
        options.dark = view.dark;
        options.theme_text.reset();
        view.notice.reset();
        theme_dirty = true;
        rebuild();
    };
    const auto cycle_font = [&](const std::string &key, int direction) {
        std::string *value = nullptr;
        if (key == "latin") {
            value = &view.fonts.latin;
        } else if (key == "cjk") {
            value = &view.fonts.cjk;
        } else if (key == "numeric") {
            value = &view.fonts.numeric;
        } else if (key == "lyrics") {
            value = &view.fonts.lyrics;
        } else if (key == "alt") {
            value = &view.fonts.alt;
        }
        if (value == nullptr) {
            return;
        }
        const std::vector<std::string> &families =
            (key == "cjk" || key == "lyrics") &&
                    !view.cjk_font_families.empty()
                ? view.cjk_font_families
                : view.font_families;
        if (families.empty()) {
            if (view.settings) {
                view.settings->font_note = "未找到系统字体族";
            }
            rebuild();
            return;
        }
        const std::string previous = *value;
        if (value->empty()) {
            *value = direction > 0 ? families.front() : families.back();
        } else {
            const auto found =
                std::find(families.begin(), families.end(), *value);
            if (found == families.end()) {
                value->clear();
            } else {
                const auto index = static_cast<std::size_t>(
                    found - families.begin());
                if (direction > 0) {
                    *value = index + 1 < families.size()
                                 ? families[index + 1]
                                 : std::string{};
                } else {
                    *value = index > 0 ? families[index - 1]
                                       : std::string{};
                }
            }
        }
        if (!apply_fonts(view.fonts)) {
            *value = previous;
            show_notice("字体切换失败", true);
        } else {
            view.notice.reset();
            if (view.settings) {
                view.settings->font_note =
                    value->empty() ? "使用内置默认字体"
                                   : "当前 " + *value;
            }
        }
        rebuild();
        if (request_frame_cb) {
            request_frame_cb();
        }
    };
    const auto reset_fonts = [&]() {
        if (!has_font_options(view.fonts)) {
            return;
        }
        view.fonts = FontSelection{};
        if (!apply_fonts(view.fonts)) {
            show_notice("字体恢复默认失败", true);
        } else {
            view.notice.reset();
            if (view.settings) {
                view.settings->font_note = "已恢复内置默认字体";
            }
        }
        rebuild();
        if (request_frame_cb) {
            request_frame_cb();
        }
    };

    const auto export_path = [&]() {
        std::error_code error;
        const std::filesystem::path export_root =
            options.export_dir.empty()
                ? state_dir / "exports"
                : std::filesystem::path(options.export_dir);
        std::filesystem::create_directories(export_root, error);
        if (error) {
            std::fprintf(stderr, "export directory: %s\n",
                         error.message().c_str());
            return std::string{};
        }
        const auto now = std::chrono::system_clock::now();
        const std::time_t time = std::chrono::system_clock::to_time_t(now);
        std::tm tm{};
        localtime_r(&time, &tm);
        char buffer[32]{};
        std::strftime(buffer, sizeof(buffer), "%Y%m%d-%H%M%S", &tm);
        const std::string stem = "yinpanqimen-" + std::string(buffer);
        std::filesystem::path target = export_root / (stem + ".png");
        // 文件名的精度是秒：同一秒内连点导出时加 -2 / -3… 避免覆盖。
        // 已排队但还没落盘的路径（捕获回调是异步的）也算占用。
        for (int attempt = 2;
             std::filesystem::exists(target, error) ||
             export_reserved.contains(target.string());
             ++attempt) {
            if (error) {
                break;
            }
            target = export_root /
                     (stem + "-" + std::to_string(attempt) + ".png");
        }
        return target.string();
    };

    // Mini 模式切换：可见性立刻变，窗口尺寸由帧回调按 need 调整。
    std::function<void()> sync_mini_window;
    const auto toggle_mini = [&]() {
        view.mini = !view.mini;
        // 切换时立即改窗口尺寸（不依赖下一帧；否则快到没帧时 进入/退出 会被吃掉）。
        if (sync_mini_window) {
            sync_mini_window();
        }
        rebuild();
        if (request_frame_cb) {
            request_frame_cb();
        }
    };
    // 命理下钻步进：大运（-1 自动 / 0 小运 / 1..9）、流年、流月、流日。
    const auto step_mingli_drill = [&](const std::string &target,
                                       int direction) {
        MingLiDrill &drill = view.mingli_drill;
        const qimen::analysis::MingLiViewData *data =
            view.mingli_drill_view ? &*view.mingli_drill_view : nullptr;
        const std::time_t now_time = std::time(nullptr);
        std::tm local{};
        localtime_r(&now_time, &local);
        const int default_year = data != nullptr
                                     ? data->dayun.selected_year
                                     : view.request.now_year;
        if (target.starts_with("ctl.mingli.drill.dayun")) {
            const int current =
                drill.dayun >= 0 ? drill.dayun
                                 : (data != nullptr ? data->dayun.visual_yun
                                                    : 0);
            drill.dayun = std::clamp(current + direction, 0, 9);
            drill.year = 0;
            drill.day_index = -1;
            drill.hour = -1;
        } else if (target.starts_with("ctl.mingli.drill.year")) {
            const int current = drill.year > 0 ? drill.year : default_year;
            int next = current + direction;
            if (data != nullptr && !data->dayun.years.empty()) {
                next = std::clamp(next, data->dayun.years.front().year,
                                  data->dayun.years.back().year);
            } else {
                next = std::clamp(next, 1900, 2200);
            }
            drill.year = next;
            drill.day_index = -1;
            drill.hour = -1;
        } else if (target.starts_with("ctl.mingli.drill.month")) {
            if (drill.year <= 0) {
                drill.year = default_year;
            }
            const int current =
                drill.month > 0 ? drill.month : local.tm_mon + 1;
            drill.month = ((current - 1 + direction) % 12 + 12) % 12 + 1;
            drill.day = 0;
            drill.day_index = -1;
            drill.hour = -1;
        } else if (target.starts_with("ctl.mingli.drill.day")) {
            if (drill.year <= 0) {
                drill.year = default_year;
            }
            if (drill.month <= 0) {
                drill.month = local.tm_mon + 1;
            }
            if (data != nullptr && data->day &&
                !data->day->days.empty()) {
                const int count =
                    static_cast<int>(data->day->days.size());
                const int current =
                    drill.day_index >= 0
                        ? std::clamp(drill.day_index, 0, count - 1)
                        : (data->day->selected_day_index >= 0
                               ? data->day->selected_day_index
                               : 0);
                const int next = (current + direction + count) % count;
                drill.day_index = next;
                drill.day = data->day->days[static_cast<std::size_t>(next)].d;
                drill.hour = -1;
                return;
            }
            static constexpr std::array<int, 12> days{
                31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
            int limit = days[static_cast<std::size_t>(drill.month - 1)];
            const bool leap =
                (drill.year % 4 == 0 && drill.year % 100 != 0) ||
                drill.year % 400 == 0;
            if (drill.month == 2 && leap) {
                limit = 29;
            }
            const int current =
                drill.day > 0 ? drill.day : std::min(local.tm_mday, limit);
            int next = current + direction;
            if (next > limit) {
                next = 1;
            }
            if (next < 1) {
                next = limit;
            }
            drill.day = next;
            drill.day_index = -1;
            drill.hour = -1;
        }
    };

    // 演示用 mock 控制器：只改 ViewState，不含业务。
    // 顶部时间字段：日数上限与直接设值（下拉选值用）。
    const auto day_limit = [](const qimen::CivilTime &time) {
        static constexpr std::array<int, 12> days{31, 28, 31, 30, 31, 30,
                                                  31, 31, 30, 31, 30, 31};
        int limit = days[static_cast<std::size_t>(time.month - 1)];
        const bool leap = (time.year % 4 == 0 && time.year % 100 != 0) ||
                          time.year % 400 == 0;
        if (leap && time.month == 2) {
            limit = 29;
        }
        return limit;
    };
    const auto set_time_value = [&](const std::string &field, int value) {
        const bool birth =
            view.request.pan_type == qimen::PanType::MingLi;
        if (birth && !view.request.mingli_time) {
            view.request.mingli_time = view.request.time;
        }
        qimen::CivilTime &time =
            birth ? *view.request.mingli_time : view.request.time;
        if (field == "year") {
            time.year = std::clamp(value, 1900, 2200);
        } else if (field == "month") {
            time.month = std::clamp(value, 1, 12);
        } else if (field == "day") {
            time.day = std::clamp(value, 1, day_limit(time));
        } else if (field == "hour") {
            time.hour = std::clamp(value, 0, 23);
        } else if (field == "minute") {
            time.minute = std::clamp(value, 0, 59);
        }
        time.day = std::clamp(time.day, 1, day_limit(time));
        if (!birth) {
            view.request.now_year = time.year;
        }
    };
    // A13：方向键步进时间（Qt 同口径：刻盘一刻 10 分钟，其余 1 时辰 = 120 分钟；
    // 命理盘改出生时间）。
    const auto add_clock_minutes = [](qimen::CivilTime &time, int minutes) {
        std::tm tm{};
        tm.tm_year = time.year - 1900;
        tm.tm_mon = time.month - 1;
        tm.tm_mday = time.day;
        tm.tm_hour = time.hour;
        tm.tm_min = time.minute;
        tm.tm_sec = time.second;
        tm.tm_isdst = -1;
        std::time_t stamp = std::mktime(&tm);
        if (stamp == static_cast<std::time_t>(-1)) {
            return;
        }
        stamp += static_cast<std::time_t>(minutes) * 60;
        std::tm out{};
        localtime_r(&stamp, &out);
        time.year = out.tm_year + 1900;
        time.month = out.tm_mon + 1;
        time.day = out.tm_mday;
        time.hour = out.tm_hour;
        time.minute = out.tm_min;
        time.second = 0;
    };
    const auto step_clock = [&](int direction) {
        const int minutes =
            view.request.pan_type == qimen::PanType::Ke ? 10 : 120;
        if (view.request.pan_type == qimen::PanType::MingLi) {
            if (!view.request.mingli_time) {
                view.request.mingli_time = view.request.time;
            }
            add_clock_minutes(*view.request.mingli_time, direction * minutes);
        } else {
            add_clock_minutes(view.request.time, direction * minutes);
            view.request.now_year = view.request.time.year;
        }
        rebuild();
    };
    const IntentSink sink = [&](const Intent &intent) {
        switch (intent.kind) {
        case Intent::Kind::window_control:
            break; // 标题栏按钮由 window_control 回调直接处理
        case Intent::Kind::switch_pan:
            view.request.pan_type = qimen::pan_type_from_value(intent.value);
            view.selected_palace = 0;
            view.show_three_palaces = true;
            view.side_scroll = 0.0f;
            view.side_scroll_target = 0.0f;
            view.side_tab.clear();
            view.side_collapsed.clear();
            view.mingli_panel_scroll.fill(0.0f);
            view.xinpan.reset();
            view.term.reset();
            rebuild();
            break;
        case Intent::Kind::select_palace:
            // 中宫只用于双击切换 Mini，不进入选中态/三宫关系。
            if (intent.value == 5) {
                break;
            }
            if (view.request.pan_type == qimen::PanType::Xin) {
                // 心盘左键始终是“选中并打开单宫编辑器”，同一宫再点也不取消。
                view.selected_palace = intent.value;
            } else {
                view.selected_palace =
                    view.selected_palace == intent.value ? 0 : intent.value;
            }
            view.xinpan.reset();
            if (view.request.pan_type == qimen::PanType::Xin &&
                view.selected_palace != 0 && view.selected_palace != 5 &&
                chart) {
                // 心盘：选中宫后准备布盘草稿（初值取当前宫，原盘底图亦然）。
                const int palace = view.selected_palace;
                const qimen::PalaceData &live = (*chart)[palace];
                const qimen::PalaceData &data =
                    !live.has_any_symbol() && chart->background_palaces
                        ? (*chart->background_palaces)[static_cast<std::size_t>(
                              palace - 1)]
                        : live;
                XinPanDraft draft;
                draft.palace = palace;
                draft.cell.deity = data.deity.value_or("");
                draft.cell.star = data.star.value_or("");
                draft.cell.gate = data.gate.value_or("");
                // 寄宫的两字干拆成第一字 + 第二字（编辑第二字用）。
                const auto split_stem =
                    [](const std::optional<std::string> &stem,
                       std::string &first, std::string &second) {
                        if (!stem || stem->empty()) {
                            return;
                        }
                        first = qimen::utf8::at_str(*stem, 0);
                        if (qimen::utf8::count(*stem) > 1) {
                            second = qimen::utf8::at_str(*stem, 1);
                        }
                    };
                split_stem(data.heaven_stem, draft.cell.heaven_stem,
                           draft.cell.heaven_stem2);
                split_stem(data.earth_stem, draft.cell.earth_stem,
                           draft.cell.earth_stem2);
                view.xinpan = draft;
            }
            rebuild();
            break;
        case Intent::Kind::activate:
            if (!intent.target.starts_with("ctl.history.") &&
                !intent.target.starts_with("ctl.settings.")) {
                selftest.last_activate = intent.target;
            }
            if (intent.target == "ctl.action.save") {
                open_save_dialog();
            } else if (intent.target == "ctl.action.export") {
                // 导出次数排队，实际路径在帧末生成（排重也放在那时）。
                ++pending_exports;
                if (request_frame_cb) {
                    request_frame_cb();
                }
            } else if (intent.target == "ctl.action.history") {
                if (!view.history) {
                    // 重新打开弹层：清掉上次的搜索 / 筛选 / 日期 / 页码。
                    view.history_query.clear();
                    view.history_pan_filter.reset();
                    view.history_date_from.clear();
                    view.history_date_to.clear();
                    view.history_page = 0;
                    view.history_total = 0;
                    view.history_clear_confirm = false;
                    if (view.text_focus.starts_with("history.")) {
                        view.text_focus.clear();
                        view.text_buffer.clear();
                    }
                }
                open_history();
            } else if (intent.target == "ctl.action.settings") {
                open_settings();
            } else if (intent.target == "ctl.detail.gong") {
                if (view.selected_palace != 0) {
                    open_detail(view.selected_palace, false);
                }
            } else if (intent.target == "ctl.detail.geju") {
                if (view.selected_palace != 0) {
                    open_detail(view.selected_palace, true);
                }
            } else if (intent.target == "ctl.detail.close" ||
                       intent.target == "ctl.detail.scrim" ||
                       intent.target == "ctl.detail.center") {
                view.detail.reset();
                rebuild();
            } else if (intent.target.starts_with("ctl.detail.tab.")) {
                if (view.detail && !view.detail->pages.empty()) {
                    const int tab = std::atoi(
                        intent.target
                            .substr(std::string_view("ctl.detail.tab.").size())
                            .c_str());
                    view.detail->tab = std::clamp(
                        tab, 0, static_cast<int>(view.detail->pages.size()) - 1);
                    view.detail->scroll = 0.0f;
                }
                rebuild();
            } else if (intent.target.starts_with("ctl.field.") &&
                       intent.target.ends_with(".pick")) {
                const std::string field = intent.target.substr(
                    10, intent.target.size() - 10 - 5);
                if (view.time_picker == field) {
                    view.time_picker.clear();
                } else {
                    view.time_picker = field;
                    view.time_picker_scroll = 0.0f;
                    view.term.reset();
                    view.detail.reset();
                    view.history.reset();
                    view.settings.reset();
                    view.history_save.reset();
                }
                rebuild();
                if (request_frame_cb) {
                    request_frame_cb();
                }
            } else if (intent.target == "ctl.time.picker.close" ||
                       intent.target == "ctl.time.picker.scrim" ||
                       intent.target == "ctl.time.picker.center") {
                view.time_picker.clear();
                rebuild();
            } else if (intent.target.starts_with("ctl.time.option.")) {
                if (!view.time_picker.empty()) {
                    const int value = std::atoi(
                        intent.target
                            .substr(std::string_view("ctl.time.option.").size())
                            .c_str());
                    set_time_value(view.time_picker, value);
                    view.time_picker.clear();
                    rebuild();
                    if (request_frame_cb) {
                        request_frame_cb();
                    }
                }
            } else if (intent.target.starts_with("ctl.side.tab.")) {
                view.side_tab = intent.target.substr(
                    std::string_view("ctl.side.tab.").size());
                view.side_scroll = 0.0f;
                view.side_scroll_target = 0.0f;
                rebuild();
                if (request_frame_cb) {
                    request_frame_cb();
                }
            } else if (intent.target.starts_with("ctl.side.collapse.")) {
                const std::string card = intent.target.substr(
                    std::string_view("ctl.side.collapse.").size());
                const auto found = std::find(view.side_collapsed.begin(),
                                             view.side_collapsed.end(), card);
                if (found != view.side_collapsed.end()) {
                    view.side_collapsed.erase(found);
                } else {
                    view.side_collapsed.push_back(card);
                }
                rebuild();
                if (request_frame_cb) {
                    request_frame_cb();
                }
            } else if (intent.target == "ctl.mini") {
                toggle_mini();
            } else if (intent.target == "ctl.settings.about") {
                open_about();
            } else if (intent.target == "ctl.about.close" ||
                       intent.target == "ctl.about.scrim" ||
                       intent.target == "ctl.about.center") {
                view.about.reset();
                rebuild();
            } else if (intent.target == "ctl.settings.close" ||
                       intent.target == "ctl.settings.scrim" ||
                       intent.target == "ctl.settings.center") {
                view.settings.reset();
                rebuild();
            } else if (intent.target == "ctl.settings.theme") {
                cycle_theme();
                if (request_frame_cb) {
                    request_frame_cb();
                }
            } else if (intent.target == "ctl.settings.reset") {
                reset_fonts();
            } else if (intent.target.starts_with("ctl.settings.font.")) {
                std::string rest = intent.target.substr(
                    std::string_view("ctl.settings.font.").size());
                int direction = 1;
                if (rest.ends_with(".prev")) {
                    direction = -1;
                    rest.resize(rest.size() - 5);
                } else if (rest.ends_with(".next")) {
                    rest.resize(rest.size() - 5);
                }
                cycle_font(rest, direction);
            } else if (intent.target == "ctl.history.search") {
                if (view.history_activity == HistoryActivity::idle) {
                    view.text_focus = "history.search";
                    view.text_buffer = view.history_query;
                }
                rebuild();
                if (request_frame_cb) {
                    request_frame_cb();
                }
            } else if (intent.target == "ctl.history.page.prev" ||
                       intent.target == "ctl.history.page.next") {
                if (view.history_activity != HistoryActivity::idle) {
                    break;
                }
                const int pages =
                    view.history_total > 0
                        ? (view.history_total + kHistoryPageSize - 1) /
                              kHistoryPageSize
                        : 1;
                const int next =
                    view.history_page +
                    (intent.target.ends_with(".prev") ? -1 : 1);
                view.history_page = std::clamp(next, 0, std::max(0, pages - 1));
                open_history();
            } else if (intent.target == "ctl.history.date.from" ||
                       intent.target == "ctl.history.date.to") {
                if (view.history_activity == HistoryActivity::idle) {
                    const bool from = intent.target.ends_with(".from");
                    view.text_focus =
                        from ? "history.date.from" : "history.date.to";
                    view.text_buffer =
                        from ? view.history_date_from : view.history_date_to;
                }
                rebuild();
                if (request_frame_cb) {
                    request_frame_cb();
                }
            } else if (intent.target == "ctl.history.date.clear") {
                if (view.history_activity == HistoryActivity::idle) {
                    view.history_date_from.clear();
                    view.history_date_to.clear();
                    view.history_page = 0;
                    view.history_message.clear();
                    open_history();
                }
            } else if (intent.target == "ctl.history.filter") {
                if (view.history_activity == HistoryActivity::idle) {
                    const auto &order = palette::pan_types;
                    if (!view.history_pan_filter) {
                        view.history_pan_filter =
                            qimen::pan_type_value(order.front());
                    } else {
                        bool cleared = false;
                        for (std::size_t at = 0; at < order.size(); ++at) {
                            if (qimen::pan_type_value(order[at]) !=
                                *view.history_pan_filter) {
                                continue;
                            }
                            if (at + 1 < order.size()) {
                                view.history_pan_filter =
                                    qimen::pan_type_value(order[at + 1]);
                            } else {
                                view.history_pan_filter.reset();
                                cleared = true;
                            }
                            break;
                        }
                        (void)cleared;
                    }
                    view.history_page = 0;
                    view.history_clear_confirm = false;
                    open_history();
                }
            } else if (intent.target == "ctl.history.clear") {
                if (view.history_activity == HistoryActivity::idle) {
                    view.history_clear_confirm = true;
                    rebuild();
                    if (request_frame_cb) {
                        request_frame_cb();
                    }
                }
            } else if (intent.target == "ctl.history.clear.confirm") {
                if (view.history_activity == HistoryActivity::idle) {
                    confirm_clear_history();
                }
            } else if (intent.target == "ctl.history.clear.cancel") {
                view.history_clear_confirm = false;
                rebuild();
            } else if (intent.target == "ctl.history.export") {
                export_history_json();
            } else if (intent.target == "ctl.history.import") {
                import_history_json();
            } else if (intent.target.starts_with("ctl.history.fav.")) {
                const std::string id = intent.target.substr(
                    std::string_view("ctl.history.fav.").size());
                if (view.history &&
                    view.history_activity == HistoryActivity::idle) {
                    for (const HistoryEntry &entry : *view.history) {
                        if (entry.id == id) {
                            history_update_meta(id, entry.title, entry.note,
                                                !entry.favorite);
                            break;
                        }
                    }
                }
            } else if (intent.target.starts_with("ctl.history.note.commit.")) {
                const std::string id = intent.target.substr(
                    std::string_view("ctl.history.note.commit.").size());
                if (view.history &&
                    view.history_activity == HistoryActivity::idle) {
                    for (const HistoryEntry &entry : *view.history) {
                        if (entry.id == id) {
                            history_update_meta(id, entry.title,
                                                view.text_buffer,
                                                entry.favorite);
                            break;
                        }
                    }
                }
                if (view.text_focus.starts_with("history.note:")) {
                    view.text_focus.clear();
                    view.text_buffer.clear();
                }
                rebuild();
            } else if (intent.target.starts_with("ctl.history.note.cancel.")) {
                if (view.text_focus.starts_with("history.note:")) {
                    view.text_focus.clear();
                    view.text_buffer.clear();
                }
                rebuild();
            } else if (intent.target.starts_with("ctl.history.note.")) {
                const std::string id = intent.target.substr(
                    std::string_view("ctl.history.note.").size());
                if (view.history &&
                    view.history_activity == HistoryActivity::idle &&
                    view.text_focus != "history.note:" + id) {
                    for (const HistoryEntry &entry : *view.history) {
                        if (entry.id == id) {
                            view.text_focus = "history.note:" + id;
                            view.text_buffer = entry.note;
                            break;
                        }
                    }
                }
                rebuild();
                if (request_frame_cb) {
                    request_frame_cb();
                }
            } else if (intent.target == "ctl.history.save.title" ||
                       intent.target == "ctl.history.save.note") {
                if (view.history_save) {
                    const bool title = intent.target.ends_with(".title");
                    view.text_focus =
                        title ? "history.save.title" : "history.save.note";
                    view.text_buffer =
                        title ? view.history_save->title
                              : view.history_save->note;
                    rebuild();
                    if (request_frame_cb) {
                        request_frame_cb();
                    }
                }
            } else if (intent.target == "ctl.history.save.confirm") {
                confirm_save();
            } else if (intent.target == "ctl.history.save.cancel" ||
                       intent.target == "ctl.history.save.scrim") {
                view.history_save.reset();
                view.text_focus.clear();
                view.text_buffer.clear();
                rebuild();
            } else if (intent.target == "ctl.settings.archive.export") {
                export_archive();
            } else if (intent.target == "ctl.settings.archive.import") {
                import_archive();
            } else if (intent.target == "ctl.history.close" ||
                       intent.target == "ctl.history.scrim" ||
                       intent.target == "ctl.history.center") {
                view.history.reset();
                view.history_message.clear();
                view.history_query.clear();
                view.history_pan_filter.reset();
                view.history_date_from.clear();
                view.history_date_to.clear();
                view.history_page = 0;
                view.history_total = 0;
                view.history_clear_confirm = false;
                view.history_save.reset();
                if (view.text_focus.starts_with("history.")) {
                    view.text_focus.clear();
                    view.text_buffer.clear();
                }
                rebuild();
            } else if (intent.target == "ctl.history.retry") {
                if (view.history_activity == HistoryActivity::idle) {
                    open_history();
                }
            } else if (intent.target.starts_with("ctl.history.delete.")) {
                if (view.history_activity != HistoryActivity::idle) {
                    break;
                }
                const std::string_view prefix = "ctl.history.delete.";
                const std::string id = intent.target.substr(prefix.size());
                if (!remote_history) {
                    auto removed = history_store.remove(id);
                    if (!removed) {
                        view.history_message = removed.error();
                        show_notice("删除失败：" + removed.error(), true);
                        std::fprintf(stderr, "history delete failed: %s\n",
                                     removed.error().c_str());
                        rebuild();
                    } else {
                        view.history_message.clear();
                        show_notice("已删除");
                        if (view.history) {
                            refresh_history();
                        } else {
                            rebuild();
                        }
                    }
                } else {
                    const auto generation = ++history_generation;
                    start_history_job(
                        HistoryActivity::deleting, [&, generation, id] {
                            auto removed = history_store.remove(id);
                            post_main(
                                [&, generation, id,
                                 removed = std::move(removed)]() mutable {
                                    if (generation != history_generation) {
                                        return;
                                    }
                                    view.history_activity =
                                        HistoryActivity::idle;
                                    if (!removed) {
                                        view.history_message =
                                            removed.error();
                                        show_notice("删除失败：" + removed.error(),
                                            true);
                                        std::fprintf(
                                            stderr,
                                            "history delete failed: %s\n",
                                            removed.error().c_str());
                                    } else {
                                        view.history_message.clear();
                                        show_notice("已删除");
                                        if (view.history) {
                                            std::erase_if(
                                                *view.history,
                                                [&](const HistoryEntry &e) {
                                                    return e.id == id;
                                                });
                                        }
                                    }
                                    rebuild();
                                    if (request_frame_cb) {
                                        request_frame_cb();
                                    }
                                });
                        });
                }
            } else if (intent.target.starts_with("ctl.history.item.")) {
                if (view.history_activity != HistoryActivity::idle) {
                    break;
                }
                const std::string_view prefix = "ctl.history.item.";
                const std::string id = intent.target.substr(prefix.size());
                if (!remote_history) {
                    auto loaded = history_store.load(id);
                    if (!loaded) {
                        view.history_message = loaded.error();
                        show_notice("恢复失败：" + loaded.error(), true);
                        std::fprintf(stderr, "history load failed: %s\n",
                                     loaded.error().c_str());
                        rebuild();
                    } else if (!apply_snapshot(*loaded)) {
                        view.history_message = "invalid snapshot";
                        show_notice("历史快照无效", true);
                        std::fprintf(stderr,
                                     "history snapshot is invalid\n");
                        rebuild();
                    } else {
                        show_notice("已恢复");
                        rebuild();
                    }
                } else {
                    const auto generation = ++history_generation;
                    start_history_job(
                        HistoryActivity::loading, [&, generation, id] {
                            auto loaded = history_store.load(id);
                            post_main(
                                [&, generation,
                                 loaded = std::move(loaded)]() mutable {
                                    if (generation != history_generation) {
                                        return;
                                    }
                                    view.history_activity =
                                        HistoryActivity::idle;
                                    if (!loaded) {
                                        view.history_message =
                                            loaded.error();
                                        show_notice("恢复失败：" + loaded.error(),
                                            true);
                                        std::fprintf(
                                            stderr,
                                            "history load failed: %s\n",
                                            loaded.error().c_str());
                                    } else if (!view.history) {
                                        // 弹层已关闭：不恢复，也不占用更久。
                                    } else if (!apply_snapshot(*loaded)) {
                                        view.history_message =
                                            "invalid snapshot";
                                        show_notice("历史快照无效", true);
                                        std::fprintf(
                                            stderr,
                                            "history snapshot is invalid\n");
                                    } else {
                                        show_notice("已恢复");
                                    }
                                    rebuild();
                                    if (request_frame_cb) {
                                        request_frame_cb();
                                    }
                                });
                        });
                }
            } else {
                std::fprintf(stderr, "intent: activate %s（后端未接）\n",
                             intent.target.c_str());
            }
            break;
        case Intent::Kind::scroll: {
            ++selftest.scroll_intents;
            float maximum = 0.0f;
            if (plan) {
                if (const xun::SolvedNode *scroller =
                        xun::find_node(plan->root, "side.scroll")) {
                    maximum = std::max(0.0f, scroller->scroll_extent_height -
                                                scroller->content.height);
                }
            }
            view.side_scroll_target = std::clamp(
                view.side_scroll_target + static_cast<float>(intent.value),
                0.0f, maximum);
            if (!animate) {
                view.side_scroll = view.side_scroll_target;
            }
            rebuild();
            break;
        }
        case Intent::Kind::step_field: {
            const bool birth =
                intent.target.starts_with("ctl.mingli.") ||
                (view.request.pan_type == qimen::PanType::MingLi &&
                 (intent.target.starts_with("ctl.field.") ||
                  intent.target == "ctl.time.now"));
            if (birth && !view.request.mingli_time) {
                view.request.mingli_time = view.request.time;
            }
            qimen::CivilTime &time =
                birth ? *view.request.mingli_time : view.request.time;
            if (intent.target == "ctl.time.now") {
                const std::time_t now = std::time(nullptr);
                std::tm local{};
                localtime_r(&now, &local);
                time = {local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                        local.tm_hour, local.tm_min, 0};
            } else {
                static constexpr std::array<std::string_view, 5> names{
                    "year", "month", "day", "hour", "minute"};
                const std::array<int *, 5> fields{
                    &time.year, &time.month, &time.day, &time.hour,
                    &time.minute};
                const int steps = intent.value;
                for (std::size_t index = 0; index < names.size(); ++index) {
                    if (intent.target.find(names[index]) ==
                        std::string::npos) {
                        continue;
                    }
                    int &field = *fields[index];
                    switch (index) {
                    case 0: // 年
                        field = std::clamp(field + steps, 1900, 2200);
                        break;
                    case 1: // 月
                        field = ((field - 1 + steps) % 12 + 12) % 12 + 1;
                        break;
                    case 2: { // 日：不超过当月天数
                        static constexpr std::array<int, 12> days{
                            31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
                        int limit = days[static_cast<std::size_t>(
                            time.month - 1)];
                        const bool leap =
                            (time.year % 4 == 0 && time.year % 100 != 0) ||
                            time.year % 400 == 0;
                        if (leap && time.month == 2) {
                            limit = 29;
                        }
                        field = std::clamp(field + steps, 1, limit);
                        break;
                    }
                    case 3: // 时
                        field = ((field + steps) % 24 + 24) % 24;
                        break;
                    default: // 分
                        field = ((field + steps) % 60 + 60) % 60;
                        break;
                    }
                    break;
                }
            }
            if (!birth) {
                view.request.now_year = time.year;
            }
            rebuild();
            break;
        }
        case Intent::Kind::set_rotation:
            view.rotation =
                view.rotation == intent.value ? 0 : intent.value;
            rebuild();
            break;
        case Intent::Kind::cycle_cr: {
            // 穿壬起课参数：循环选项（取值与 Qt 版对话框一致）。
            const auto cycle = [](std::string &value,
                                  std::span<const std::string_view> options) {
                std::size_t index = options.size();
                for (std::size_t at = 0; at < options.size(); ++at) {
                    if (value == options[at]) {
                        index = at;
                    }
                }
                index = index == options.size() ? 0 : (index + 1) % options.size();
                value = std::string(options[index]);
            };
            const auto cycle_optional =
                [&cycle](std::optional<std::string> &value,
                         std::span<const std::string_view> options) {
                    std::string current = value.value_or("");
                    cycle(current, options);
                    value = current.empty() ? std::nullopt
                                            : std::optional<std::string>(current);
                };
            static const std::vector<std::string_view> stems =
                [] {
                    std::vector<std::string_view> v;
                    v.push_back("");
                    for (std::string_view s : qimen::names::kHeavenStems) v.push_back(s);
                    for (std::string_view z : qimen::names::kEarthBranches) v.push_back(z);
                    return v;
                }();
            static const std::vector<std::string_view> jiazi =
                [] {
                    std::vector<std::string_view> v;
                    v.push_back("");
                    for (std::string_view gz : qimen::names::sixty_jia_zi()) v.push_back(gz);
                    return v;
                }();
            static constexpr std::array<std::string_view, 3> guiren{
                "自动", "阳贵", "阴贵"};
            static constexpr std::array<std::string_view, 2> shike{"时家", "刻家"};
            if (intent.target.ends_with("yongshen")) {
                cycle_optional(view.request.yong_shen, stems);
            } else if (intent.target.ends_with("guiren")) {
                cycle(view.request.gui_ren, guiren);
            } else if (intent.target.ends_with("nianming")) {
                cycle_optional(view.request.nian_ming, jiazi);
            } else if (intent.target.ends_with("shike")) {
                cycle(view.request.shi_ke, shike);
            } else if (intent.target.ends_with("ziju")) {
                cycle(view.request.zi_ju, qimen::names::kCustomJuOptions);
            }
            rebuild();
            break;
        }
        case Intent::Kind::edit_name: {
            if (intent.target == "open") {
                view.text_focus = "name";
                view.text_buffer = view.request.name.value_or("");
            } else if (intent.target == "commit") {
                if (view.text_focus == "name") {
                    view.text_focus.clear();
                }
                view.request.name = view.text_buffer.empty()
                                        ? std::nullopt
                                        : std::optional<std::string>(
                                              view.text_buffer);
                view.text_buffer.clear();
            } else if (view.text_focus == "name") {
                view.text_focus.clear();
                view.text_buffer.clear();
            }
            rebuild(); // 文本输入的开关由帧回调按 text_focus 处理
            break;
        }
        case Intent::Kind::set_ju:
            palette::apply_custom_ju(view.request, intent.value);
            rebuild();
            break;
        case Intent::Kind::cycle_param: {
            qimen::ChartDataOptions &request = view.request;
            const int direction = intent.value < 0 ? -1 : 1;
            if (intent.target == "ctl.jinkou.jiang") {
                request.jinkou_jiang_mode =
                    request.jinkou_jiang_mode == 0 ? 1 : 0;
                rebuild();
                break;
            }
            if (intent.target.starts_with("ctl.mingli.drill.pick.")) {
                const std::string_view prefix = "ctl.mingli.drill.pick.";
                const std::string rest =
                    intent.target.substr(prefix.size());
                const std::size_t dot = rest.find('.');
                if (dot != std::string::npos) {
                    const std::string kind = rest.substr(0, dot);
                    const int value = std::atoi(rest.substr(dot + 1).c_str());
                    MingLiDrill &drill = view.mingli_drill;
                    const qimen::analysis::MingLiViewData *data =
                        view.mingli_drill_view ? &*view.mingli_drill_view
                                               : nullptr;
                    const int default_year =
                        data != nullptr ? data->dayun.selected_year
                                        : view.request.now_year;
                    if (kind == "dayun") {
                        drill.dayun = std::clamp(value, 0, 9);
                        drill.year = 0;
                        drill.day_index = -1;
                        drill.hour = -1;
                    } else if (kind == "year") {
                        // 列式表用 year.<column>.<year>（同一流年可能落在小运与大运
                        // 两列里）；旧网格用 year.<year>。
                        const std::string arg = rest.substr(dot + 1);
                        const std::size_t second = arg.find('.');
                        if (second != std::string::npos) {
                            const int column =
                                std::atoi(arg.substr(0, second).c_str());
                            drill.year =
                                std::atoi(arg.substr(second + 1).c_str());
                            drill.dayun = std::clamp(column, 0, 9);
                        } else {
                            drill.year = value;
                        }
                        drill.day_index = -1;
                        drill.hour = -1;
                    } else if (kind == "month") {
                        if (drill.year <= 0) {
                            drill.year = default_year;
                        }
                        drill.month = std::clamp(value, 1, 12);
                        drill.day = 0;
                        drill.day_index = -1;
                        drill.hour = -1;
                    } else if (kind == "day") {
                        if (drill.year <= 0) {
                            drill.year = default_year;
                        }
                        if (data != nullptr && data->day &&
                            value >= 0 &&
                            value < static_cast<int>(data->day->days.size())) {
                            drill.day_index = value;
                            drill.day =
                                data->day->days[static_cast<std::size_t>(value)].d;
                        } else {
                            drill.day = std::max(1, value);
                            drill.day_index = -1;
                        }
                        drill.hour = -1;
                    } else if (kind == "hour") {
                        drill.hour = value;
                    }
                }
                rebuild();
                break;
            }
            if (intent.target.starts_with("ctl.mingli.drill.")) {
                step_mingli_drill(intent.target, direction);
                rebuild();
                break;
            }
            if (intent.target.starts_with("ctl.degree")) {
                request.degree = (request.degree + direction * 5 + 360) % 360;
            } else if (intent.target.starts_with("ctl.year")) {
                const int base = request.shanxiang_year >= 1900
                                     ? request.shanxiang_year
                                     : request.time.year;
                request.shanxiang_year =
                    std::clamp(base + direction, 1900, 2200);
            } else if (intent.target.starts_with("ctl.gender")) {
                request.gender = request.gender == "乾造" ? "坤造" : "乾造";
            } else if (intent.target.starts_with("ctl.shike")) {
                request.shi_ke = request.shi_ke == "时家" ? "刻家" : "时家";
            } else if (intent.target.starts_with("ctl.guiren")) {
                static constexpr std::array<std::string_view, 3> options{
                    "自动", "阳贵", "阴贵"};
                std::size_t index = 0;
                for (std::size_t at = 0; at < options.size(); ++at) {
                    if (request.gui_ren == options[at]) {
                        index = at;
                    }
                }
                request.gui_ren =
                    std::string(options[(index + 1) % options.size()]);
            }
            rebuild();
            break;
        }
        case Intent::Kind::show_term: {
            TermPopup popup;
            popup.key = intent.target;
            if (const auto entry = terms.lookup(intent.target)) {
                popup.title = entry->title;
                popup.paragraphs = entry->paragraphs;
                popup.blocks = entry->blocks;
            } else {
                popup.title = intent.target;
                popup.paragraphs.push_back("暂无释义");
            }
            view.term = std::move(popup);
            view.detail.reset();
            view.settings.reset();
            view.history.reset();
            view.history_save.reset();
            view.about.reset();
            view.term_closing = false;
            view.term_fade = 1.0f;
            if (animate) {
                view.term_fade = 0.0f;
                term_fade_start = clock_now();
            }
            rebuild();
            break;
        }
        case Intent::Kind::dismiss_term:
            if (view.term && animate) {
                view.term_closing = true;
                term_fade_start = clock_now();
            } else {
                view.term.reset();
            }
            rebuild();
            break;
        case Intent::Kind::edit_xinpan: {
            if (!view.xinpan || !chart) {
                break;
            }
            qimen::XinPanCell &cell = view.xinpan->cell;
            // 按钮式选值（Qt 五组按钮）：target = "ctl.xinpan.<field>"，
            // value = 选项下标（0 起）。选干会清掉寄宫次干（JS/Qt 同款）。
            const auto pick = [&](std::string &value,
                                  std::span<const std::string_view> options) {
                if (intent.value >= 0 &&
                    static_cast<std::size_t>(intent.value) < options.size()) {
                    value = std::string(
                        options[static_cast<std::size_t>(intent.value)]);
                }
            };
            const auto tail8 = [](const std::array<std::string_view, 9> &all) {
                return std::span<const std::string_view>(all).subspan(1);
            };
            if (intent.target == "ctl.xinpan.deity") {
                pick(cell.deity,
                     tail8(chart->yin_yang == "阴"
                               ? qimen::names::kDeityAbbrYin
                               : qimen::names::kDeityAbbrYang));
            } else if (intent.target == "ctl.xinpan.star") {
                pick(cell.star, tail8(qimen::names::kStarAbbr));
            } else if (intent.target == "ctl.xinpan.gate") {
                pick(cell.gate, tail8(qimen::names::kGateAbbr));
            } else if (intent.target == "ctl.xinpan.heaven_stem") {
                pick(cell.heaven_stem, qimen::names::kSixYiAndThreeQi);
                cell.heaven_stem2.clear();
            } else if (intent.target == "ctl.xinpan.earth_stem") {
                pick(cell.earth_stem, qimen::names::kSixYiAndThreeQi);
                cell.earth_stem2.clear();
            }
            rebuild();
            break;
        }
        case Intent::Kind::apply_xinpan: {
            if (!view.xinpan || !chart) {
                break;
            }
            const int palace = view.xinpan->palace;
            if (intent.target.starts_with("ctl.xinpan.kun2.")) {
                const std::size_t index =
                    intent.target.ends_with(".1") ? 1 : 0;
                const std::string &option =
                    view.xinpan_kun2_options[index];
                if (!option.empty()) {
                    view.xinpan->cell.earth_stem =
                        qimen::utf8::at_str(option, 0);
                    view.xinpan->cell.earth_stem2 =
                        qimen::utf8::count(option) > 1
                            ? qimen::utf8::at_str(option, 1)
                            : std::string{};
                }
                rebuild();
                break;
            }
            if (intent.target.ends_with("apply")) {
                if (!qimen::apply_xinpan_cell(*chart, palace,
                                              view.xinpan->cell)) {
                    std::fprintf(stderr, "apply_xinpan_cell 未应用\n");
                } else {
                    source.remember(view.request, view.jinkou_difen, *chart);
                    const std::string key = request_key();
                    if (!xinpan_overlay ||
                        xinpan_overlay->request_key != key) {
                        xinpan_overlay = XinPanOverlay{.request_key = key};
                    }
                    XinPanOperation operation;
                    operation.palace = palace;
                    operation.cell = view.xinpan->cell;
                    xinpan_overlay->operations.push_back(std::move(operation));
                    view.xinpan.reset();
                }
            } else if (intent.target.ends_with("fill")) {
                qimen::XinPanFillInput input;
                input.anchor_palace = palace;
                input.is_yin = chart->yin_yang == "阴";
                input.si_zhu = chart->pillars;
                input.anchor = view.xinpan->cell;
                const qimen::XinPanFillResult fill =
                    xinpan_source.fill(input);
                if (fill.error.empty()) {
                    (void)qimen::apply_xinpan_fill(*chart, fill);
                    source.remember(view.request, view.jinkou_difen, *chart);
                    const std::string key = request_key();
                    if (!xinpan_overlay ||
                        xinpan_overlay->request_key != key) {
                        xinpan_overlay = XinPanOverlay{.request_key = key};
                    }
                    XinPanOperation operation;
                    operation.fill = true;
                    operation.palace = palace;
                    operation.fill_result = fill;
                    xinpan_overlay->operations.push_back(std::move(operation));
                    view.xinpan.reset();
                } else {
                    std::fprintf(stderr, "心盘推算失败: %s\n",
                                 fill.error.c_str());
                }
            } else if (intent.target.ends_with("clear")) {
                source.forget(view.request, view.jinkou_difen);
                xinpan_overlay.reset();
                pending_xinpan.reset();
                if (const auto fresh =
                        source.fetch(view.request, view.jinkou_difen)) {
                    chart = *fresh;
                    register_leaves(resources, *theme, *chart, view);
                }
            }
            rebuild();
            break;
        }
        case Intent::Kind::toggle_display: {
            const std::string &target = intent.target;
            // 外圈六种互锁：再点一次同一个等于关掉。
            const auto toggle_ring = [&view](RingMode mode) {
                view.ring_mode = view.ring_mode == mode ? RingMode::none : mode;
            };
            if (target == "ctl.tool.tianmen") {
                toggle_ring(RingMode::tianmen);
            } else if (target == "ctl.tool.xuannv") {
                toggle_ring(RingMode::xuannv);
            } else if (target == "ctl.tool.general_year") {
                toggle_ring(RingMode::general_year);
            } else if (target == "ctl.tool.general_month") {
                toggle_ring(RingMode::general_month);
            } else if (target == "ctl.tool.general_day") {
                toggle_ring(RingMode::general_day);
            } else if (target == "ctl.tool.general_hour") {
                toggle_ring(RingMode::general_hour);
            } else if (target == "ctl.tool.life") {
                view.show_life_stage = !view.show_life_stage;
            } else if (target == "ctl.tool.earth") {
                view.show_earth_deity = !view.show_earth_deity;
            } else if (target == "ctl.tool.human") {
                view.show_human_deity = !view.show_human_deity;
            } else if (target == "ctl.theme") {
                view.dark = !view.dark;
                options.theme_name = view.dark ? "dark" : "light";
                view.theme_name = options.theme_name;
                options.theme_text.reset();
                theme_dirty = true;
            } else if (target == "ctl.tool.clear") {
                source.forget(view.request, view.jinkou_difen);
                xinpan_overlay.reset();
                pending_xinpan.reset();
                if (const auto fresh =
                        source.fetch(view.request, view.jinkou_difen)) {
                    chart = *fresh;
                    register_leaves(resources, *theme, *chart, view);
                }
                view.xinpan.reset();
            }
            rebuild();
            break;
        }
        case Intent::Kind::set_time: {
            qimen::CivilTime &time = view.request.time;
            int year = 0, month = 0, day = 0, hour = 0, minute = 0;
            if (std::sscanf(intent.target.c_str(), "%d-%d-%d %d:%d", &year,
                            &month, &day, &hour, &minute) == 5) {
                time = {year, month, day, hour, minute, 0};
                view.request.now_year = time.year;
                rebuild();
            }
            break;
        }
        case Intent::Kind::set_jinkou:
            view.jinkou_difen = intent.value;
            rebuild();
            break;
        case Intent::Kind::select_subchart:
            view.request.shanxiang_variant = intent.value;
            rebuild();
            break;
        }
    };

    // 节点 id → 意图。鼠标点击与 LAP 的 invoke 共用这一条分发。
    const auto dispatch_target = [&](const std::string &target) {
        if (target == "popup.scrim" || target == "popup.card.close") {
            sink(Intent{.kind = Intent::Kind::dismiss_term, .target = target});
        } else if (target.starts_with("nav.pan.")) {
            const qimen::PanType pan = qimen::pan_type_from_save_mode(
                std::string_view(target).substr(8));
            sink(Intent{.kind = Intent::Kind::switch_pan,
                        .target = target,
                        .value = qimen::pan_type_value(pan)});
        } else if (const int palace = palace_of(target); palace != 0) {
            sink(Intent{.kind = Intent::Kind::select_palace,
                        .target = target,
                        .value = palace});
        } else if (target.starts_with("ctl.field.")) {
            if (target.ends_with(".pick")) {
                sink(Intent{.kind = Intent::Kind::activate, .target = target});
            } else {
                sink(Intent{.kind = Intent::Kind::step_field,
                            .target = target,
                            .value = target.ends_with(".prev") ? -1 : 1});
            }
        } else if (target == "ctl.time.now") {
            sink(Intent{.kind = Intent::Kind::step_field,
                        .target = target,
                        .value = 0});
        } else if (target.starts_with("ctl.time.")) {
            sink(Intent{.kind = Intent::Kind::activate, .target = target});
        } else if (target == "ctl.ju.prev" || target == "ctl.ju.next") {
            const int index = palette::custom_ju_index(view.request);
            sink(Intent{.kind = Intent::Kind::set_ju,
                        .target = target,
                        .value = index + (target == "ctl.ju.prev" ? -1 : 1)});
        } else if (target == "ctl.mini") {
            sink(Intent{.kind = Intent::Kind::activate, .target = target});
        } else if (target.starts_with("ctl.action.")) {
            sink(Intent{.kind = Intent::Kind::activate, .target = target});
        } else if (target.starts_with("ctl.history.")) {
            sink(Intent{.kind = Intent::Kind::activate, .target = target});
        } else if (target.starts_with("ctl.settings.")) {
            sink(Intent{.kind = Intent::Kind::activate, .target = target});
        } else if (target == "ctl.jinkou.help") {
            sink(Intent{.kind = Intent::Kind::show_term,
                        .target = "help:jinkou"});
        } else if (target == "ctl.jinkou.jiang") {
            sink(Intent{.kind = Intent::Kind::cycle_param,
                        .target = target,
                        .value = 1});
        } else if (target.starts_with("ctl.jinkou.")) {
            const std::size_t dot = target.rfind('.');
            sink(Intent{.kind = Intent::Kind::set_jinkou,
                        .target = target,
                        .value = std::atoi(target.substr(dot + 1).c_str())});
        } else if (target.starts_with("ctl.subchart.year.")) {
            const int offset = std::atoi(target.substr(18).c_str());
            if (offset >= 0 && offset <= 2) {
                view.subchart_year_offset = offset;
            }
            if (view.subchart_degree >= 0) {
                view.subchart_year =
                    local_civil_year() +
                    std::clamp(view.subchart_year_offset, 0, 2);
                view.subcharts =
                    qimen::compute_shanxiang(view.subchart_degree,
                                             view.subchart_year);
            }
            rebuild();
        } else if (target == "ctl.subchart.degree.prev" ||
                   target == "ctl.subchart.degree.next") {
            if (view.subchart_degree < 0 && chart && chart->shan_xiang) {
                view.subchart_degree = chart->shan_xiang->degree;
            }
            if (view.subchart_degree >= 0) {
                const int direction =
                    target.ends_with(".prev") ? -1 : 1;
                view.subchart_degree =
                    (view.subchart_degree + direction * 5 + 360) % 360;
                view.subchart_year =
                    local_civil_year() +
                    std::clamp(view.subchart_year_offset, 0, 2);
                view.subcharts =
                    qimen::compute_shanxiang(view.subchart_degree,
                                             view.subchart_year);
            }
            rebuild();
        } else if (target.starts_with("ctl.sub.")) {
            const std::size_t dot = target.rfind('.');
            sink(Intent{.kind = Intent::Kind::select_subchart,
                        .target = target,
                        .value = std::atoi(target.substr(dot + 1).c_str())});
        } else if (target.starts_with("ctl.detail.") ||
                   target.starts_with("ctl.side.") ||
                   target.starts_with("ctl.about.")) {
            sink(Intent{.kind = Intent::Kind::activate, .target = target});
        } else if (target == "ctl.theme") {
            view.dark = !view.dark;
            options.theme_name = view.dark ? "dark" : "light";
            view.theme_name = options.theme_name;
            options.theme_text.reset();
            theme_dirty = true;
            rebuild();
        } else if (target.starts_with("ctl.rot.")) {
            sink(Intent{.kind = Intent::Kind::set_rotation,
                        .target = target,
                        .value = std::atoi(target.substr(8).c_str())});
        } else if (target.starts_with("ctl.cr.")) {
            sink(Intent{.kind = Intent::Kind::cycle_cr, .target = target});
        } else if (target == "ctl.name") {
            sink(Intent{.kind = Intent::Kind::edit_name, .target = "open"});
        } else if (target.starts_with("ctl.tool.")) {
            sink(Intent{.kind = Intent::Kind::toggle_display,
                        .target = target});
        } else if (target.starts_with("ctl.mingli.shi_shen.") ||
                   target.starts_with("ctl.mingli.na_yin.") ||
                   target.starts_with("ctl.mingli.shensha.")) {
            // A10：命理十神 / 纳音 / 神煞 → 术语弹层（TermSource 键）。
            if (chart && chart->ming_li) {
                const qimen::MingLiData &ming = *chart->ming_li;
                if (target.starts_with("ctl.mingli.shi_shen.")) {
                    const int at = std::atoi(
                        target.substr(target.rfind('.') + 1).c_str());
                    if (at >= 0 && at < 4 && !ming.ten_gods[at].empty()) {
                        sink(Intent{.kind = Intent::Kind::show_term,
                                    .target =
                                        "shi_shen:" + ming.ten_gods[at]});
                    }
                } else if (target.starts_with("ctl.mingli.na_yin.")) {
                    const std::string key = target.substr(
                        std::string_view("ctl.mingli.na_yin.").size());
                    std::string name;
                    if (key == "taiyuan") {
                        name = ming.tai_yuan_na_yin;
                    } else if (key == "minggong") {
                        name = ming.ming_gong_na_yin;
                    } else if (key == "shengong") {
                        name = ming.shen_gong_na_yin;
                    } else if (key.size() == 1 && key[0] >= '0' &&
                               key[0] <= '3') {
                        name = ming.na_yin[key[0] - '0'];
                    }
                    if (!name.empty()) {
                        sink(Intent{.kind = Intent::Kind::show_term,
                                    .target = "na_yin:" + name});
                    }
                } else {
                    const std::string rest = target.substr(
                        std::string_view("ctl.mingli.shensha.").size());
                    const std::size_t dot = rest.find('.');
                    const int at = std::atoi(rest.substr(0, dot).c_str());
                    const int index =
                        dot == std::string::npos
                            ? -1
                            : std::atoi(rest.substr(dot + 1).c_str());
                    if (at >= 0 && at < 4 && index >= 0 &&
                        index < static_cast<int>(
                                    ming.pillar_shen_sha[at].size())) {
                        sink(Intent{
                            .kind = Intent::Kind::show_term,
                            .target =
                                "shen_sha:" +
                                ming.pillar_shen_sha[at][index].first});
                    }
                }
            }
        } else if (target.starts_with("ctl.mingli.panel.term.")) {
            // MingLiPanel 的通用术语链接：按位置回查面板，再按值试术语键前缀。
            if (view.mingli_panel) {
                const std::string_view head = "ctl.mingli.panel.term.";
                const std::string rest = target.substr(head.size());
                int index[5] = {-1, -1, -1, -1, -1};
                int count = 0;
                std::size_t pos = 0;
                while (count < 5) {
                    const std::size_t dot = rest.find('.', pos);
                    const std::string part = rest.substr(
                        pos, dot == std::string::npos ? std::string::npos
                                                      : dot - pos);
                    index[count++] = std::atoi(part.c_str());
                    if (dot == std::string::npos) {
                        break;
                    }
                    pos = dot + 1;
                }
                const auto &tables = view.mingli_panel->tables;
                if (count == 5 && index[0] >= 0 &&
                    index[0] < static_cast<int>(tables.size())) {
                    const auto &table = tables[static_cast<std::size_t>(index[0])];
                    if (index[1] >= 0 &&
                        index[1] < static_cast<int>(table.rows.size())) {
                        const auto &row =
                            table.rows[static_cast<std::size_t>(index[1])];
                        if (index[2] >= 0 &&
                            index[2] < static_cast<int>(row.size())) {
                            const auto &cell =
                                row[static_cast<std::size_t>(index[2])];
                            std::string value;
                            if (index[3] >= 0 &&
                                index[3] < static_cast<int>(cell.blocks.size())) {
                                const auto &block =
                                    cell.blocks[static_cast<std::size_t>(index[3])];
                                if (index[4] >= 0 &&
                                    index[4] <
                                        static_cast<int>(block.runs.size())) {
                                    const auto &run =
                                        block.runs[static_cast<std::size_t>(index[4])];
                                    if (run.link &&
                                        run.link->kind ==
                                            qimen::analysis::MingLiLinkKind::term) {
                                        value = run.link->value;
                                    }
                                }
                            }
                            if (!value.empty()) {
                                bool shown = false;
                                for (const std::string_view prefix :
                                     {"shi_shen:", "na_yin:", "shen_sha:",
                                      "stage:", "gan:"}) {
                                    const std::string key =
                                        std::string(prefix) + value;
                                    if (terms.lookup(key)) {
                                        sink(Intent{.kind =
                                                        Intent::Kind::show_term,
                                                    .target = key});
                                        shown = true;
                                        break;
                                    }
                                }
                                if (!shown) {
                                    const std::string short_key =
                                        "stage:" +
                                        std::string(qimen::utf8::first(value));
                                    if (terms.lookup(short_key)) {
                                        sink(Intent{.kind =
                                                        Intent::Kind::show_term,
                                                    .target = short_key});
                                    }
                                }
                            }
                        }
                    }
                }
            }
        } else if (target.starts_with("ctl.mingli.drill.pick.")) {
            sink(Intent{.kind = Intent::Kind::cycle_param,
                        .target = target,
                        .value = 0});
        } else if (target.starts_with("ctl.mingli.drill.")) {
            if (target.ends_with(".prev") || target.ends_with(".next")) {
                sink(Intent{.kind = Intent::Kind::cycle_param,
                            .target = target,
                            .value = target.ends_with(".prev") ? -1 : 1});
            }
        } else if (target.starts_with("ctl.mingli.")) {
            sink(Intent{.kind = Intent::Kind::step_field,
                        .target = target,
                        .value = target.ends_with(".prev") ? -1 : 1});
        } else if (target == "ctl.xinpan.close" ||
                   target == "ctl.xinpan.scrim" ||
                   target == "ctl.xinpan.center") {
            view.xinpan.reset();
            rebuild();
        } else if (target.starts_with("ctl.xinpan.")) {
            // 按钮式字段选项：ctl.xinpan.<field>.<选项下标> → edit_xinpan；
            // 其它（apply / fill / clear / kun2.*）→ apply_xinpan。
            const std::string_view rest = std::string_view(target).substr(
                std::string_view("ctl.xinpan.").size());
            const std::size_t dot = rest.rfind('.');
            const std::string_view field =
                dot == std::string_view::npos ? rest : rest.substr(0, dot);
            const std::string_view tail =
                dot == std::string_view::npos ? std::string_view{}
                                              : rest.substr(dot + 1);
            bool digits = !tail.empty();
            for (const char ch : tail) {
                digits = digits && ch >= '0' && ch <= '9';
            }
            const bool is_field = field == "deity" || field == "star" ||
                                  field == "gate" ||
                                  field == "heaven_stem" ||
                                  field == "earth_stem";
            if (is_field && digits) {
                sink(Intent{.kind = Intent::Kind::edit_xinpan,
                            .target = "ctl.xinpan." + std::string(field),
                            .value = std::atoi(std::string(tail).c_str())});
            } else {
                sink(Intent{.kind = Intent::Kind::apply_xinpan,
                            .target = target});
            }
        } else {
            sink(Intent{.kind = Intent::Kind::cycle_param,
                        .target = target,
                        .value = target.ends_with(".prev") ? -1 : 1});
        }
    };

    xun::Viewport last_viewport{1440.0f, 900.0f};
    std::pair<std::uint32_t, std::uint32_t> pre_mini_size{0, 0};
    std::pair<std::uint32_t, std::uint32_t> normal_window_size{0, 0};
    if (start_in_mini) {
        pre_mini_size = {
            static_cast<std::uint32_t>(startup_full_size.first),
            static_cast<std::uint32_t>(startup_full_size.second)};
        normal_window_size = pre_mini_size;
    }


    // action / command 之后立即把新状态投影进 World，不等下一帧——
    // 否则 Agent 紧跟着取的 observe.snapshot 看不到刚才的变化。
    const auto refresh_world = [&]() {
        if (!agency.active() || !chart) {
            return;
        }
        auto solved = engine->solve(*theme, scene, last_viewport, &layout_cache);
        if (!solved) {
            return;
        }
        agency.sync(*solved, view, *chart,
                    view.term ? &*solved : nullptr);
    };
    std::optional<std::jthread> agency_pump;
    // 退出前先停 agency 泵（见下方 agency_pump 的说明）。
    std::atomic<bool> stopping{false};
    // 同一时刻最多挂一个 tick 任务：如果 tick 慢于 16ms 而泵仍连续 post，
    // 主循环的 on_wakeup 会一直 process_posts 排不空，帧 / 窗口事件会被饿死。
    struct AgencyTickState {
        AgencyRuntime *agency = nullptr;
        std::atomic<bool> *pending = nullptr;
    };
    std::atomic<bool> agency_tick_pending{false};
    AgencyTickState agency_tick_state{&agency, &agency_tick_pending};
    const auto agency_tick = [](void *userdata) {
        auto *state = static_cast<AgencyTickState *>(userdata);
        state->agency->tick();
        state->pending->store(false);
    };

    unsigned frame_count = 0;
    bool reported = false;
    double stats_solve = 0.0, stats_draw = 0.0, stats_frame = 0.0;
    double stats_frame_max = 0.0, stats_solve_max = 0.0;
    unsigned stats_frames = 0;
    std::optional<Window> window;
    std::function<void(const std::string &, float, float)> window_control;

    if (!options.term.empty()) {
        sink(Intent{.kind = Intent::Kind::show_term, .target = options.term});
    }
    if (options.selected_palace != 0) {
        // 命令行选中的宫走同一条意图路径（心盘会顺带准备布盘草稿）。
        const int palace = options.selected_palace;
        view.selected_palace = 0;
        sink(Intent{.kind = Intent::Kind::select_palace,
                    .target = "board.palace." + std::to_string(palace),
                    .value = palace});
    }

    const auto apply_instance_activation = [&]() {
        std::string activation_token;
        if (!window || !instance ||
            !instance->take_activation(&activation_token)) {
            return;
        }
        (void)window->request_activation(activation_token);
        std::fprintf(stderr, "instance: activation requested\n");
    };

    Window::Callbacks callbacks;
    callbacks.frame = [&](Canvas &canvas) {
        const auto size = canvas.size();
        if (!size) {
            return;
        }
        ++frame_count;
        apply_instance_activation();

        if (theme_dirty) {
            // 主题切换：重建 Theme 与依赖它的 leaf。
            theme_dirty = false;
            if (auto fresh = make_theme(view.dark)) {
                theme = std::move(*fresh);
                if (chart) {
                    register_leaves(resources, *theme, *chart, view);
                }
                rebuild();
            }
        }

        const double now = clock_now();
        const double dt =
            std::min(0.1, std::max(0.0, now - last_frame_time));
        last_frame_time = now;
        bool animating = false;
        bool needs_rebuild = false;
        if (pending_notice) {
            // 上一帧导出完成 / 失败的提示，在帧开头显示。
            show_notice(pending_notice->text, pending_notice->error);
            pending_notice.reset();
            needs_rebuild = true;
        }
        std::vector<float> old_nav_select(palette::pan_types.size());
        for (std::size_t index = 0; index < palette::pan_types.size();
             ++index) {
            const qimen::PanType pan = palette::pan_types[index];
            NavAnim &anim = view.nav_anim[index];
            const double select_target =
                pan == view.request.pan_type ? 1.0 : 0.0;
            const double hover_target =
                view.hovered_id == nav_id(pan) ? 1.0 : 0.0;
            anim.hover.set_target(hover_target);
            anim.hover.response = motion::pace::quick;
            anim.hover.bounce = 0.0;
            anim.hover.advance(dt);
            old_nav_select[index] = static_cast<float>(
                view.nav_anim[index].select.value());
            const std::string channel_name =
                "nav.select." +
                std::string(qimen::pan_type_save_mode(pan));
            auto &channel =
                scene.animations.try_emplace(channel_name).first->second;
            channel.response = 0.22;
            channel.bounce = 0.10;
            channel.set_target(select_target);
            if (!anim.hover.settled()) {
                animating = true;
            }
        }
        scene.advance_to(now);
        for (std::size_t index = 0; index < palette::pan_types.size();
             ++index) {
            const std::string channel_name =
                "nav.select." +
                std::string(qimen::pan_type_save_mode(palette::pan_types[index]));
            auto &channel = scene.animations.at(channel_name);
            view.nav_anim[index].select = channel;
            if ((old_nav_select[index] > 0.01f) !=
                (channel.value() > 0.01f)) {
                needs_rebuild = true;
            }
            if (!channel.settled()) {
                animating = true;
            }
        }
        // 节点反馈（悬停 / 按下 / 选中）与弹层进出场。
        // 九宫格 hover / 按下 / 选中都不走弹簧动画；只对其它控件保留反馈动画。
        const auto animated_node = [](const std::string &id) {
            return !id.starts_with("board.palace.");
        };
        if (!view.hovered_id.empty() && animated_node(view.hovered_id)) {
            anim_ids.insert(view.hovered_id);
        }
        if (!view.pressed_id.empty() && animated_node(view.pressed_id)) {
            anim_ids.insert(view.pressed_id);
        }
        for (auto it = anim_ids.begin(); it != anim_ids.end();) {
            NodeAnim &anim = view.anims[*it];
            const double hover_target = *it == view.hovered_id ? 1.0 : 0.0;
            const double press_target = *it == view.pressed_id ? 1.0 : 0.0;
            const double select_target =
                *it == "board.palace." + std::to_string(view.selected_palace)
                    ? 1.0
                    : 0.0;
            anim.hover.set_target(hover_target);
            anim.press.set_target(press_target);
            anim.select.set_target(select_target);
            anim.hover.response = animate ? motion::pace::quick : 0.0;
            anim.hover.bounce = 0.0;
            anim.hover.advance(dt);
            anim.press.response = animate ? motion::pace::snap : 0.0;
            anim.press.bounce = 0.0;
            anim.press.advance(dt);
            anim.select.response = animate ? 0.18 : 0.0;
            anim.select.bounce = 0.0;
            anim.select.advance(dt);
            scene.animations.try_emplace(*it + ".fx.hover")
                .first->second.snap(anim.hover.value());
            scene.animations.try_emplace(*it + ".fx.press")
                .first->second.snap(anim.press.value());
            scene.animations.try_emplace(*it + ".fx.sel")
                .first->second.snap(anim.select.value());
            scene.animations.try_emplace(*it + ".scale.press")
                .first->second.snap(1.0 - 0.025 * anim.press.value());
            const bool settled = anim.hover.settled() &&
                                 anim.press.settled() &&
                                 anim.select.settled();
            const bool active = hover_target != 0.0 || press_target != 0.0 ||
                                select_target != 0.0;
            if (settled && !active) {
                // 目标全为 0 且已收敛：条目可以丢。
                view.anims.erase(*it);
                it = anim_ids.erase(it);
            } else {
                // 目标非 0 的条目要留着（Scene 读它的值），只是不再推进。
                if (!settled) {
                    animating = true;
                } else {
                    anim_ids.erase(it++);
                    continue;
                }
                ++it;
            }
        }
        if (view.term) {
            if (view.term_closing) {
                const double t = (now - term_fade_start) / motion::pace::quick;
                view.term_fade = 1.0f - motion::ease::exit(static_cast<float>(t));
                if (t >= 1.0) {
                    view.term.reset();
                    view.term_closing = false;
                    term_fade_start = -1.0;
                    animating = true;
                    needs_rebuild = true;
                } else {
                    animating = true;
                }
            } else if (term_fade_start >= 0.0) {
                const double t = (now - term_fade_start) / motion::pace::glide;
                view.term_fade = motion::ease::emphasized(static_cast<float>(t));
                if (t >= 1.0) {
                    view.term_fade = 1.0f;
                    term_fade_start = -1.0;
                } else {
                    animating = true;
                }
            }
        }
        scene.animations.try_emplace("popup.fade").first->second.snap(
            std::clamp(view.term_fade, 0.0f, 1.0f));
        // 右栏滚动：指数逼近目标（时间常数 70 ms），差值足够小就落位。
        {
            const float gap = view.side_scroll_target - view.side_scroll;
            if (std::abs(gap) > 0.25f) {
                if (animate) {
                    // dt 上限 1/30 s：事件后第一帧的间隔常常很大，不限制的话
                    // 第一步就跳过大半。
                    const double k = 1.0 - std::exp(-std::min(dt, 1.0 / 30.0) / 0.07);
                    view.side_scroll += static_cast<float>(gap * k);
                    animating = true;
                } else {
                    view.side_scroll = view.side_scroll_target;
                }
            } else if (gap != 0.0f) {
                view.side_scroll = view.side_scroll_target;
                animating = true;
            }
            scene.animations.try_emplace("side.scroll").first->second.snap(
                view.side_scroll);
        }
        if (view.crossfade > 0.0f) {
            if (animate) {
                view.crossfade =
                    std::max(0.0f, view.crossfade -
                                       static_cast<float>(dt /
                                                          motion::pace::glide));
                if (view.crossfade <= 0.0f) {
                    view.crossfade = 0.0f;
                    view.previous_display.reset();
                    needs_rebuild = true;
                } else {
                    animating = true;
                }
            } else {
                view.crossfade = 0.0f;
                view.previous_display.reset();
            }
        }
        scene.animations.try_emplace("board.crossfade")
            .first->second.snap(view.crossfade);
        if (board_fade_start >= 0.0) {
            const double t = (now - board_fade_start) / motion::pace::arrive;
            if (t >= 1.0) {
                view.board_fade = 1.0f;
                board_fade_start = -1.0;
            } else {
                view.board_fade =
                    motion::ease::emphasized(static_cast<float>(t));
                animating = true;
            }
        }
        scene.animations.try_emplace("board.fade").first->second.snap(
            1.0f - std::clamp(view.board_fade, 0.0f, 1.0f));
        if (std::abs(size->width - view.viewport_width) > 0.5f) {
            view.viewport_width = size->width;
            animating = true;
            needs_rebuild = true;
        }
        {
            const bool compact_before = view.compact();
            view.viewport_height = size->height;
            if (compact_before != view.compact()) {
                animating = true;
                needs_rebuild = true;
            }
        }
        if (needs_rebuild) {
            ++needs_rebuild_count;
            rebuild();
        }
        if (agency.active()) {
            agency.set_animating(animating);
        }
        // World 时钟暂停时不在帧里自循环（dt=0 会让弹簧永远不收敛），
        // 由宿主 tick 在 time.control step 时按需要帧。
        if (animating && window &&
            !(agency.active() && agency.world_paused())) {
            (void)window->request_frame();
        }

        last_viewport = xun::Viewport{size->width, size->height};
        const libliui::core::Rect sheet{0.0f, 0.0f, size->width, size->height};
        // 客户端装饰：浮动窗口画外框阴影与圆角；最大化 / 全屏时直角无阴影。
        const bool floating = view.floating();
        const float corner = floating ? 14.0f : 0.0f;
        if (floating) {
            (void)libliui_core_canvas_draw_shadow(
                canvas.native_handle(),
                libliui_rect{0.0f, 0.0f, size->width, size->height},
                libliui_color{0.0f, 0.0f, 0.0f, 0.5f}, corner, 18.0f);
        }
        if (const auto background = theme->color(ui::ThemeColor::bg)) {
            if (sheet_inset > 0.0f) {
                // 衬页外的底色略深，衬页本身用窗口底色。
                if (const auto backdrop = theme->color(ui::ThemeColor::line)) {
                    (void)canvas.fill_rect(
                        {0.0f, 0.0f, size->width, size->height}, *backdrop,
                        0.0f);
                }
                const libliui::core::Rect inner{
                    sheet_inset, sheet_inset, size->width - 2.0f * sheet_inset,
                    size->height - 2.0f * sheet_inset};
                libliui_color shadow{0.0f, 0.0f, 0.0f, 0.30f};
                (void)libliui_core_canvas_draw_shadow(
                    canvas.native_handle(),
                    libliui_rect{inner.x, inner.y, inner.width, inner.height},
                    shadow, 14.0f, 16.0f);
                (void)canvas.fill_rect(inner, *background, 14.0f);
            } else {
                // 浮动窗口的底色也要圆角（裁剪在之后才生效）。
                (void)canvas.fill_rect(sheet, *background, corner);
            }
        }
        const auto t_frame = std::chrono::steady_clock::now();
        auto solved = engine->solve_animated(*theme, scene, last_viewport, now,
                                             &layout_cache);
        if (!solved) {
            return;
        }
        const auto t_solved = std::chrono::steady_clock::now();
        if (!reported) {
            reported = true;
            std::fprintf(stderr,
                         "xun solve ok: root %.0fx%.0f, %zu diagnostics\n",
                         solved->root.box.width, solved->root.box.height,
                         solved->diagnostics.size());
            for (const xun::Diagnostic &diagnostic : solved->diagnostics) {
                std::fprintf(
                    stderr, "  [%s] %s: %s (need %.0f, have %.0f)\n",
                    diagnostic.severity == xun::Severity::error ? "error"
                                                               : "warning",
                    diagnostic.node.c_str(), diagnostic.message.c_str(),
                    diagnostic.required, diagnostic.available);
            }
        }
        // 衬页 / 窗口圆角：内缩由 Scene 根节点的内边距完成，这里只做圆角裁剪
        // （不用画布 translate——不同绘制路径对变换的处理不一致）。
        std::optional<libliui::core::Path> clip_path;
        bool clipped = false;
        if (corner > 0.0f || sheet_inset > 0.0f) {
            if (auto created = libliui::core::Path::create()) {
                clip_path = std::move(*created);
            }
            const float radius = corner > 0.0f ? corner : 14.0f;
            if (clip_path &&
                clip_path->rounded_rect(
                    libliui::core::Rect{sheet_inset, sheet_inset,
                                        size->width - 2.0f * sheet_inset,
                                        size->height - 2.0f * sheet_inset},
                    radius)) {
                clipped = static_cast<bool>(
                    libliui::core::push_clip_path(canvas, *clip_path));
            }
        }
        (void)xun::draw_plan(canvas.native_handle(), *solved, resources);

        if (clipped) {
            (void)libliui::core::pop_clip_path(canvas);
        }

        if (pending_exports > 0 && window) {
            const std::string path = export_path();
            if (path.empty()) {
                pending_exports = 0;
                pending_notice = Notice{"导出目录不可写", true};
            } else {
                --pending_exports;
                const auto requested = window->capture_next(
                    [&, path](std::uint32_t width, std::uint32_t height,
                              std::span<const std::uint8_t> pixels) {
                        const bool ok = yinpanqimen::write_png_bgra(
                            path, width, height, pixels);
                        std::fprintf(stderr, "export %s %s (%ux%u)\n",
                                     path.c_str(), ok ? "written" : "FAILED",
                                     width, height);
                        pending_notice =
                            Notice{ok ? "已导出 " +
                                            std::filesystem::path(path)
                                                .filename()
                                                .string()
                                      : std::string("导出失败"),
                                    !ok};
                        export_reserved.erase(path);
                        if (window) {
                            (void)window->request_frame();
                        }
                    });
                if (requested) {
                    export_reserved.insert(path);
                } else {
                    ++pending_exports;
                    (void)window->request_frame();
                }
            }
        }

        if (agency.active()) {
            agency.sync(*solved, view, *chart,
                        view.term ? &*solved : nullptr);
            if (agency.take_want() && window) {
                const auto requested = window->capture_next(
                    [&agency](std::uint32_t width, std::uint32_t height,
                             std::span<const std::uint8_t> pixels) {
                        agency.set_frame(pixels.data(), width, height);
                    });
                if (!requested) {
                    agency.mark_wanted();
                }
            }
        }
        plan = std::move(*solved);
        if (options.stats) {
            const auto t_end = std::chrono::steady_clock::now();
            const auto ms = [](auto a, auto b) {
                return std::chrono::duration<double, std::milli>(b - a).count();
            };
            const double solve_ms = ms(t_frame, t_solved);
            const double frame_ms = ms(t_frame, t_end);
            stats_solve += solve_ms;
            stats_draw += ms(t_solved, t_end);
            stats_frame += frame_ms;
            stats_frames += 1;
            stats_frame_max = std::max(stats_frame_max, frame_ms);
            stats_solve_max = std::max(stats_solve_max, solve_ms);
            if (stats_frames <= 80) {
                std::fprintf(stderr,
                             "frame %2u: solve %.3f  draw %.3f  scroll %.1f\n",
                             stats_frames, solve_ms, frame_ms - solve_ms,
                             view.side_scroll);
            }
        }

        if (window) {
            libliui::core::TextInputState input;
            if (!view.text_focus.empty()) {
                std::string anchor_id;
                if (view.text_focus == "name") {
                    anchor_id = "ctl.name";
                } else if (view.text_focus == "history.search") {
                    anchor_id = "ctl.history.search";
                } else if (view.text_focus == "history.save.title") {
                    anchor_id = "ctl.history.save.title";
                } else if (view.text_focus == "history.save.note") {
                    anchor_id = "ctl.history.save.note";
                } else if (view.text_focus == "history.date.from") {
                    anchor_id = "ctl.history.date.from";
                } else if (view.text_focus == "history.date.to") {
                    anchor_id = "ctl.history.date.to";
                } else if (view.text_focus.starts_with("history.note:")) {
                    anchor_id = "ctl.history.note." +
                                view.text_focus.substr(
                                    std::string_view("history.note:").size());
                }
                const xun::SolvedNode *anchor =
                    anchor_id.empty() ? nullptr
                                      : xun::find_node(plan->root, anchor_id);
                if (anchor != nullptr) {
                    input.enabled = true;
                    input.x = static_cast<std::int32_t>(anchor->box.x);
                    input.y = static_cast<std::int32_t>(anchor->box.y);
                    input.w = static_cast<std::int32_t>(anchor->box.width);
                    input.h = static_cast<std::int32_t>(anchor->box.height);
                }
            }
            (void)window->set_text_input(input);
        }

        if (selftest.enabled && window) {
            ++selftest.frame;
            (void)window->request_frame();
            const auto center_of = [&](std::string_view id) {
                const xun::SolvedNode *node = xun::find_node(plan->root, id);
                return node == nullptr
                           ? std::optional<std::pair<float, float>>{}
                           : std::optional<std::pair<float, float>>{
                                 {node->box.x + node->box.width * 0.5f,
                                  node->box.y + node->box.height * 0.5f}};
            };
            const auto pointer = [&](PointerEventType type, float x, float y,
                                     float scroll_y = 0.0f) {
                PointerEvent event;
                event.type = type;
                event.x = x;
                event.y = y;
                event.scroll_y = scroll_y;
                event.wheel = type == PointerEventType::scroll;
                event.button = type == PointerEventType::press
                                   ? PointerButton::left
                                   : libliui::core::PointerButton::none;
                (void)window->inject_pointer(event);
            };
            const auto click = [&](std::string_view id) {
                const auto at = center_of(id);
                if (!at) {
                    selftest.expect(false, "找不到节点 " + std::string(id));
                    return;
                }
                pointer(PointerEventType::move, at->first, at->second);
                pointer(PointerEventType::press, at->first, at->second);
                pointer(PointerEventType::release, at->first, at->second);
            };

            switch (selftest.frame) {
            case 4:
                if (const auto at = center_of("nav.pan.ke")) {
                    pointer(PointerEventType::move, at->first, at->second);
                }
                // 悬停断言紧跟注入：真实鼠标也在这个窗口上，隔帧检查会被它盖掉。
                selftest.expect(view.hovered_id == "nav.pan.ke",
                                "悬停左栏「刻盘」→ hovered_id");
                selftest.expect(!view.show_earth_deity &&
                                    !view.show_human_deity,
                                "人八神 / 地八神默认关闭");
                {
                    // e263703 起四柱/五柱对齐离宫（方盘中心），不再对齐窗口中心：
                    // 完整模式栏宽不等，柱心应等于盘面 grid 的中心。
                    const xun::SolvedNode *pillar_row =
                        xun::find_node(plan->root, "top.pillars.row");
                    const xun::SolvedNode *board_grid =
                        xun::find_node(plan->root, "board.grid");
                    selftest.expect(
                        pillar_row != nullptr && board_grid != nullptr &&
                            std::abs(pillar_row->box.x +
                                         pillar_row->box.width * 0.5f -
                                     (board_grid->box.x +
                                      board_grid->box.width * 0.5f)) < 1.0f,
                        "四柱对齐盘面中心");
                    const xun::SolvedNode *gan =
                        xun::find_node(plan->root,
                                       "top.pillar.0.chars.0");
                    const xun::SolvedNode *zhi =
                        xun::find_node(plan->root,
                                       "top.pillar.0.chars.1");
                    selftest.expect(gan != nullptr && zhi != nullptr &&
                                        zhi->box.y > gan->box.y,
                                    "四柱干支竖排");
                    const xun::SolvedNode *inner =
                        xun::find_node(plan->root, "board.palace.4.inner");
                    const xun::SolvedNode *row2 =
                        xun::find_node(plan->root, "board.palace.4.row2");
                    const xun::SolvedNode *row3 =
                        xun::find_node(plan->root, "board.palace.4.row3");
                    if (inner != nullptr && row2 != nullptr &&
                        row3 != nullptr) {
                        const float inner_center =
                            inner->content.y + inner->content.height * 0.5f;
                        const float row2_center =
                            row2->box.y + row2->box.height * 0.5f;
                        const float inner_bottom =
                            inner->content.y + inner->content.height;
                        const float row3_bottom =
                            row3->box.y + row3->box.height;
                        selftest.expect(
                            std::abs(inner_center - row2_center) < 1.0f,
                            "天盘干 / 九星垂直居中");
                        selftest.expect(
                            std::abs(inner_bottom - row3_bottom) < 1.0f,
                            "地盘干 / 八门贴宫底");
                    }
                    selftest.expect(
                        xun::find_node(plan->root, "board.grid.frame") !=
                            nullptr,
                        "九宫格外框存在");
                    selftest.expect(
                        xun::find_node(plan->root,
                                       "board.palace.4.fx.hover") == nullptr,
                        "九宫格无悬停动画层");
                    {
                        const xun::SolvedNode *symbol = xun::find_node(
                            plan->root, "board.palace.4.star");
                        selftest.expect(
                            symbol != nullptr && symbol->style.text &&
                                symbol->style.text->shadow.color.a > 0.0f,
                            "盘面主符号启用原生文字阴影");
                    }
                    {
                        const xun::SolvedNode *kong = nullptr;
                        for (int palace = 1; palace <= 9; ++palace) {
                            if (const xun::SolvedNode *node = xun::find_node(
                                    plan->root,
                                    "board.palace." +
                                        std::to_string(palace) + ".kong")) {
                                kong = node;
                                break;
                            }
                        }
                        selftest.expect(
                            kong != nullptr &&
                                std::abs(kong->box.width - 28.0f) < 0.5f &&
                                std::abs(kong->box.height - 28.0f) < 0.5f,
                            "空亡圈与宫内字符同尺寸");
                    }
                    sink(Intent{.kind = Intent::Kind::select_palace,
                                .target = "board.palace.5",
                                .value = 5});
                    selftest.expect(view.selected_palace != 5,
                                    "中宫不可进入选中态");
                }
                click("nav.pan.ke");
                break;
            case 7:
                selftest.expect(view.request.pan_type == qimen::PanType::Ke,
                                "点击「刻盘」→ switch_pan 意图 → 盘型=刻盘");
                if (const auto at = center_of("board.palace.4")) {
                    pointer(PointerEventType::move, at->first, at->second);
                }
                selftest.expect(view.hovered_palace == 4, "悬停巽4 → hovered_palace");
                click("board.palace.4");
                break;
            case 10:
                selftest.expect(view.selected_palace == 4,
                                "点击巽4 → select_palace 意图 → 选中");
                click("ctl.field.hour.pick");
                break;
            case 13:
                selftest.expect(view.time_picker == "hour",
                                "点时字段 → 打开时间下拉");
                click("ctl.time.option.15");
                break;
            case 15:
                selftest.expect(view.request.time.hour == 15,
                                "下拉选 15 时 → 时间更新");
                click("ctl.field.hour.pick");
                break;
            case 18:
                selftest.expect(view.time_picker == "hour",
                                "再点时字段 → 重新打开时间下拉");
                click("ctl.time.option.14");
                break;
            case 19:
                selftest.expect(view.request.time.hour == 14,
                                "下拉选 14 时 → 时间更新");
                click("ctl.ju.next");
                break;
            case 20:
                selftest.expect(
                    palette::custom_ju_index(view.request) == 1,
                    "点击自选局 › → set_ju 意图 → 阴9 局");
                if (const auto at = center_of("side")) {
                    pointer(PointerEventType::scroll, at->first, at->second,
                            600.0f);
                }
                click("ctl.action.history");
                break;
            case 21:
                // 右栏内容是否超高取决于窗口高度，所以只验证意图被发出；
                // 偏移本身由求解器 clamp。
                selftest.expect(selftest.scroll_intents > 0,
                                "右栏滚轮 → scroll 意图");
                // 历史按钮现在真的打开弹层；先关闭，后续宫位点击才不会被遮罩挡住。
                click("ctl.history.close");
                break;
            case 22:
                selftest.expect(
                    selftest.last_activate == "ctl.action.history",
                    "点击「历史」→ activate 意图");
                {
                    KeyEvent key;
                    key.pressed = true;
                    key.text = "1";
                    (void)window->inject_key(key);
                }
                break;
            case 25:
                selftest.expect(view.request.pan_type == qimen::PanType::Shi,
                                "数字键 1 → switch_pan 意图 → 盘型=时盘");
                click("board.palace.4.star");
                break;
            case 28:
                selftest.expect(view.term.has_value() &&
                                    view.term->title.starts_with("天"),
                                "点击宫内九星 → show_term 意图 → 弹层显示九星释义");
                // 遮罩的中心被卡片盖住，点它的左上角。
                if (const xun::SolvedNode *scrim =
                        xun::find_node(plan->root, "popup.scrim")) {
                    const float x = scrim->box.x + 4.0f;
                    const float y = scrim->box.y + 4.0f;
                    pointer(PointerEventType::press, x, y);
                    pointer(PointerEventType::release, x, y);
                }
                break;
            case 31:
                selftest.expect(!view.term.has_value(),
                                "点击遮罩 → dismiss_term 意图 → 弹层关闭");
                {
                    KeyEvent key;
                    key.pressed = true;
                    key.text = "3";
                    (void)window->inject_key(key);
                }
                break;
            case 34:
                selftest.expect(view.request.pan_type == qimen::PanType::Xin,
                                "数字键 3 → 盘型=心盘");
                click("board.palace.4");
                break;
            case 37:
                selftest.expect(view.xinpan.has_value() &&
                                    view.xinpan->palace == 4,
                                "心盘选中巽4 → 布盘草稿");
                click("ctl.xinpan.star.2");
                click("ctl.xinpan.heaven_stem.4");
                break;
            case 40:
                selftest.expect(
                    view.xinpan.has_value() &&
                        view.xinpan->cell.star == qimen::names::kStarAbbr[3],
                    "点九星「冲」按钮 → edit_xinpan 意图 → 草稿九星=冲");
                selftest.expect(
                    view.xinpan.has_value() &&
                        view.xinpan->cell.heaven_stem ==
                            qimen::names::kSixYiAndThreeQi[4] &&
                        view.xinpan->cell.heaven_stem2.empty(),
                    "点天盘干「壬」按钮 → 草稿天盘干=壬、次干清空");
                if (view.xinpan) {
                    selftest.xinpan_expected_star = view.xinpan->cell.star;
                }
                click("ctl.xinpan.apply");
                break;
            case 43:
                selftest.expect(
                    chart &&
                        (*chart)[4].star == selftest.xinpan_expected_star &&
                        !view.xinpan.has_value(),
                    "点「应用」→ apply_xinpan 意图 → 宫内九星落到盘面并关闭弹层");
                break;
            case 46:
                click(nav_id(qimen::PanType::MingLi));
                break;
            case 49:
                selftest.expect(view.request.pan_type == qimen::PanType::MingLi,
                                "点击「命理」→ switch_pan 意图 → 盘型=命理");
                selftest.expect(
                    xun::find_node(plan->root, "side.pan.birth.title") ==
                        nullptr,
                    "命理右栏不再重复出生时间");
                selftest.expect(
                    xun::find_node(plan->root, "ctl.field.year.pick") !=
                        nullptr,
                    "命理出生时间位于主界面顶栏");
                click("ctl.name");
                break;
            case 52: {
                selftest.expect(view.text_focus == "name", "点姓名 → 进入编辑");
                libliui::core::TextInputEvent text;
                text.commit = "张三";
                (void)window->inject_text_input(text);
                KeyEvent enter;
                enter.pressed = true;
                enter.keysym = 0xff0d; // Return
                (void)window->inject_key(enter);
                break;
            }
            case 55:
                selftest.expect(
                    view.text_focus.empty() &&
                        view.request.name == std::optional<std::string>("张三"),
                    "输入姓名 + Enter → 提交");
                selftest.expect(
                    xun::find_node(plan->root,
                                   "ctl.mingli.drill.dayun.next") == nullptr,
                    "命理右栏不再有独立下钻步进器");
                selftest.expect(
                    xun::find_node(plan->root,
                                   "ctl.mingli.drill.pick.dayun.0") !=
                        nullptr,
                    "命理列式表有可点大运列");
                break;
            case 61:
                click("ctl.mini");
                break;
            case 64: {
                selftest.expect(view.mini, "点 Mini → mini 模式");
                const xun::SolvedNode *grid =
                    xun::find_node(plan->root, "board.grid");
                selftest.expect(
                    grid != nullptr &&
                        std::abs(grid->box.width - grid->box.height) < 1.0f,
                    "Mini 宫格保持正方形");
                selftest.expect(
                    xun::find_node(plan->root, "ctl.tool.life") != nullptr &&
                        xun::find_node(plan->root, "ctl.tool.tianmen") ==
                            nullptr &&
                        xun::find_node(plan->root, "ctl.tool.earth") ==
                            nullptr &&
                        xun::find_node(plan->root, "ctl.tool.human") ==
                            nullptr &&
                        xun::find_node(plan->root, "ctl.tool.general_year") ==
                            nullptr,
                    "Mini 工具列只保留长生状态");
                selftest.expect(
                    xun::find_node(plan->root, "board.marks") != nullptr,
                    "Mini 保留暗干与驿马绘制层");
                selftest.expect(
                    xun::find_node(plan->root, "top.left.jieqi") != nullptr,
                    "Mini 恢复节气行");
                selftest.expect(
                    xun::find_node(plan->root, "tools.mini.pan") != nullptr &&
                        xun::find_node(plan->root, "center.header.pan") ==
                            nullptr,
                    "Mini 盘型红字移到长生按钮右侧");
                {
                    const xun::SolvedNode *gan = xun::find_node(
                        plan->root, "board.palace.4.heaven.chars.0");
                    const xun::SolvedNode *star =
                        xun::find_node(plan->root, "board.palace.4.star");
                    selftest.expect(
                        gan != nullptr && star != nullptr &&
                            std::abs(gan->box.height - star->box.height) <
                                0.5f,
                        "Mini 天地盘干与星/门同字号");
                }
                selftest.expect(
                    xun::find_node(plan->root, "ctl.theme") == nullptr &&
                        xun::find_node(plan->root, "ctl.action.export") ==
                            nullptr &&
                        xun::find_node(plan->root, "ctl.action.settings") ==
                            nullptr &&
                        xun::find_node(plan->root, "win.min") != nullptr &&
                        xun::find_node(plan->root, "win.max") != nullptr &&
                        xun::find_node(plan->root, "win.close") != nullptr,
                    "Mini 顶栏隐藏主题/导出/设置，保留三大金刚");
                click("ctl.mini");
                break;
            }
            case 67:
                selftest.expect(!view.mini, "再点 Mini → 回到完整模式");
                break;
            case 70: {
                std::size_t mingli_index = 0;
                for (std::size_t index = 0; index < palette::pan_types.size();
                     ++index) {
                    if (palette::pan_types[index] == qimen::PanType::MingLi) {
                        mingli_index = index;
                    }
                }
                selftest.expect(
                    view.nav_anim[mingli_index].select.value() > 0.9,
                    "左栏选中过渡收敛（命理）");
                break;
            }
            case 73:
                selftest.expect(
                    xun::find_node(plan->root,
                                   "ctl.mingli.shi_shen.0") != nullptr,
                    "命理四柱的十神可点");
                click("ctl.mingli.shi_shen.0");
                break;
            case 76: {
                selftest.expect(view.term.has_value() &&
                                    view.term->key.starts_with("shi_shen:"),
                                "点十神 → 术语弹层");
                KeyEvent escape;
                escape.pressed = true;
                escape.keysym = 0xff1b;
                (void)window->inject_key(escape);
                break;
            }
            case 78: {
                selftest.expect(!view.term.has_value(), "Esc 关闭术语弹层");
                KeyEvent history;
                history.pressed = true;
                history.keysym = 'h';
                history.mods = libliui::core::modifier_ctrl;
                (void)window->inject_key(history);
                break;
            }
            case 81: {
                selftest.expect(view.history.has_value(), "Ctrl+H 打开历史");
                KeyEvent escape;
                escape.pressed = true;
                escape.keysym = 0xff1b;
                (void)window->inject_key(escape);
                break;
            }
            case 83: {
                selftest.expect(!view.history.has_value(), "Esc 关闭历史");
                KeyEvent right;
                right.pressed = true;
                right.keysym = 0xff53;
                (void)window->inject_key(right);
                break;
            }
            case 86: {
                const qimen::CivilTime birth =
                    view.request.mingli_time ? *view.request.mingli_time
                                             : view.request.time;
                selftest.expect(birth.hour == 16,
                                "方向键 → 下一时辰（生时 +2h）");
                KeyEvent left;
                left.pressed = true;
                left.keysym = 0xff51;
                (void)window->inject_key(left);
                break;
            }
            case 89: {
                const qimen::CivilTime birth =
                    view.request.mingli_time ? *view.request.mingli_time
                                             : view.request.time;
                selftest.expect(birth.hour == 14,
                                "方向键 ← 上一时辰（生时 -2h）");
                KeyEvent save;
                save.pressed = true;
                save.keysym = 's';
                save.mods = libliui::core::modifier_ctrl;
                (void)window->inject_key(save);
                break;
            }
            case 92: {
                selftest.expect(view.history_save.has_value(),
                                "Ctrl+S → 打开存盘对话框");
                KeyEvent escape;
                escape.pressed = true;
                escape.keysym = 0xff1b;
                (void)window->inject_key(escape);
                break;
            }
            case 95:
                selftest.expect(!view.history_save.has_value(),
                                "Esc 关闭存盘对话框");
                click("ctl.action.settings");
                break;
            case 98:
                selftest.expect(view.settings.has_value(),
                                "点设置 → 设置弹层");
                click("ctl.settings.about");
                break;
            case 101: {
                selftest.expect(view.about.has_value(),
                                "设置里点关于 → 关于弹层");
                KeyEvent escape;
                escape.pressed = true;
                escape.keysym = 0xff1b;
                (void)window->inject_key(escape);
                break;
            }
            case 104:
                selftest.expect(!view.about.has_value() &&
                                    view.settings.has_value(),
                                "Esc 关闭关于弹层，回到设置");
                click("ctl.settings.close");
                break;
            case 107:
                selftest.expect(!view.settings.has_value(), "关闭设置弹层");
                click("ctl.mini");
                break;
            case 110: {
                selftest.expect(view.mini, "再进 Mini（Esc 快捷键前）");
                KeyEvent escape;
                escape.pressed = true;
                escape.keysym = 0xff1b;
                (void)window->inject_key(escape);
                break;
            }
            case 113:
                selftest.expect(!view.mini, "Esc 退出 Mini");
                break;
            case 116:
                click("ctl.action.history");
                break;
            case 119:
                selftest.expect(view.history.has_value(),
                                "点历史 → 历史弹层");
                click("ctl.history.date.from");
                break;
            case 121: {
                selftest.expect(view.text_focus == "history.date.from",
                                "点开始日期 → 进入编辑");
                libliui::core::TextInputEvent text;
                text.commit = "2026-12-21";
                (void)window->inject_text_input(text);
                KeyEvent enter;
                enter.pressed = true;
                enter.keysym = 0xff0d;
                (void)window->inject_key(enter);
                break;
            }
            case 124:
                selftest.expect(view.history_date_from == "2026-12-21",
                                "日期过滤提交（YYYY-MM-DD）");
                click("ctl.history.date.clear");
                break;
            case 127:
                selftest.expect(view.history_date_from.empty() &&
                                    view.history_date_to.empty(),
                                "清除日期过滤");
                click("ctl.history.close");
                break;
            case 130:
                selftest.expect(!view.history.has_value(),
                                "关闭历史弹层（日期用例）");
                break;
            case 136:
                selftest.expect(!view.mini, "Mini 切换后停在完整模式");
                selftest.expect(view.board_fade >= 0.99f, "盘面淡入收敛");
                selftest.expect(selftest.failures.empty(),
                                "全部通过");
                std::fprintf(stderr, "selftest %s\n",
                             selftest.failures.empty() ? "PASS" : "FAIL");
                if (!options.screenshot.empty()) {
                    (void)window->capture_next(
                        [&application, &options, &stopping](
                            std::uint32_t width, std::uint32_t height,
                            std::span<const std::uint8_t> pixels) {
                            const bool ok = yinpanqimen::write_png_bgra(
                                options.screenshot, width, height, pixels);
                            std::fprintf(stderr, "screenshot %s %ux%u\n",
                                         ok ? "written" : "FAILED", width,
                                         height);
                            stopping.store(true);
                            (void)application->stop();
                        });
                } else {
                    stopping.store(true);
                    (void)application->stop();
                }
                break;
            default:
                break;
            }
        }
    };

    // CSD 窗口的 8px 缩放带：libliui 的 pointer 事件坐标相对内容区，
    // 边缘带会落在 [−8, 0) / (width, width+8] 等位置。命中后由合成器
    // 执行 xdg_toplevel.resize（连续 configure），不手动 set_size。
    const auto resize_edges_at = [&view](float x, float y) -> std::uint32_t {
        if (!view.csd || view.maximized || view.tiled || view.fullscreen ||
            view.viewport_width <= 0.0f || view.viewport_height <= 0.0f) {
            return 0;
        }
        std::uint32_t edges = 0;
        if (x < 0.0f) {
            edges |= LIBLIUI_CORE_WINDOW_RESIZE_EDGE_LEFT;
        } else if (x >= view.viewport_width) {
            edges |= LIBLIUI_CORE_WINDOW_RESIZE_EDGE_RIGHT;
        }
        if (y < 0.0f) {
            edges |= LIBLIUI_CORE_WINDOW_RESIZE_EDGE_TOP;
        } else if (y >= view.viewport_height) {
            edges |= LIBLIUI_CORE_WINDOW_RESIZE_EDGE_BOTTOM;
        }
        return edges;
    };
    const auto resize_cursor_for = [](std::uint32_t edges) {
        using libliui::core::Cursor;
        const bool top =
            (edges & LIBLIUI_CORE_WINDOW_RESIZE_EDGE_TOP) != 0;
        const bool bottom =
            (edges & LIBLIUI_CORE_WINDOW_RESIZE_EDGE_BOTTOM) != 0;
        const bool left =
            (edges & LIBLIUI_CORE_WINDOW_RESIZE_EDGE_LEFT) != 0;
        const bool right =
            (edges & LIBLIUI_CORE_WINDOW_RESIZE_EDGE_RIGHT) != 0;
        if (top && left) {
            return Cursor::nw_resize;
        }
        if (top && right) {
            return Cursor::ne_resize;
        }
        if (bottom && left) {
            return Cursor::sw_resize;
        }
        if (bottom && right) {
            return Cursor::se_resize;
        }
        if (top) {
            return Cursor::n_resize;
        }
        if (bottom) {
            return Cursor::s_resize;
        }
        if (left) {
            return Cursor::w_resize;
        }
        if (right) {
            return Cursor::e_resize;
        }
        return Cursor::arrow;
    };

    callbacks.pointer = [&](const PointerEvent &event) {
        if (!plan) {
            return;
        }
        if (!view.time_picker.empty()) {
            const xun::HitResult hit =
                engine->hit_test(*plan, event.x, event.y);
            const std::string target = interactive_id(hit.hit ? hit.node : "");
            if (event.type == PointerEventType::press &&
                event.button == PointerButton::left) {
                if (target == "ctl.time.picker.scrim" ||
                    target == "ctl.time.picker.close" ||
                    target.starts_with("ctl.time.option.")) {
                    sink(Intent{.kind = Intent::Kind::activate,
                                .target = target});
                }
            } else if (event.type == PointerEventType::scroll &&
                       !view.time_picker.empty()) {
                view.time_picker_scroll =
                    std::max(0.0f, view.time_picker_scroll + event.scroll_y);
                rebuild();
            }
            if (window) {
                (void)window->request_frame();
            }
            return;
        }
        if (view.detail) {
            const xun::HitResult hit =
                engine->hit_test(*plan, event.x, event.y);
            const std::string target = interactive_id(hit.hit ? hit.node : "");
            if (event.type == PointerEventType::press &&
                event.button == PointerButton::left) {
                if (target == "ctl.detail.scrim" ||
                    target == "ctl.detail.close" ||
                    target.starts_with("ctl.detail.tab.")) {
                    sink(Intent{.kind = Intent::Kind::activate,
                                .target = target});
                }
            } else if (event.type == PointerEventType::scroll &&
                       view.detail) {
                view.detail->scroll =
                    std::max(0.0f, view.detail->scroll + event.scroll_y);
                rebuild();
            }
            if (window) {
                (void)window->request_frame();
            }
            return;
        }
        if (view.term) {
            // 弹层是主 Scene 的 layout_exempt 子节点，命中优先落在它上面。
            const xun::HitResult hit =
                engine->hit_test(*plan, event.x, event.y);
            const std::string target = interactive_id(hit.hit ? hit.node : "");
            if (event.type == PointerEventType::press &&
                event.button == PointerButton::left &&
                (target == "popup.scrim" || target == "popup.card.close")) {
                sink(Intent{.kind = Intent::Kind::dismiss_term});
            } else if (event.type == PointerEventType::scroll) {
                view.term->scroll =
                    std::max(0.0f, view.term->scroll + event.scroll_y);
                rebuild();
            }
            if (window) {
                (void)window->request_frame();
            }
            return;
        }
        const float px = event.x;
        const float py = event.y;
        const std::uint32_t resize_edges = resize_edges_at(px, py);
        if (resize_edges != 0 &&
            event.type == PointerEventType::move && window) {
            (void)window->set_cursor(resize_cursor_for(resize_edges));
            return;
        }
        if (resize_edges != 0 && event.type == PointerEventType::press &&
            event.button == PointerButton::left && window) {
            (void)window->resize(resize_edges);
            return;
        }
        const xun::HitResult hit = engine->hit_test(*plan, px, py);
        std::string target = interactive_id(hit.hit ? hit.node : "");
        if (std::getenv("YPQ_DEBUG") != nullptr) {
            std::fprintf(stderr,
                         "dbg pointer type=%u (%.0f,%.0f) hit=%d node=%s "
                         "target=%s scroll=%.0f\n",
                         static_cast<unsigned>(event.type), event.x, event.y,
                         hit.hit ? 1 : 0, hit.node.c_str(), target.c_str(),
                         view.side_scroll);
        }
        switch (event.type) {
        case PointerEventType::move: {
            const int palace = palace_of(target);
            if (target != view.hovered_id || palace != view.hovered_palace) {
                view.hovered_id = target;
                view.hovered_palace = palace;
                rebuild();
            }
            if (window) {
                (void)window->set_cursor(target.empty()
                                             ? libliui::core::Cursor::arrow
                                             : libliui::core::Cursor::pointer);
            }
            break;
        }
        case PointerEventType::leave:
            if (!view.hovered_id.empty() || view.hovered_palace != 0 ||
                !view.pressed_id.empty()) {
                view.hovered_id.clear();
                view.hovered_palace = 0;
                view.pressed_id.clear();
                rebuild();
            }
            break;
        case PointerEventType::release:
            if (!view.pressed_id.empty()) {
                view.pressed_id.clear();
                rebuild();
            }
            break;
        case PointerEventType::press: {
            // Mini：双击中宫切换（MiniModeContract::double_click_center_toggles）。
            if (event.double_click && event.button == PointerButton::left &&
                target == "board.palace.5") {
                toggle_mini();
                break;
            }
            // 工具栏空白处（没有独立标题栏）：左键拖动、双击最大化、右键窗口菜单。
            if (view.csd && target.empty()) {
                const xun::SolvedNode *titlebar =
                    xun::find_node(plan->root, "toolbar.row");
                if (titlebar != nullptr && event.y >= titlebar->box.y &&
                    event.y < titlebar->box.y + titlebar->box.height &&
                    event.x >= titlebar->box.x &&
                    event.x < titlebar->box.x + titlebar->box.width) {
                    if (window_control) {
                        window_control(event.button == PointerButton::right
                                           ? "win.menu"
                                           : (event.double_click ? "win.max"
                                                                : "win.move"),
                                       event.x, event.y);
                    }
                    break;
                }
            }
            if (target.starts_with("win.") && window_control) {
                window_control(target, event.x, event.y);
                break;
            }
            if (event.button == PointerButton::left && !target.empty()) {
                view.pressed_id = target;
                rebuild();
            }
            if (event.button == PointerButton::right) {
                // 玄女十六诀：右键看说明；一般盘型右键看宫位详解。
                // 心盘例外：右键是先后天三宫标记（本/先/后），不是解释。
                if (target == "ctl.tool.xuannv") {
                    sink(Intent{.kind = Intent::Kind::show_term,
                                .target = "help:xuannv"});
                } else if (const int palace = palace_of(target); palace != 0) {
                    if (view.request.pan_type == qimen::PanType::Xin) {
                        if (view.selected_palace == palace &&
                            view.show_three_palaces) {
                            view.show_three_palaces = false;
                        } else {
                            view.selected_palace = palace;
                            view.show_three_palaces = true;
                        }
                        view.xinpan.reset();
                        rebuild();
                    } else {
                        open_detail(palace, false);
                    }
                }
                break;
            }
            if (event.button != PointerButton::left) {
                break;
            }
            const qimen::ChartData display =
                palette::rotated_chart(*chart, view.rotation);
            const std::string term_key =
                term_key_of(hit.hit ? hit.node : "", display, view);
            if (std::getenv("YPQ_DEBUG") != nullptr) {
                std::fprintf(stderr, "dbg press node=%s term_key=%s\n",
                             hit.node.c_str(), term_key.c_str());
            }
            if (!term_key.empty()) {
                sink(Intent{.kind = Intent::Kind::show_term,
                            .target = term_key});
                break;
            }
            if (!target.empty()) {
                dispatch_target(target);
            }
            break;
        }
        case PointerEventType::scroll: {
            // 命理面板的密集表（大运·流年 / 流月 / 流日 / 流时）横向滚动：
            // 滚轮在表上时调它自己的滚动偏移，否则才让右栏纵向滚。
            bool panel_scrolled = false;
            for (int kind = 0; kind < 5 && !panel_scrolled; ++kind) {
                const xun::SolvedNode *table = xun::find_node(
                    plan->root, "mingli.panel.scroll." + std::to_string(kind));
                if (table == nullptr) {
                    continue;
                }
                if (px >= table->box.x &&
                    px < table->box.x + table->box.width &&
                    py >= table->box.y &&
                    py < table->box.y + table->box.height) {
                    const float maximum = std::max(
                        0.0f, table->scroll_extent_width - table->content.width);
                    const std::size_t index =
                        static_cast<std::size_t>(std::clamp(kind, 0, 4));
                    view.mingli_panel_scroll[index] = std::clamp(
                        view.mingli_panel_scroll[index] + event.scroll_y,
                        0.0f, maximum);
                    panel_scrolled = true;
                }
            }
            if (panel_scrolled) {
                rebuild();
                break;
            }
            const xun::SolvedNode *side = xun::find_node(plan->root, "side");
            const bool in_side = side != nullptr && px >= side->box.x &&
                                 px < side->box.x + side->box.width &&
                                 py >= side->box.y &&
                                 py < side->box.y + side->box.height;
            if (in_side) {
                sink(Intent{.kind = Intent::Kind::scroll,
                            .target = "side.scroll",
                            .value = static_cast<int>(event.scroll_y)});
            }
            break;
        }
        default:
            break;
        }
        if (window) {
            (void)window->request_frame();
        }
    };

    callbacks.key = [&](const KeyEvent &event) {
        if (!event.pressed) {
            return;
        }
        if (!view.time_picker.empty()) {
            if (event.keysym == 0xff1b) { // Escape
                view.time_picker.clear();
                rebuild();
                if (window) {
                    (void)window->request_frame();
                }
            }
            return;
        }
        if (!view.text_focus.empty()) {
            const std::string focus = view.text_focus;
            if (event.keysym == 0xff0d || event.keysym == 0xff8d) { // Enter
                if (focus == "name") {
                    sink(Intent{.kind = Intent::Kind::edit_name,
                                .target = "commit"});
                } else if (focus == "history.search") {
                    view.text_focus.clear();
                    view.history_query = view.text_buffer;
                    view.history_page = 0;
                    view.text_buffer.clear();
                    open_history();
                } else if (focus == "history.save.title") {
                    if (view.history_save) {
                        view.history_save->title = view.text_buffer;
                    }
                    view.text_focus.clear();
                    view.text_buffer.clear();
                    rebuild();
                } else if (focus == "history.save.note") {
                    if (view.history_save) {
                        view.history_save->note = view.text_buffer;
                    }
                    view.text_focus.clear();
                    view.text_buffer.clear();
                    rebuild();
                } else if (focus == "history.date.from" ||
                           focus == "history.date.to") {
                    const std::string value = trim_text(view.text_buffer);
                    if (value.empty() || valid_history_date(value)) {
                        if (focus == "history.date.from") {
                            view.history_date_from = value;
                        } else {
                            view.history_date_to = value;
                        }
                        view.history_page = 0;
                        view.text_focus.clear();
                        view.text_buffer.clear();
                        open_history();
                    } else {
                        show_notice("日期格式应为 YYYY-MM-DD", true);
                        view.text_focus.clear();
                        view.text_buffer.clear();
                        rebuild();
                    }
                } else if (focus.starts_with("history.note:")) {
                    const std::string id = focus.substr(
                        std::string_view("history.note:").size());
                    view.text_focus.clear();
                    if (view.history) {
                        for (const HistoryEntry &entry : *view.history) {
                            if (entry.id == id) {
                                history_update_meta(id, entry.title,
                                                    view.text_buffer,
                                                    entry.favorite);
                                break;
                            }
                        }
                    }
                    view.text_buffer.clear();
                    rebuild();
                }
            } else if (event.keysym == 0xff1b) { // Escape
                if (focus == "name") {
                    sink(Intent{.kind = Intent::Kind::edit_name,
                                .target = "cancel"});
                } else {
                    view.text_focus.clear();
                    view.text_buffer.clear();
                    rebuild();
                }
            }
            if (window) {
                (void)window->request_frame();
            }
            return;
        }
        // Esc：优先退出 Mini，否则关掉最上层弹层（Qt 版同序）。
        if (event.keysym == 0xff1b) {
            if (view.mini) {
                toggle_mini();
            } else if (view.term) {
                sink(Intent{.kind = Intent::Kind::dismiss_term});
            } else if (view.about) {
                sink(Intent{.kind = Intent::Kind::activate,
                            .target = "ctl.about.close"});
            } else if (view.xinpan) {
                view.xinpan.reset();
                rebuild();
            } else if (view.detail) {
                sink(Intent{.kind = Intent::Kind::activate,
                            .target = "ctl.detail.close"});
            } else if (view.history_save) {
                sink(Intent{.kind = Intent::Kind::activate,
                            .target = "ctl.history.save.cancel"});
            } else if (view.history) {
                sink(Intent{.kind = Intent::Kind::activate,
                            .target = "ctl.history.close"});
            } else if (view.settings) {
                sink(Intent{.kind = Intent::Kind::activate,
                            .target = "ctl.settings.close"});
            }
            if (window) {
                (void)window->request_frame();
            }
            return;
        }
        if ((event.mods & libliui::core::modifier_ctrl) != 0) {
            // Ctrl+S 存盘 / Ctrl+H 历史（编辑框与时间下拉已在本函数前面吞掉）。
            const std::uint32_t key = event.keysym;
            if (key == 's' || key == 'S' || key == 0x13) {
                sink(Intent{.kind = Intent::Kind::activate,
                            .target = "ctl.action.save"});
            } else if (key == 'h' || key == 'H' || key == 0x08) {
                sink(Intent{.kind = Intent::Kind::activate,
                            .target = "ctl.action.history"});
            }
            if (window) {
                (void)window->request_frame();
            }
            return;
        }
        const bool popup_open = view.term || view.about || view.detail ||
                                view.history || view.history_save ||
                                view.settings;
        if (!popup_open &&
            (event.keysym == 0xff51 || event.keysym == 0xff52 ||
             event.keysym == 0xff53 || event.keysym == 0xff54)) {
            // ←/↑ 上一时辰，→/↓ 下一时辰（刻盘一刻 10 分钟；命理改出生时间）。
            step_clock(event.keysym == 0xff51 || event.keysym == 0xff52 ? -1
                                                                        : 1);
            if (window) {
                (void)window->request_frame();
            }
            return;
        }
        if (event.text.size() != 1) {
            return;
        }
        const char digit = event.text[0];
        if (digit >= '1' && digit <= '6') {
            sink(Intent{.kind = Intent::Kind::switch_pan,
                        .target = {},
                        .value = digit - '0'});
            if (window) {
                (void)window->request_frame();
            }
        }
    };

    // 姓名编辑：提交 / 删除；IME 候选窗锚在输入框上。
    callbacks.close = [&application, &stopping]() {
        // 合成器请求关闭（Alt+F4、窗口菜单里的"关闭"等）。
        std::fprintf(stderr, "close requested by compositor\n");
        stopping.store(true);
        (void)application->stop();
    };
    callbacks.state = [&](const libliui::core::WindowState &state) {
        if (!state.maximized && !state.fullscreen && !state.tiled &&
            !view.mini && state.width >= 1024 && state.height >= 680) {
            normal_window_size = {state.width, state.height};
        }
        const bool changed =
            view.maximized != state.maximized ||
            view.tiled != state.tiled || view.fullscreen != state.fullscreen ||
            view.activated != state.activated;
        view.maximized = state.maximized;
        view.tiled = state.tiled;
        view.fullscreen = state.fullscreen;
        view.activated = state.activated;
        if (changed) {
            std::fprintf(stderr,
                         "window: %ux%u maximized=%d tiled=%d fullscreen=%d "
                         "activated=%d csd=%d\n",
                         state.width, state.height, state.maximized ? 1 : 0,
                         state.tiled ? 1 : 0, state.fullscreen ? 1 : 0,
                         state.activated ? 1 : 0,
                         state.client_side_decorations ? 1 : 0);
            rebuild();
            if (window) {
                (void)window->request_frame();
            }
        }
    };
    callbacks.text_input = [&](const libliui::core::TextInputEvent &event) {
        if (view.text_focus.empty()) {
            return;
        }
        std::string &buffer = view.text_buffer;
        for (std::uint32_t at = 0; at < event.delete_before; ++at) {
            if (buffer.empty()) {
                break;
            }
            buffer.pop_back();
            while (!buffer.empty() &&
                   (static_cast<unsigned char>(buffer.back()) & 0xC0) == 0x80) {
                buffer.pop_back();
            }
        }
        buffer += event.commit;
        rebuild();
        if (window) {
            (void)window->request_frame();
        }
    };

    auto created = Window::create(
        *application,
        Window::Options{.width = static_cast<std::uint32_t>(options.width),
                        .height = static_cast<std::uint32_t>(options.height),
                        .title = "阴盘奇门"},
        std::move(callbacks));
    if (!created) {
        std::fprintf(stderr, "window creation failed\n");
        return 1;
    }
    window = std::move(*created);
    request_frame_cb = [&] {
        if (window) {
            (void)window->request_frame();
        }
    };
    if (instance) {
        instance->set_wake([&] {
            auto *task = new std::function<void()>([&] {
                // 窗口最小化时可能没有帧回调；激活请求必须直接在主循环处理。
                apply_instance_activation();
                if (window) {
                    (void)window->request_frame();
                }
            });
            if (!application->post(&run_main_task, task)) {
                delete task;
            }
        });
        (void)window->request_frame();
    }
    // Mini 窗口尺寸切换（同步做；animate 为 false 时（自测 / 截图）不动窗口）。
    sync_mini_window = [&]() {
        if (!window || !animate) {
            return;
        }
        if (view.mini) {
            pre_mini_size = {
                static_cast<std::uint32_t>(view.viewport_width),
                static_cast<std::uint32_t>(view.viewport_height)};
            const MiniModeContract contract = mini_mode_contract(true);
            (void)window->set_min_size(
                static_cast<std::uint32_t>(contract.min_width),
                static_cast<std::uint32_t>(contract.min_height));
            (void)window->set_size(static_cast<std::uint32_t>(contract.width),
                                   static_cast<std::uint32_t>(contract.height));
        } else {
            // 完整模式仍受全布局最小尺寸约束；先放宽下限再恢复完整窗口。
            (void)window->set_min_size(1024, 680);
            if (pre_mini_size.first > 0 && pre_mini_size.second > 0) {
                (void)window->set_size(pre_mini_size.first,
                                       pre_mini_size.second);
            }
        }
    };
    // 盘面符号字号固定，窗口太矮时宫内文字会溢出；给一个下限。
    if (view.mini) {
        const MiniModeContract contract = mini_mode_contract(true);
        (void)window->set_min_size(
            static_cast<std::uint32_t>(contract.min_width),
            static_cast<std::uint32_t>(contract.min_height));
    } else {
        (void)window->set_min_size(1024, 680);
    }
    window_control = [&](const std::string &action, float x, float y) {
        if (action == "win.min") {
            (void)window->minimize();
        } else if (action == "win.max") {
            (void)window->toggle_maximize();
        } else if (action == "win.close") {
            stopping.store(true);
            (void)application->stop();
        } else if (action == "win.move") {
            (void)window->move();
        } else if (action == "win.menu") {
            (void)window->show_menu(static_cast<std::int32_t>(x),
                                    static_cast<std::int32_t>(y));
        }
        (void)window->request_frame();
    };
    if (options.csd) {
        (void)window->set_decoration_mode(
            libliui::core::DecorationMode::client_side);
        (void)window->set_shadow(28, 8);
        (void)window->set_transparent(true);
    }
    if (!options.agency.empty()) {
        AgencyHooks hooks;
        hooks.intent = [&](const Intent &intent) {
            sink(intent);
            refresh_world();
            (void)window->request_frame();
        };
        hooks.invoke = [&](const std::string &target) {
            if (target.starts_with("win.") && window_control) {
                window_control(target, 0.0f, 0.0f);
                return;
            }
            dispatch_target(target);
            refresh_world();
            (void)window->request_frame();
        };
        // 注入之后立即同步 World：否则紧接着的 observe.snapshot 拿到的是
        // 上一帧的投影（输入不经过 hooks.intent / hooks.invoke）。
        hooks.pointer = [&](const libliui::core::PointerEvent &event) {
            (void)window->inject_pointer(event);
            refresh_world();
            (void)window->request_frame();
        };
        hooks.key = [&](const libliui::core::KeyEvent &event) {
            (void)window->inject_key(event);
            refresh_world();
            (void)window->request_frame();
        };
        hooks.text = [&](const libliui::core::TextInputEvent &event) {
            (void)window->inject_text_input(event);
            refresh_world();
            (void)window->request_frame();
        };
        hooks.request_frame = [&] { (void)window->request_frame(); };
        if (!agency.start(options.agency, std::move(hooks))) {
            std::fprintf(stderr, "Agency 启动失败\n");
            return 1;
        }
        // 从单调时钟切到 World 时间：加偏移保持连续，World 暂停时动画也停。
        clock_offset = seconds() - agency.world_seconds();
        agency_pump.emplace([&application, &stopping, agency_tick,
                             &agency_tick_pending, &agency_tick_state](
                                std::stop_token stop) {
            // 退出时先停投递；平时同一时刻最多挂一个 tick（防主循环被 posts 饿死）。
            while (!stop.stop_requested() && !stopping.load()) {
                if (!agency_tick_pending.exchange(true)) {
                    (void)application->post(agency_tick, &agency_tick_state);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(16));
            }
        });
        std::fprintf(stderr, "agency: %s (atspi=%s)\n", options.agency.c_str(),
                     agency.atspi_available() ? "available" : "unavailable");
    }
    (void)window->set_app_id("yinpanqimen");
    (void)window->request_frame();

    if (!options.screenshot.empty() && !options.selftest) {
        const auto requested = window->capture_next(
            [&application, &options, &stopping](
                std::uint32_t width, std::uint32_t height,
                std::span<const std::uint8_t> pixels) {
                const bool ok = yinpanqimen::write_png_bgra(
                    options.screenshot, width, height, pixels);
                std::fprintf(stderr, "screenshot %s %ux%u\n",
                             ok ? "written" : "FAILED", width, height);
                stopping.store(true);
                (void)application->stop();
            });
        if (!requested) {
            std::fprintf(stderr, "window capture request failed\n");
            return 1;
        }
    }

    std::optional<std::jthread> quit_thread;
    if (options.quit_after_ms != 0) {
        quit_thread.emplace([&application, &options, &stopping](
                                std::stop_token stop) {
            const auto deadline =
                std::chrono::steady_clock::now() +
                std::chrono::milliseconds(options.quit_after_ms);
            while (!stop.stop_requested() &&
                   std::chrono::steady_clock::now() < deadline) {
                std::this_thread::sleep_for(std::chrono::milliseconds(25));
            }
            if (!stop.stop_requested()) {
                stopping.store(true);
                (void)application->stop();
            }
        });
    }

    const auto run = application->run();
    quit_thread.reset();
    agency_pump.reset();
    agency.stop();
    if (!run) {
        std::fprintf(stderr, "application run failed\n");
        return 1;
    }
    std::fprintf(stderr, "rendered %u frame(s)\n", frame_count);
    if (options.stats && stats_frames != 0) {
        const double n = static_cast<double>(stats_frames);
        std::fprintf(stderr,
                     "stats: %u frames | solve %.3f ms (max %.3f) | "
                     "draw+sync %.3f ms | frame cb %.3f ms (max %.3f) | "
                     "cache %zu entries, %zu hits, %zu misses | rebuilds "
                     "%llu/%llu needs\n",
                     stats_frames, stats_solve / n, stats_solve_max,
                     stats_draw / n, stats_frame / n, stats_frame_max,
                     layout_cache.size(), layout_cache.hits,
                     layout_cache.misses,
                     static_cast<unsigned long long>(rebuild_count),
                     static_cast<unsigned long long>(needs_rebuild_count));
    }
    if (!options.selftest && options.screenshot.empty() && chart &&
        frame_count > 0) {
        const auto saved =
            save_snapshot_file(state_dir / "last.json", snapshot_now());
        if (!saved) {
            std::fprintf(stderr, "last state not saved: %s\n",
                         saved.error().c_str());
        }
        int save_w = static_cast<int>(normal_window_size.first);
        int save_h = static_cast<int>(normal_window_size.second);
        if (save_w < 1024 || save_h < 680) {
            save_w = static_cast<int>(view.viewport_width);
            save_h = static_cast<int>(view.viewport_height);
        }
        if (save_w >= 1024 && save_h >= 680 && !view.mini &&
            !save_window_size(state_dir / "window.json", save_w, save_h)) {
            std::fprintf(stderr, "window size not saved\n");
        }
    }
    return frame_count > 0 ? 0 : 1;
}
