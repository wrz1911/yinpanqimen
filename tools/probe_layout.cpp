// headless 布局探针：不开窗口，只 solve 并打印指定节点的 box。
// 用来把"界面看起来不对"变成可复现的数值。
//
//   ./build/yinpanqimen_probe            # 默认场景：三个 fill(1) 列
//   ./build/yinpanqimen_probe align      # align_x=center 的 hug 子节点

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <numeric>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "libliui/ui/theme.hpp"
#include "libliui/xun.hpp"

#include "backend.hpp"
#include "history.hpp"
#include "palette.hpp"
#include "scene.hpp"
#include "terms.hpp"
#include "view.hpp"

namespace {

namespace ui = libliui::ui;
namespace xun = libliui::xun;
namespace core = libliui::core;

// 与 app 一致的命名自定义色：brand 跟随 accent + 四害色（sihai.*）。
void add_qimen_custom_colors(ui::Theme &theme) {
    if (const auto accent = theme.color(ui::ThemeColor::accent)) {
        if (auto themed = theme.with_custom_color("brand", *accent)) {
            theme = std::move(*themed);
        }
    }
    struct SihaiColor {
        const char *name;
        const char *light;
        const char *dark;
    };
    static constexpr std::array<SihaiColor, 6> sihai{{
        {"sihai.xing", "#8E2A9E", "#D08CE8"},
        {"sihai.mu", "#9A4A08", "#E8945A"},
        {"sihai.xingmu", "#0A6FA8", "#57B9FF"},
        {"sihai.po", "#C0392B", "#E0705F"},
        {"sihai.kong", "#6F685D", "#8E877B"},
        {"sihai.ma", "#C0392B", "#E0705F"},
    }};
    const auto parse = [](const char *text) {
        unsigned int value = 0;
        if (std::sscanf(text, "#%6x", &value) != 1) {
            return core::Color{0.0f, 0.0f, 0.0f, 1.0f};
        }
        return core::Color{static_cast<float>((value >> 16) & 0xFF) / 255.0f,
                           static_cast<float>((value >> 8) & 0xFF) / 255.0f,
                           static_cast<float>(value & 0xFF) / 255.0f, 1.0f};
    };
    const bool dark = theme.is_dark();
    for (const SihaiColor &entry : sihai) {
        if (auto themed =
                theme.with_custom_color(entry.name, parse(dark ? entry.dark
                                                               : entry.light))) {
            theme = std::move(*themed);
        }
    }
}

using xun::Kind;
using xun::Length;
using xun::Node;
using xun::SizeSpec;

Node make_node(const std::string &id, Kind kind) {
    Node node;
    node.id = id;
    node.kind = kind;
    return node;
}

Node make_text(const std::string &id, const std::string &text) {
    Node node = make_node(id, Kind::text);
    node.text = text;
    node.layout.width = SizeSpec::hug();
    node.layout.height = SizeSpec::hug();
    return node;
}

void print(const xun::SolvedNode &node, const std::vector<std::string> &ids) {
    for (const std::string &id : ids) {
        if (const xun::SolvedNode *found = xun::find_node(node, id)) {
            std::printf("%-22s x=%8.2f w=%8.2f  center=%8.2f  (y=%7.2f "
                        "h=%7.2f)\n",
                        id.c_str(), found->box.x, found->box.width,
                        found->box.x + found->box.width * 0.5f, found->box.y,
                        found->box.height);
        } else {
            std::printf("%-22s (not found)\n", id.c_str());
        }
    }
}

xun::Scene make_fill_scene() {
    xun::Scene scene;
    scene.root = make_node("root", Kind::column);
    scene.root.layout.width = SizeSpec::fill();
    scene.root.layout.height = SizeSpec::fill();

    Node top = make_node("top", Kind::row);
    top.layout.width = SizeSpec::fill();
    top.layout.height = SizeSpec::hug();
    top.layout.padding = xun::Insets{Length::px(28), Length::px(18),
                                     Length::px(28), Length::px(18)};
    for (const char *id : {"top.left", "top.middle", "top.right"}) {
        Node column = make_node(id, Kind::column);
        column.layout.width = SizeSpec::fill();
        column.layout.height = SizeSpec::hug();
        top.children.push_back(column);
    }
    // 中间列：align_x=center，内含一个 hug 宽度的 row。
    top.children[1].layout.align_x = xun::Align::center;
    Node row = make_node("top.middle.row", Kind::row);
    row.layout.width = SizeSpec::hug();
    row.layout.height = SizeSpec::hug();
    for (int index = 0; index < 4; ++index) {
        row.children.push_back(
            make_text("top.middle.row.t" + std::to_string(index), "丙午"));
    }
    top.children[1].children.push_back(row);
    scene.root.children.push_back(top);
    return scene;
}

xun::Scene make_align_scene() {
    xun::Scene scene;
    scene.root = make_node("root", Kind::column);
    scene.root.layout.width = SizeSpec::fill();
    scene.root.layout.height = SizeSpec::fill();

    Node box = make_node("box", Kind::column);
    box.layout.width = SizeSpec::fixed(Length::px(400));
    box.layout.height = SizeSpec::fixed(Length::px(100));
    box.layout.align_x = xun::Align::center;
    box.children.push_back(make_text("label", "丙午"));
    scene.root.children.push_back(box);
    return scene;
}

} // namespace

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "";
    const bool align_mode = std::strcmp(mode, "align") == 0;
    const bool app_mode = std::strcmp(mode, "app") == 0;
    auto theme = ui::Theme::create(ui::ThemeKind::light);
    if (!theme) {
        std::fprintf(stderr, "theme creation failed\n");
        return 1;
    }
    // 与 app 一致：brand 跟随 accent + 四害自定义色。
    add_qimen_custom_colors(*theme);
    auto engine = xun::Engine::create();
    if (!engine) {
        std::fprintf(stderr, "engine creation failed\n");
        return 1;
    }
    if (std::strcmp(mode, "bench") == 0) {
        // 性能基准：全量 solve、LayoutCache 命中、只改一个节点（悬停）时的增量。
        yinpanqimen::ViewState view;
        view.request.time = {2026, 9, 23, 14, 0, 0};
        view.request.pan_type = qimen::PanType::Shi;
        view.selected_palace = 4;
        yinpanqimen::QimenChartSource source;
        const auto chart = source.fetch(view.request);
        if (!chart) {
            return 1;
        }
        const xun::Viewport viewport{1440.0f, 900.0f};
        const std::function<std::size_t(const xun::SolvedNode &)> count =
            [&](const xun::SolvedNode &node) -> std::size_t {
            std::size_t total = 1;
            for (const xun::SolvedNode &child : node.children) {
                total += count(child);
            }
            return total;
        };
        const auto bench = [](auto &&run, int rounds) {
            std::vector<double> samples;
            samples.reserve(static_cast<std::size_t>(rounds));
            for (int at = 0; at < rounds; ++at) {
                const auto start = std::chrono::steady_clock::now();
                run();
                samples.push_back(
                    std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - start)
                        .count());
            }
            std::ranges::sort(samples);
            const double sum = std::accumulate(samples.begin(), samples.end(), 0.0);
            return std::array<double, 3>{
                sum / static_cast<double>(rounds),
                samples[samples.size() / 2],
                samples.back()};
        };
        const auto report = [](const char *name, const std::array<double, 3> &ms) {
            std::printf("%-34s mean %6.3f ms  median %6.3f  max %6.3f\n", name,
                        ms[0], ms[1], ms[2]);
        };

        const xun::Scene scene = yinpanqimen::build_scene(view, *chart);
        std::printf("scene: %zu roles\n", scene.roles.size());
        report("build_scene", bench([&] { (void)yinpanqimen::build_scene(view, *chart); }, 200));

        std::size_t nodes = 0;
        report("solve (no cache)", bench([&] {
                   const auto plan = engine->solve(*theme, scene, viewport);
                   if (plan) {
                       nodes = count(plan->root);
                   }
               }, 200));
        std::printf("solved nodes: %zu\n", nodes);

        xun::LayoutCache cache;
        report("solve (cache, same scene)", bench([&] {
                   (void)engine->solve(*theme, scene, viewport, &cache);
               }, 200));
        std::printf("cache: %zu entries, %zu hits, %zu misses\n", cache.size(),
                    cache.hits, cache.misses);

        // 只改一个宫位的悬停：整棵 Scene 重建，但缓存应只失效这一棵子树。
        yinpanqimen::ViewState hovered = view;
        hovered.hovered_id = "board.palace.9";
        hovered.hovered_palace = 9;
        const xun::Scene scene2 = yinpanqimen::build_scene(hovered, *chart);
        report("solve (cache, one hover changed)", bench([&] {
                   (void)engine->solve(*theme, scene2, viewport, &cache);
               }, 200));
        std::printf("cache: %zu entries, %zu hits, %zu misses\n", cache.size(),
                    cache.hits, cache.misses);

        // 动画期间的真实路径：每帧重建 Scene + solve。
        report("rebuild + solve (cache)", bench([&] {
                   const xun::Scene next =
                       yinpanqimen::build_scene(hovered, *chart);
                   (void)engine->solve(*theme, next, viewport, &cache);
               }, 200));
        return 0;
    }
    if (std::strcmp(mode, "popups") == 0) {
        yinpanqimen::ViewState view;
        view.request.time = {2026, 9, 23, 14, 0, 0};
        view.request.pan_type = qimen::PanType::Shi;
        yinpanqimen::QimenChartSource source;
        const auto chart = source.fetch(view.request);
        if (!chart) {
            return 1;
        }
        view.settings = yinpanqimen::SettingsPopup{.font_note = "可选 2 个系统字体族"};
        view.font_families = {"Noto Sans", "Noto Serif CJK SC"};
        view.cjk_font_families = {"Noto Serif CJK SC"};
        view.fonts.cjk = "Noto Serif CJK SC";
        view.theme_name = "dark";
        view.history_backend_label = "http://127.0.0.1:8787";
        view.history = std::vector<yinpanqimen::HistoryEntry>{
            {"20261221-000000-000", "2026-09-23 14:00:00 时盘",
             "2026-12-21T00:00:00Z"}};
        view.history_activity = yinpanqimen::HistoryActivity::listing;
        view.notice = yinpanqimen::Notice{"保存失败：HTTP status 500", true};
        add_qimen_custom_colors(*theme);
        bool failed = false;
        for (const auto &[width, height] :
             {std::pair{1440.0f, 900.0f}, std::pair{1024.0f, 680.0f}}) {
            yinpanqimen::ViewState sized = view;
            sized.viewport_width = width;
            xun::Scene scene = yinpanqimen::build_scene(sized, *chart);
            yinpanqimen::seed_scene_channels(scene);
            const auto solved =
                engine->solve(*theme, scene, xun::Viewport{width, height});
            if (!solved) {
                std::printf("popups %gx%g: solve failed\n", width, height);
                failed = true;
                continue;
            }
            std::printf("popups %gx%g: %zu diagnostics\n", width, height,
                        solved->diagnostics.size());
            for (const xun::Diagnostic &diagnostic : solved->diagnostics) {
                std::printf("  [%s] %s: %s (need %.0f, have %.0f)\n",
                            diagnostic.severity == xun::Severity::error
                                ? "error"
                                : "warning",
                            diagnostic.node.c_str(),
                            diagnostic.message.c_str(), diagnostic.required,
                            diagnostic.available);
                failed = true;
            }
        }
        if (failed) {
            std::fprintf(stderr, "popup layout probe failed\n");
            return 1;
        }
        std::printf("popup layout probe passed\n");
        return 0;
    }
    if (std::strcmp(mode, "golden") == 0) {
        // headless 布局回归：固定 Scene / viewport → 节点 id 集合的指纹 + 诊断。
        // 指纹不随字体度量漂移（只记录 id 与诊断），专门抓结构/布局回归。
        bool write = false;
        std::filesystem::path path = "tests/golden/layout.json";
        for (int at = 2; at < argc; ++at) {
            if (std::strcmp(argv[at], "--write") == 0) {
                write = true;
            } else {
                path = argv[at];
            }
        }
        yinpanqimen::QimenChartSource chart_source;
        yinpanqimen::QimenMingLiSource mingli_source;
        const auto collect_ids = [&](const auto &self,
                                     const xun::SolvedNode &node,
                                     std::vector<std::string> &ids) -> void {
            ids.push_back(node.id);
            for (const xun::SolvedNode &child : node.children) {
                self(self, child, ids);
            }
        };
        const auto fingerprint = [](const std::vector<std::string> &ids) {
            std::uint64_t hash = 1469598103934665603ULL;
            for (const std::string &id : ids) {
                for (const char c : id) {
                    hash ^= static_cast<unsigned char>(c);
                    hash *= 1099511628211ULL;
                }
                hash ^= 0xff;
                hash *= 1099511628211ULL;
            }
            return hash;
        };
        const auto sizes = std::array{
            std::pair{1440.0f, 900.0f}, std::pair{1100.0f, 720.0f},
            std::pair{1024.0f, 680.0f}};
        nlohmann::json cases = nlohmann::json::object();
        const auto add_case = [&](const std::string &name,
                                  const yinpanqimen::ViewState &view,
                                  const qimen::ChartData &chart) {
            nlohmann::json entry = nlohmann::json::object();
            for (const auto &[width, height] : sizes) {
                yinpanqimen::ViewState sized = view;
                sized.viewport_width = width;
                sized.viewport_height = height;
                xun::Scene scene = yinpanqimen::build_scene(sized, chart);
                yinpanqimen::seed_scene_channels(scene);
                const auto solved = engine->solve(*theme, scene,
                                                  xun::Viewport{width, height});
                nlohmann::json item;
                if (!solved) {
                    item["solve"] = false;
                } else {
                    std::vector<std::string> ids;
                    collect_ids(collect_ids, solved->root, ids);
                    std::ranges::sort(ids);
                    item["solve"] = true;
                    item["node_count"] = ids.size();
                    item["nodes_fingerprint"] =
                        std::to_string(fingerprint(ids));
                    nlohmann::json diagnostics = nlohmann::json::array();
                    for (const xun::Diagnostic &diagnostic :
                         solved->diagnostics) {
                        diagnostics.push_back(
                            nlohmann::json{{"node", diagnostic.node},
                                           {"message", diagnostic.message}});
                    }
                    item["diagnostics"] = std::move(diagnostics);
                }
                entry[std::to_string(static_cast<int>(width)) + "x" +
                      std::to_string(static_cast<int>(height))] = item;
            }
            cases[name] = std::move(entry);
        };
        nlohmann::json document;
        document["version"] = 1;
        qimen::ChartDataOptions shi_options;
        shi_options.time = {2026, 9, 23, 14, 0, 0};
        shi_options.pan_type = qimen::PanType::Shi;
        shi_options.now_year = 2026;
        std::optional<qimen::ChartData> shi_chart;
        for (const qimen::PanType pan : yinpanqimen::palette::pan_types) {
            qimen::ChartDataOptions options;
            options.time = {2026, 9, 23, 14, 0, 0};
            options.pan_type = pan;
            options.now_year = 2026;
            options.degree = 0;
            options.shanxiang_year = 2026;
            options.mingli_time = qimen::CivilTime{1990, 5, 20, 8, 30, 0};
            options.gender = "乾造";
            options.name = "测试";
            const auto chart = chart_source.fetch(options, -1);
            if (!chart) {
                std::fprintf(stderr, "golden fetch failed\n");
                return 1;
            }
            yinpanqimen::ViewState view;
            view.request = options;
            if (pan == qimen::PanType::MingLi) {
                view.mingli_drill =
                    yinpanqimen::MingLiDrill{.dayun = 1,
                                             .year = 2026,
                                             .month = 6,
                                             .day = 15};
                const yinpanqimen::MingLiQuery query{
                    .dayun = 1, .year = 2026, .month = 6, .day = 15,
                    .current_year = 2026};
                if (auto drilled = mingli_source.view(*chart, query)) {
                    view.mingli_drill_view = std::move(*drilled);
                }
                if (auto table = mingli_source.table(*chart, query)) {
                    view.mingli_table = std::move(*table);
                }
            }
            if (pan == qimen::PanType::Shi) {
                shi_chart = *chart;
            }
            add_case(std::string(qimen::pan_type_save_mode(pan)), view,
                     *chart);
        }
        if (shi_chart) {
            yinpanqimen::ViewState base;
            base.request = shi_options;
            base.selected_palace = 4;
            {
                yinpanqimen::ViewState mini = base;
                mini.mini = true;
                add_case("state.mini", mini, *shi_chart);
            }
            {
                yinpanqimen::ViewState term = base;
                term.term = yinpanqimen::TermPopup{
                    .key = "shen:符",
                    .title = "八神",
                    .paragraphs = {"示例"},
                    .blocks = {
                        yinpanqimen::TermBlock{
                            .kind = yinpanqimen::TermBlockKind::numbered,
                            .number = "1",
                            .title = "条目标题",
                            .description = "条目说明"},
                        yinpanqimen::TermBlock{
                            .kind = yinpanqimen::TermBlockKind::paragraph,
                            .spans = {yinpanqimen::TermSpan{.text = "示例段落"}}},
                        yinpanqimen::TermBlock{
                            .kind = yinpanqimen::TermBlockKind::gap,
                            .height = 6.0}}};
                add_case("state.term", term, *shi_chart);
            }
            {
                yinpanqimen::ViewState rotation = base;
                rotation.side_tab = "rotation";
                add_case("state.side_rotation", rotation, *shi_chart);
                yinpanqimen::ViewState jinkou = base;
                jinkou.side_tab = "jinkou";
                add_case("state.side_jinkou", jinkou, *shi_chart);
                yinpanqimen::ViewState collapsed = base;
                collapsed.side_collapsed = {"side.detail", "side.legend"};
                add_case("state.side_collapsed", collapsed, *shi_chart);
                yinpanqimen::ViewState picker = base;
                picker.time_picker = "hour";
                add_case("state.time_picker", picker, *shi_chart);
                yinpanqimen::ViewState about = base;
                about.about = yinpanqimen::AboutPopup{
                    .rows = {{"应用", "阴盘奇门 · yinpanqimen"},
                             {"配置文件", "/tmp/state/last.json"},
                             {"历史文件", "/tmp/state/history"}},
                    .notes = {"单用户排盘程序；时间按输入的本地时间。"}};
                add_case("state.about", about, *shi_chart);
            }
            {
                yinpanqimen::ViewState detail = base;
                yinpanqimen::DetailPopup popup;
                popup.palace = 4;
                popup.pages.push_back(yinpanqimen::DetailPage{
                    .title = "宫位",
                    .blocks = {yinpanqimen::TermBlock{
                                   .kind = yinpanqimen::TermBlockKind::paragraph,
                                   .spans = {yinpanqimen::TermSpan{.text = "示例段落"}}},
                               yinpanqimen::TermBlock{
                                   .kind = yinpanqimen::TermBlockKind::numbered,
                                   .number = "1",
                                   .title = "示例条目",
                                   .description = "示例说明"}},
                    .paragraphs = {"示例段落"}});
                popup.pages.push_back(
                    yinpanqimen::DetailPage{.title = "八神 · 值符",
                                            .paragraphs = {"示例"}});
                detail.detail = std::move(popup);
                add_case("state.detail", detail, *shi_chart);
            }
            {
                yinpanqimen::ViewState history = base;
                history.history = std::vector<yinpanqimen::HistoryEntry>{
                    {.id = "20261221-100000-001", .title = "2026-09-23 时盘"},
                    {.id = "20261221-100001-002", .title = "2026-09-23 刻盘"}};
                history.history_total = 20;
                history.history_page = 1;
                history.history_query = "2026";
                history.text_focus = "history.search";
                history.text_buffer = "2026";
                add_case("state.history", history, *shi_chart);
            }
            {
                yinpanqimen::ViewState settings = base;
                settings.settings = yinpanqimen::SettingsPopup{"示例"};
                settings.export_dir_label = "/tmp/example-state/exports";
                settings.history_token_label = "（本地不需要）";
                add_case("state.settings", settings, *shi_chart);
            }
            {
                yinpanqimen::ViewState notice = base;
                notice.notice = yinpanqimen::Notice{"已保存"};
                add_case("state.notice", notice, *shi_chart);
            }
            {
                qimen::ChartDataOptions xin_options = shi_options;
                xin_options.pan_type = qimen::PanType::Xin;
                if (const auto xin_chart = chart_source.fetch(xin_options, -1)) {
                    yinpanqimen::ViewState xin;
                    xin.request = xin_options;
                    xin.selected_palace = 4;
                    yinpanqimen::XinPanDraft draft;
                    draft.palace = 4;
                    draft.cell.deity = "值符";
                    draft.cell.star = "天辅";
                    draft.cell.gate = "杜门";
                    draft.cell.heaven_stem = "戊";
                    draft.cell.heaven_stem2 = "己";
                    draft.cell.earth_stem = "丙";
                    draft.cell.earth_stem2 = "丁";
                    xin.xinpan = draft;
                    add_case("state.xinpan", xin, *xin_chart);
                }
            }
        }
        document["cases"] = std::move(cases);
        const std::string text = document.dump(2) + "\n";
        if (write) {
            std::error_code error;
            if (!path.parent_path().empty()) {
                std::filesystem::create_directories(path.parent_path(), error);
            }
            std::ofstream out(path);
            out << text;
            std::printf("golden written: %s (%zu cases)\n", path.c_str(),
                        document["cases"].size());
            return 0;
        }
        std::ifstream in(path, std::ios::binary);
        if (!in) {
            std::fprintf(stderr,
                         "golden missing: %s（先跑 golden --write %s）\n",
                         path.c_str(), path.c_str());
            return 1;
        }
        const std::string expected((std::istreambuf_iterator<char>(in)),
                                   std::istreambuf_iterator<char>());
        if (expected != text) {
            std::fprintf(stderr, "golden mismatch: %s（确认是有意改动后 --write 更新）\n",
                         path.c_str());
            return 1;
        }
        std::printf("golden probe passed: %s (%zu cases)\n", path.c_str(),
                    document["cases"].size());
        return 0;
    }
    if (std::strcmp(mode, "mingli") == 0) {
        qimen::ChartDataOptions options;
        options.pan_type = qimen::PanType::MingLi;
        options.time = {2026, 9, 23, 14, 0, 0};
        options.mingli_time = qimen::CivilTime{1990, 5, 20, 8, 30, 0};
        options.gender = "乾造";
        options.now_year = 2026;
        auto chart = qimen::create_chart_data(options);
        if (!chart || !chart->ming_li) {
            std::fprintf(stderr, "mingli chart unavailable\n");
            return 1;
        }
        yinpanqimen::QimenMingLiSource source;
        const yinpanqimen::MingLiQuery query{
            .dayun = 1, .year = 2026, .month = 6, .day = 15,
            .day_index = 1, .hour = 0, .current_year = 2026};
        auto view = source.view(*chart, query);
        if (!view || !view->month || !view->day || !view->hour) {
            std::fprintf(stderr, "mingli view incomplete\n");
            return 1;
        }
        auto table = source.table(*chart, query);
        if (!table || table->columns.empty()) {
            std::fprintf(stderr, "mingli table unavailable\n");
            return 1;
        }
        auto panel = source.panel(*chart, query);
        if (!panel || panel->tables.empty()) {
            std::fprintf(stderr, "mingli panel unavailable\n");
            return 1;
        }
        std::size_t panel_cells = 0;
        std::size_t panel_runs = 0;
        for (const auto &panel_table : panel->tables) {
            for (const auto &row : panel_table.rows) {
                panel_cells += row.size();
                for (const auto &cell : row) {
                    for (const auto &block : cell.blocks) {
                        panel_runs += block.runs.size();
                    }
                }
            }
        }
        std::size_t table_years = 0;
        bool table_ten_god = false;
        for (const auto &column : table->columns) {
            table_years += column.years.size();
            for (const auto &year : column.years) {
                table_ten_god = table_ten_god || !year.ten_god.empty();
            }
        }
        std::printf("mingli dayun=%zu years=%zu months=%zu days=%zu hours=%zu selected_day=%d hour=%d table_columns=%zu table_years=%zu selected_dayun=%d selected_year=%d ten_god=%d panel_tables=%zu panel_cells=%zu panel_runs=%zu\n",
                    view->dayun.dayuns.size(), view->dayun.years.size(),
                    view->month->months.size(), view->day->days.size(),
                    view->hour->hours.size(), view->day->selected_day_index,
                    view->hour->selected_hour, table->columns.size(),
                    table_years, table->selected_dayun, table->selected_year,
                    table_ten_god ? 1 : 0, panel->tables.size(), panel_cells,
                    panel_runs);
        return 0;
    }
    if (std::strcmp(mode, "xinpan") == 0) {
        qimen::ChartDataOptions options;
        options.pan_type = qimen::PanType::Xin;
        options.time = {2026, 9, 23, 14, 0, 0};
        options.now_year = 2026;
        yinpanqimen::QimenChartSource base;
        yinpanqimen::ChartSession session(base);
        auto first = session.fetch(options);
        if (!first) {
            std::fprintf(stderr, "xinpan fetch failed\n");
            return 1;
        }
        if (!first->jin_kou) {
            std::fprintf(stderr, "xinpan jinkou panel missing\n");
            return 1;
        }
        qimen::XinPanCell cell;
        cell.deity = "值符";
        cell.star = "测试星";
        cell.gate = "开门";
        cell.heaven_stem = "甲";
        cell.earth_stem = "乙";
        if (!qimen::apply_xinpan_cell(*first, 6, cell)) {
            std::fprintf(stderr, "xinpan apply failed\n");
            return 1;
        }
        session.remember(options, -1, *first);
        auto again = session.fetch(options);
        auto other_time = options;
        other_time.time.hour = 15;
        auto away = session.fetch(other_time);
        auto back = session.fetch(options);
        const bool restored = again && away && back &&
                              again->operator[](6).star.value_or("") == "测试星" &&
                              back->operator[](6).star.value_or("") == "测试星";
        session.forget(options, -1);
        auto fresh = session.fetch(options);
        const bool cleared = fresh && !fresh->operator[](6).star.has_value();
        if (!restored || !cleared) {
            std::fprintf(stderr, "xinpan writeback failed\n");
            return 1;
        }
        yinpanqimen::QimenXinPanSource xinpan_source;
        const auto yin_options = xinpan_source.kun2_options(true);
        const auto yang_options = xinpan_source.kun2_options(false);
        if (yin_options.first.empty() || yin_options.second.empty() ||
            yang_options.first.empty() || yang_options.second.empty()) {
            std::fprintf(stderr, "xinpan kun2 options failed\n");
            return 1;
        }
        // overlay 快照往返（last.json 路径）由 probe history 覆盖；这里验证会话内写回。
        std::printf("xinpan writeback probe passed (kun2 yin=%s/%s yang=%s/%s)\n",
                    yin_options.first.c_str(), yin_options.second.c_str(),
                    yang_options.first.c_str(), yang_options.second.c_str());
        return 0;
    }
    if (std::strcmp(mode, "terms") == 0) {
        yinpanqimen::QimenTermSource terms;
        for (const char *key : {"xing:任", "xing:蓬", "shen:符", "shen:蛇",
                                "men:杜", "gan:己", "gong:4", "gong:5", "stage:旺衰",
                                "stage:墓", "geju:乙丙", "shi_shen:食神",
                                "na_yin:海中金", "shen_sha:天乙贵人",
                                "wu_cheng:shen:值符", "wu_cheng:gan_ke_ying:乙",
                                "help:xuannv", "help:jinkou"}) {
            const auto entry = terms.lookup(key);
            std::printf("%-12s -> %s\n", key,
                        entry ? entry->title.c_str() : "(null)");
            if (entry) {
                for (const std::string &line : entry->paragraphs) {
                    std::printf("    %.60s\n", line.c_str());
                }
            }
        }
        return 0;
    }
    if (std::strcmp(mode, "history") == 0) {
        const auto stamp = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path root =
            std::filesystem::temp_directory_path() /
            ("yinpanqimen-probe-history-" + std::to_string(stamp));
        yinpanqimen::HistoryStore store(root);
        yinpanqimen::ViewSnapshot snapshot;
        snapshot.request.time = {2026, 9, 23, 14, 0, 0};
        snapshot.request.pan_type = qimen::PanType::Ke;
        snapshot.request.custom_ju = 3;
        snapshot.jinkou_difen = 4;
        snapshot.rotation = 2;
        snapshot.ring_mode = 3;
        snapshot.selected_palace = 4;
        snapshot.side_scroll = 12.5f;
        snapshot.theme_name = "dark";
        snapshot.dark = true;
        snapshot.theme_text = "accent=#112233\nradius=12\n";
        snapshot.font_latin = "DejaVu Sans";
        snapshot.font_cjk = "Noto Serif CJK SC";
        snapshot.font_numeric = "DejaVu Sans Mono";
        snapshot.font_lyrics = "Noto Serif CJK SC";
        snapshot.font_alt = "Noto Sans";
        snapshot.note = "probe note";
        snapshot.favorite = true;
        {
            yinpanqimen::XinPanOverlay overlay;
            overlay.request_key = "probe-request-key";
            yinpanqimen::XinPanOperation cell_op;
            cell_op.palace = 6;
            cell_op.cell.deity = "值符";
            cell_op.cell.star = "测试星";
            cell_op.cell.gate = "开门";
            cell_op.cell.heaven_stem = "甲";
            cell_op.cell.earth_stem = "乙";
            overlay.operations.push_back(std::move(cell_op));
            yinpanqimen::XinPanOperation fill_op;
            fill_op.fill = true;
            fill_op.palace = 4;
            fill_op.fill_result.ju_gong = 1;
            for (std::size_t at = 0; at < 9; ++at) {
                fill_op.fill_result.an_gan[at] = "甲";
                fill_op.fill_result.cells[at].star = "天蓬";
            }
            overlay.operations.push_back(std::move(fill_op));
            snapshot.xinpan = std::move(overlay);
        }
        snapshot.title = "probe";
        const auto archive = yinpanqimen::archive_json(snapshot);
        const auto parsed_archive = yinpanqimen::parse_archive(archive);
        const bool archive_ok =
            parsed_archive && parsed_archive->title == snapshot.title &&
            parsed_archive->note == snapshot.note &&
            parsed_archive->favorite && parsed_archive->xinpan &&
            parsed_archive->xinpan->request_key == "probe-request-key";
        const auto saved = store.save(snapshot);
        if (!saved) {
            std::fprintf(stderr, "history save failed: %s\n",
                         saved.error().c_str());
            return 1;
        }
        const auto listed = store.list();
        const auto loaded = store.load(saved->id);
        bool ok = archive_ok && listed.has_value() && listed->size() == 1 &&
                  loaded.has_value() &&
                  loaded->request.pan_type == qimen::PanType::Ke &&
                  loaded->selected_palace == 4 &&
                  loaded->rotation == 2 &&
                  loaded->jinkou_difen == 4 &&
                  loaded->theme_name == "dark" &&
                  loaded->font_cjk == "Noto Serif CJK SC" &&
                  loaded->font_alt == "Noto Sans" &&
                  loaded->note == "probe note" && loaded->favorite &&
                  std::abs(loaded->side_scroll - 12.5f) < 0.01f &&
                  loaded->xinpan &&
                  loaded->xinpan->request_key == "probe-request-key" &&
                  loaded->xinpan->operations.size() == 2 &&
                  loaded->xinpan->operations[0].cell.star == "测试星" &&
                  loaded->xinpan->operations[1].fill &&
                  loaded->xinpan->operations[1].fill_result.cells[0].star ==
                      "天蓬";
        bool ok_meta = false;
        if (loaded) {
            yinpanqimen::HistoryMeta meta;
            meta.title = "probe meta";
            meta.note = "edited note";
            meta.favorite = true;
            const auto updated = store.update_meta(saved->id, meta);
            const auto reloaded = store.load(saved->id);
            ok_meta = updated.has_value() && reloaded &&
                      reloaded->title == "probe meta" &&
                      reloaded->note == "edited note" &&
                      reloaded->favorite;
            const auto exported = store.export_json();
            ok_meta = ok_meta && exported &&
                      exported->find("probe meta") != std::string::npos;
            if (exported) {
                const auto imported = store.import_json(*exported);
                ok_meta = ok_meta && imported && *imported == 1;
            }
        }
        const auto removed = store.remove(saved->id);
        const auto cleared = store.clear();
        const auto after = store.list();
        ok = ok && ok_meta && removed.has_value() && cleared.has_value() &&
             after.has_value() && after->empty();
        if (ok) {
            const auto unique_first = store.save_unique(snapshot);
            const auto unique_second = store.save_unique(snapshot);
            const auto unique_list = store.list();
            ok = unique_first && unique_second && unique_list &&
                 unique_list->size() == 1;
        }
        std::error_code error;
        std::filesystem::remove_all(root, error);
        if (!ok) {
            std::fprintf(stderr, "history probe failed\n");
            return 1;
        }
        std::printf("history probe passed: %s\n", saved->id.c_str());
        return 0;
    }
    xun::Scene scene = align_mode ? make_align_scene() : make_fill_scene();
    if (app_mode) {
        yinpanqimen::ViewState view;
        view.request.time = {2026, 9, 23, 14, 0, 0};
        view.request.pan_type = qimen::PanType::Shi;
        yinpanqimen::QimenChartSource source;
        const auto chart = source.fetch(view.request);
        if (!chart) {
            std::fprintf(stderr, "fetch failed: %s\n", chart.error().c_str());
            return 1;
        }
        scene = yinpanqimen::build_scene(view, *chart);
    }
    const auto plan = engine->solve(*theme, scene, {1440.0f, 900.0f});
    if (!plan) {
        std::fprintf(stderr, "solve failed\n");
        return 1;
    }
    std::printf("viewport 1440x900, center x = 720.00\n");
    if (app_mode) {
        // 打印 board.palace.4 子树的所有 id
        if (const xun::SolvedNode *cell = xun::find_node(plan->root, "board.palace.4")) {
            std::printf("palace.4 subtree:");
            const auto walk = [&](const auto &self, const xun::SolvedNode &n) -> void {
                std::printf(" %s", n.id.c_str());
                for (const xun::SolvedNode &c : n.children) self(self, c);
            };
            walk(walk, *cell);
            std::printf("\n");
        }
        print(plan->root, {"top", "top.left", "top.pillars",
                           "top.pillars.row", "top.pillar.0", "top.right",
                           "body", "nav", "center", "board", "board.grid",
                           "side"});
    } else if (align_mode) {
        print(plan->root, {"root", "box", "label"});
    } else {
        print(plan->root, {"top", "top.left", "top.middle", "top.middle.row",
                           "top.right"});
    }
    for (const xun::Diagnostic &diagnostic : plan->diagnostics) {
        std::printf("diagnostic [%s] %s: %s\n",
                    diagnostic.severity == xun::Severity::error ? "error"
                                                               : "warning",
                    diagnostic.node.c_str(), diagnostic.message.c_str());
    }
    return 0;
}
