// headless 布局探针：不开窗口，只 solve 并打印指定节点的 box。
// 用来把"界面看起来不对"变成可复现的数值。
//
//   ./build/yinpanqimen_probe            # 默认场景：三个 fill(1) 列
//   ./build/yinpanqimen_probe align      # align_x=center 的 hug 子节点

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "libliui/ui/theme.hpp"
#include "libliui/xun.hpp"

#include "backend.hpp"
#include "scene.hpp"
#include "terms.hpp"
#include "view.hpp"

namespace {

namespace ui = libliui::ui;
namespace xun = libliui::xun;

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
    if (std::strcmp(mode, "terms") == 0) {
        yinpanqimen::QimenTermSource terms;
        for (const char *key : {"xing:任", "xing:蓬", "shen:符", "shen:蛇",
                                "men:杜", "gan:己", "gong:4", "stage:旺衰",
                                "stage:墓"}) {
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
    const bool align_mode = std::strcmp(mode, "align") == 0;
    const bool app_mode = std::strcmp(mode, "app") == 0;
    auto theme = ui::Theme::create(ui::ThemeKind::light);
    if (!theme) {
        std::fprintf(stderr, "theme creation failed\n");
        return 1;
    }
    auto engine = xun::Engine::create();
    if (!engine) {
        std::fprintf(stderr, "engine creation failed\n");
        return 1;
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
