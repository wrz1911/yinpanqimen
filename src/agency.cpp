#include "agency.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>
#include <xkbcommon/xkbcommon.h>

#include <qimen/constants/names.h>

#include "palette.hpp"

namespace yinpanqimen {
namespace {

namespace core = libliui::core;
namespace xun = libliui::xun;

struct CommandDef {
    const char *name;
    const char *description;
    const char *arguments_json;
    const char *example_json;
};

// 命令是应用语言的动词；人点按钮、Agent 调命令走同一个 sink。
constexpr CommandDef kCommands[] = {
    {"pan.switch",
     "切换盘型：1 时盘、2 刻盘、3 心盘、4 山向、5 穿壬、6 命理",
     R"({"type":"object","properties":{"pan":{"type":"integer","minimum":1,"maximum":6}},)"
     R"("required":["pan"],"additionalProperties":false})",
     R"({"pan":1})"},
    {"time.shift",
     "排盘时间按小时步进；0 表示取当前时刻",
     R"({"type":"object","properties":{"hours":{"type":"integer","minimum":-240,"maximum":240}},)"
     R"("required":["hours"],"additionalProperties":false})",
     R"({"hours":1})"},
    {"time.set",
     "直接设置排盘时间，格式 YYYY-MM-DD HH:MM",
     R"({"type":"object","properties":{"time":{"type":"string"}},)"
     R"("required":["time"],"additionalProperties":false})",
     R"({"time":"2026-09-23 14:00"})"},
    {"palace.select",
     "选中宫位（1–9）；再次选中同一宫等于取消，0 也取消",
     R"({"type":"object","properties":{"palace":{"type":"integer","minimum":0,"maximum":9}},)"
     R"("required":["palace"],"additionalProperties":false})",
     R"({"palace":4})"},
    {"term.show",
     "显示术语释义；key 形如 shen:符 / xing:任 / men:杜 / gan:己 / gong:4 / stage:旺衰",
     R"({"type":"object","properties":{"key":{"type":"string"}},)"
     R"("required":["key"],"additionalProperties":false})",
     R"({"key":"xing:任"})"},
    {"jinkou.select",
     "金口诀选课（地分索引 0–11）",
     R"({"type":"object","properties":{"difen":{"type":"integer","minimum":0,"maximum":11}},)"
     R"("required":["difen"],"additionalProperties":false})",
     R"({"difen":0})"},
    {"subchart.select",
     "山向副盘（索引 0–12）",
     R"({"type":"object","properties":{"index":{"type":"integer","minimum":0,"maximum":12}},)"
     R"("required":["index"],"additionalProperties":false})",
     R"({"index":6})"},
    {"chart.summary",
     "返回当前盘面的文字摘要（只读）",
     R"({"type":"object","properties":{},"additionalProperties":false})",
     "{}"},
};

bool append_json(char **out, const nlohmann::json &json) {
    const std::string encoded = json.dump();
    char *copy = static_cast<char *>(std::malloc(encoded.size() + 1));
    if (copy == nullptr) {
        return false;
    }
    std::memcpy(copy, encoded.c_str(), encoded.size() + 1);
    *out = copy;
    return true;
}

core::PointerEventType pointer_phase(const std::string &phase) {
    if (phase == "press") {
        return core::PointerEventType::press;
    }
    if (phase == "release") {
        return core::PointerEventType::release;
    }
    if (phase == "enter") {
        return core::PointerEventType::enter;
    }
    if (phase == "leave") {
        return core::PointerEventType::leave;
    }
    if (phase == "scroll") {
        return core::PointerEventType::scroll;
    }
    if (phase == "relative_motion") {
        return core::PointerEventType::relative_motion;
    }
    return core::PointerEventType::move;
}

core::PointerButton pointer_button(const std::string &button) {
    if (button == "left") {
        return core::PointerButton::left;
    }
    if (button == "right") {
        return core::PointerButton::right;
    }
    if (button == "middle") {
        return core::PointerButton::middle;
    }
    return core::PointerButton::none;
}

// 工具列开关当前是否打开（与 Scene 的选中态同一份判断）。
bool tool_is_on(std::string_view id, const ViewState &view) {
    if (id == "ctl.tool.tianmen") {
        return view.ring_mode == RingMode::tianmen;
    }
    if (id == "ctl.tool.xuannv") {
        return view.ring_mode == RingMode::xuannv;
    }
    if (id == "ctl.tool.general_year") {
        return view.ring_mode == RingMode::general_year;
    }
    if (id == "ctl.tool.general_month") {
        return view.ring_mode == RingMode::general_month;
    }
    if (id == "ctl.tool.general_day") {
        return view.ring_mode == RingMode::general_day;
    }
    if (id == "ctl.tool.general_hour") {
        return view.ring_mode == RingMode::general_hour;
    }
    if (id == "ctl.tool.life") {
        return view.show_life_stage;
    }
    if (id == "ctl.tool.earth") {
        return view.show_earth_deity;
    }
    if (id == "ctl.tool.human") {
        return view.show_human_deity;
    }
    return false;
}

// 节点的显示名：自身文本 → ".value" 文本子孙 → 第一个文本子孙 → id。
std::string node_title(const xun::SolvedNode &node) {
    if (!node.text_content.empty()) {
        return node.text_content;
    }
    for (const xun::SolvedNode &child : node.children) {
        if (child.id.ends_with(".value") && !child.text_content.empty()) {
            return child.text_content;
        }
        for (const xun::SolvedNode &grandchild : child.children) {
            if (grandchild.id.ends_with(".value") &&
                !grandchild.text_content.empty()) {
                return grandchild.text_content;
            }
        }
    }
    for (const xun::SolvedNode &child : node.children) {
        if (!child.text_content.empty()) {
            return child.text_content;
        }
        for (const xun::SolvedNode &grandchild : child.children) {
            if (!grandchild.text_content.empty()) {
                return grandchild.text_content;
            }
        }
    }
    return node.id;
}

} // namespace

AgencyRuntime::~AgencyRuntime() { stop(); }

bool AgencyRuntime::start(const std::string &socket, AgencyHooks hooks) {
    hooks_ = std::move(hooks);

    libliui_agency_grant grant{};
    grant.struct_size = sizeof(grant);
    grant.profiles = LIBLIUI_AGENCY_PROFILE_AGENT;
    grant.capabilities = LIBLIUI_AGENCY_CAPABILITY_OBSERVE |
                         LIBLIUI_AGENCY_CAPABILITY_ACT |
                         LIBLIUI_AGENCY_CAPABILITY_INPUT |
                         LIBLIUI_AGENCY_CAPABILITY_COMMAND |
                         LIBLIUI_AGENCY_CAPABILITY_TIME |
                         LIBLIUI_AGENCY_CAPABILITY_RENDER;

    libliui_agency_server_desc server{};
    server.struct_size = sizeof(server);
    server.socket_path = socket.c_str();
    server.grant = &grant;
    server.max_clients = 4;

    libliui_agency_host_desc host{};
    host.struct_size = sizeof(host);
    host.app_name = "yinpanqimen";
    host.app_version = "0.1";
    host.mode = LIBLIUI_AGENCY_MODE_LIVE;
    host.server = &server;
    host.atspi_application_name = "yinpanqimen";

    if (libliui_agency_host_create(&host, &host_) != LIBLIUI_RESULT_OK ||
        host_ == nullptr) {
        host_ = nullptr;
        return false;
    }
    world_ = libliui_agency_host_world(host_);
    if (world_ == nullptr) {
        stop();
        return false;
    }

    if (libliui_agency_world_set_action_handler(world_, &AgencyRuntime::on_action,
                                                this) != LIBLIUI_RESULT_OK ||
        libliui_agency_world_add_command_result_handler(
            world_, &AgencyRuntime::on_command, this,
            &command_token_) != LIBLIUI_RESULT_OK ||
        libliui_agency_world_set_input_handler(world_, &AgencyRuntime::on_input,
                                               this) != LIBLIUI_RESULT_OK) {
        stop();
        return false;
    }
    for (const CommandDef &command : kCommands) {
        libliui_agency_command_desc desc{};
        desc.struct_size = sizeof(desc);
        desc.name = command.name;
        desc.description = command.description;
        desc.arguments_json = command.arguments_json;
        desc.example_json = command.example_json;
        if (libliui_agency_world_add_command(world_, &desc) !=
            LIBLIUI_RESULT_OK) {
            stop();
            return false;
        }
    }

    if (!frame_snapshot_.attach(world_)) {
        stop();
        return false;
    }
    frame_snapshot_.set_refresh([this] {
        if (hooks_.request_frame) {
            hooks_.request_frame();
        }
    });
    return true;
}

void AgencyRuntime::stop() {
    frame_snapshot_.detach();
    if (host_ != nullptr) {
        libliui_agency_host_destroy(host_);
        host_ = nullptr;
    }
    world_ = nullptr;
    projected_.clear();
}

bool AgencyRuntime::atspi_available() const {
    return host_ != nullptr && libliui_agency_host_atspi_available(host_);
}

bool AgencyRuntime::world_paused() const {
    return world_ == nullptr || libliui_agency_world_is_paused(world_) != 0;
}

void AgencyRuntime::set_animating(bool animating) { animating_ = animating; }

double AgencyRuntime::world_seconds() const {
    if (world_ == nullptr) {
        return 0.0;
    }
    return libliui_agency_world_time(world_) / 1000.0;
}

void AgencyRuntime::tick() {
    if (host_ == nullptr) {
        return;
    }
    const double before = libliui_agency_world_time(world_);
    const int paused_before = libliui_agency_world_is_paused(world_);
    (void)libliui_agency_host_tick(host_);
    // time.control 推进了 World 时间（或切换了暂停）：还有动画在跑就要一帧让
    // 它跟上；暂停 / 恢复本身也要一帧刷新画面。
    const bool time_moved = libliui_agency_world_time(world_) != before;
    const bool paused_toggled =
        libliui_agency_world_is_paused(world_) != paused_before;
    if ((time_moved && animating_) || paused_toggled) {
        if (hooks_.request_frame) {
            hooks_.request_frame();
        }
    }
}

bool AgencyRuntime::take_want() { return frame_snapshot_.take_want(); }

void AgencyRuntime::mark_wanted() { frame_snapshot_.mark(); }

void AgencyRuntime::set_frame(const std::uint8_t *pixels, std::uint32_t width,
                              std::uint32_t height) {
    frame_snapshot_.set_frame(pixels, width, height);
}

void AgencyRuntime::set_node(const std::string &id, const char *parent,
                             const char *role, const std::string &name,
                             const std::string &description,
                             const std::string &value, const xun::Box &box,
                             std::uint32_t flags,
                             std::initializer_list<const char *> actions,
                             float origin_x, float origin_y) {
    // set_node 会复制字符串；这里只需要保证调用期间指针有效。
    strings_.push_back(id);
    strings_.push_back(name);
    strings_.push_back(description);
    strings_.push_back(value);

    std::vector<const char *> action_pointers(actions.begin(), actions.end());

    libliui_agency_node_desc desc{};
    desc.struct_size = sizeof(desc);
    desc.id = strings_[strings_.size() - 4].c_str();
    desc.parent = parent;
    desc.role = role;
    desc.name = strings_[strings_.size() - 3].c_str();
    desc.description = strings_[strings_.size() - 2].c_str();
    desc.value = strings_[strings_.size() - 1].c_str();
    desc.bounds[0] = box.x + origin_x;
    desc.bounds[1] = box.y + origin_y;
    desc.bounds[2] = box.width;
    desc.bounds[3] = box.height;
    desc.flags = flags;
    desc.actions = action_pointers.empty() ? nullptr : action_pointers.data();
    desc.action_count = static_cast<std::uint32_t>(action_pointers.size());
    (void)libliui_agency_world_set_node(world_, &desc);
}

void AgencyRuntime::sync(const xun::Plan &plan, const ViewState &view,
                         const qimen::ChartData &chart, const xun::Plan *popup,
                         float origin_x, float origin_y) {
    if (world_ == nullptr) {
        return;
    }
    strings_.clear();
    std::unordered_set<std::string> seen;

    set_node("yinpanqimen", nullptr, "window", "阴盘奇门", "阴盘奇门前端", "",
             plan.root.box, LIBLIUI_AGENCY_NODE_ACTIVE, {});
    seen.insert("yinpanqimen");

    summary_ = chart.solar_text + " " + chart.lunar_text + " " +
               chart.ju_label() + " 值符" + chart.zhi_fu + " 值使" +
               chart.zhi_shi;
    selected_palace_hint_ = view.selected_palace;
    set_node("chart.summary", "yinpanqimen", "label", "盘面摘要", "", summary_,
             xun::Box{}, 0, {});
    seen.insert("chart.summary");

    // 只给 AT-SPI 的静态信息：Agent 的 snapshot / 事件过滤 host-only 节点。
    // 顶部信息区本来就不参与交互，放这里既补无障碍语义，也不增加 Agent 噪声。
    const auto host_label = [&](const std::string &id,
                                const std::string &name,
                                const std::string &value,
                                const std::string &description) {
        const xun::SolvedNode *node = xun::find_node(plan.root, id);
        if (node == nullptr) {
            return;
        }
        const std::string accessible_name =
            value.empty() ? name : name + " " + value;
        set_node(id, "yinpanqimen", "label", accessible_name, description, value,
                 node->box, LIBLIUI_AGENCY_NODE_HOST_ONLY, {});
        seen.insert(id);
    };
    host_label("top.left.solar", "公历", chart.solar_text, "顶部信息");
    host_label("top.left.lunar", "农历", chart.lunar_text_full, "顶部信息");
    host_label("top.left.jieqi", "节气", chart.jie_qi_text, "顶部信息");
    host_label("top.left.ju", "局数", chart.ju_label(), "顶部信息");
    host_label("top.left.yuejiang", "月将", chart.moon_general, "顶部信息");
    host_label("top.right.xunshou", "旬首", chart.xun_shou, "顶部信息");
    host_label("top.right.zhifu", "值符", chart.zhi_fu, "顶部信息");
    host_label("top.right.zhishi", "值使", chart.zhi_shi, "顶部信息");
    host_label("top.right.maxing", "马星", chart.ma_xing, "顶部信息");
    host_label("top.right.kongwang", "空亡", chart.kong_wang, "顶部信息");
    const std::size_t pillar_count =
        std::min(chart.pillar_labels.size(), chart.pillars.size());
    for (std::size_t index = 0; index < pillar_count; ++index) {
        host_label("top.pillar." + std::to_string(index),
                   chart.pillar_labels[index], chart.pillars[index], "四柱");
    }

    const std::string current_pan =
        "nav.pan." + std::string(qimen::pan_type_save_mode(chart.pan_type));

    const auto walk = [&](const auto &self, const xun::SolvedNode &node) -> void {
        const std::string target = palette::interactive_id(node.id);
        if (!target.empty() && target == node.id) {
            std::string name =
                target.starts_with("nav.pan.")
                    ? palette::pan_name(qimen::pan_type_from_save_mode(
                          std::string_view(target).substr(8)))
                    : node_title(node);
            std::uint32_t flags =
                LIBLIUI_AGENCY_NODE_ACTIVE | LIBLIUI_AGENCY_NODE_FOCUSABLE;
            if (target == current_pan ||
                (target.starts_with("board.palace.") &&
                 palette::palace_of(target) == view.selected_palace) ||
                (target.starts_with("ctl.rot.") &&
                 std::atoi(target.substr(8).c_str()) == view.rotation)) {
                flags |= LIBLIUI_AGENCY_NODE_SELECTED;
            }
            if (target.starts_with("board.palace.")) {
                const int palace = palette::palace_of(target);
                const qimen::PalaceData &data = chart[palace];
                name = data.display_name();
                const auto append = [&name](const std::optional<std::string> &v) {
                    if (v && !v->empty()) {
                        name += " " + *v;
                    }
                };
                append(data.deity);
                append(data.star);
                append(data.gate);
            }
            std::string value;
            if (target.starts_with("ctl.tool.")) {
                const bool on = tool_is_on(target, view);
                if (on) {
                    flags |= LIBLIUI_AGENCY_NODE_SELECTED;
                }
                value = on ? "on" : "off";
            }
            // 中宫双击切换 Mini：在 description 里给读屏 / AT-SPI 提示。
            std::string description = node.id;
            if (target == "board.palace.5") {
                description += "；单击选中，双击切换 Mini";
            }
            set_node(target, "yinpanqimen", "button", name, description, value,
                     node.box, flags, {"invoke"});
            seen.insert(target);
        } else if (node.id == "side.scroll") {
            set_node(node.id, "yinpanqimen", "scroll_pane", "盘面信息",
                     "右栏滚动容器", "", node.box, LIBLIUI_AGENCY_NODE_ACTIVE,
                     {"scroll"});
            seen.insert(node.id);
        }
        for (const xun::SolvedNode &child : node.children) {
            self(self, child);
        }
    };
    walk(walk, plan.root);

    // 术语弹层是独立的 Scene：把遮罩、关闭按钮与卡片投影出来，Agent 才能用
    // act 关掉它，而不是注入坐标。
    if (popup != nullptr) {
        if (const xun::SolvedNode *card =
                xun::find_node(popup->root, "popup.card")) {
            set_node("popup.card", "yinpanqimen", "dialog",
                     popup->root.text_content.empty() ? "术语释义"
                                                       : popup->root.text_content,
                     "术语释义弹层", "", card->box,
                     LIBLIUI_AGENCY_NODE_ACTIVE, {});
            seen.insert("popup.card");
        }
        if (const xun::SolvedNode *close =
                xun::find_node(popup->root, "popup.card.close")) {
            set_node("popup.card.close", "popup.card", "button", "关闭",
                     "关闭术语释义", "", close->box,
                     LIBLIUI_AGENCY_NODE_ACTIVE |
                         LIBLIUI_AGENCY_NODE_FOCUSABLE,
                     {"invoke"});
            seen.insert("popup.card.close");
        }
        if (const xun::SolvedNode *scrim =
                xun::find_node(popup->root, "popup.scrim")) {
            set_node("popup.scrim", "popup.card", "button", "点击空白处关闭",
                     "术语释义遮罩", "", scrim->box,
                     LIBLIUI_AGENCY_NODE_ACTIVE |
                         LIBLIUI_AGENCY_NODE_FOCUSABLE,
                     {"invoke"});
            seen.insert("popup.scrim");
        }
    }

    for (const std::string &id : projected_) {
        if (seen.find(id) == seen.end()) {
            (void)libliui_agency_world_remove_node(world_, id.c_str());
        }
    }
    projected_ = std::move(seen);
}

libliui_result LIBLIUI_CALL AgencyRuntime::on_action(void *userdata,
                                                     const char *node,
                                                     const char *action,
                                                     const char *args_json) {
    auto *self = static_cast<AgencyRuntime *>(userdata);
    if (self == nullptr || node == nullptr || action == nullptr) {
        return LIBLIUI_RESULT_INVALID_ARGUMENT;
    }
    (void)args_json;
    const std::string id = node;
    const std::string verb = action;
    if (verb == "invoke") {
        if (!self->hooks_.invoke) {
            return LIBLIUI_RESULT_UNSUPPORTED;
        }
        self->hooks_.invoke(id);
        return LIBLIUI_RESULT_OK;
    }
    if (verb == "scroll") {
        if (!self->hooks_.intent) {
            return LIBLIUI_RESULT_UNSUPPORTED;
        }
        self->hooks_.intent(
            Intent{.kind = Intent::Kind::scroll, .target = id, .value = 120});
        return LIBLIUI_RESULT_OK;
    }
    return LIBLIUI_RESULT_UNSUPPORTED;
}

libliui_result LIBLIUI_CALL AgencyRuntime::on_command(void *userdata,
                                                      const char *name,
                                                      const char *args_json,
                                                      char **out_result_json) {
    auto *self = static_cast<AgencyRuntime *>(userdata);
    if (self == nullptr || name == nullptr || out_result_json == nullptr) {
        return LIBLIUI_RESULT_INVALID_ARGUMENT;
    }
    if (!self->hooks_.intent) {
        return LIBLIUI_RESULT_UNSUPPORTED;
    }
    nlohmann::json args = nlohmann::json::object();
    try {
        if (args_json != nullptr && *args_json != '\0') {
            args = nlohmann::json::parse(args_json);
        }
    } catch (const std::exception &) {
        return LIBLIUI_RESULT_INVALID_ARGUMENT;
    }

    const std::string command = name;
    nlohmann::json result{{"ok", true}, {"command", command}};
    try {
        if (command == "pan.switch") {
            self->hooks_.intent(Intent{.kind = Intent::Kind::switch_pan,
                                       .target = {},
                                       .value = args.at("pan").get<int>()});
        } else if (command == "time.shift") {
            const int hours = args.at("hours").get<int>();
            if (hours == 0) {
                self->hooks_.intent(Intent{.kind = Intent::Kind::step_field,
                                           .target = "ctl.time.now",
                                           .value = 0});
            } else {
                self->hooks_.intent(Intent{.kind = Intent::Kind::step_field,
                                           .target = "ctl.field.hour",
                                           .value = hours});
            }
        } else if (command == "time.set") {
            self->hooks_.intent(Intent{.kind = Intent::Kind::set_time,
                                       .target = args.at("time").get<std::string>(),
                                       .value = 0});
        } else if (command == "palace.select") {
            const int palace = args.at("palace").get<int>();
            if (palace == 0) {
                self->hooks_.intent(Intent{.kind = Intent::Kind::select_palace,
                                           .target = {},
                                           .value = self->selected_palace_hint_});
            } else {
                self->hooks_.intent(
                    Intent{.kind = Intent::Kind::select_palace,
                           .target = "board.palace." + std::to_string(palace),
                           .value = palace});
            }
        } else if (command == "term.show") {
            self->hooks_.intent(Intent{.kind = Intent::Kind::show_term,
                                       .target = args.at("key").get<std::string>(),
                                       .value = 0});
        } else if (command == "jinkou.select") {
            const int difen = args.at("difen").get<int>();
            self->hooks_.intent(
                Intent{.kind = Intent::Kind::set_jinkou,
                       .target = "ctl.jinkou." + std::to_string(difen),
                       .value = difen});
        } else if (command == "subchart.select") {
            const int index = args.at("index").get<int>();
            self->hooks_.intent(
                Intent{.kind = Intent::Kind::select_subchart,
                       .target = "ctl.sub." + std::to_string(index),
                       .value = index});
        } else if (command == "chart.summary") {
            result["summary"] = self->summary_;
        } else {
            return LIBLIUI_RESULT_UNSUPPORTED;
        }
    } catch (const std::exception &) {
        return LIBLIUI_RESULT_INVALID_ARGUMENT;
    }
    return append_json(out_result_json, result) ? LIBLIUI_RESULT_OK
                                                : LIBLIUI_RESULT_OUT_OF_MEMORY;
}

libliui_result LIBLIUI_CALL AgencyRuntime::on_input(void *userdata,
                                                    const char *event_json) {
    auto *self = static_cast<AgencyRuntime *>(userdata);
    if (self == nullptr || event_json == nullptr) {
        return LIBLIUI_RESULT_INVALID_ARGUMENT;
    }
    nlohmann::json event;
    try {
        event = nlohmann::json::parse(event_json);
    } catch (const std::exception &) {
        return LIBLIUI_RESULT_INVALID_ARGUMENT;
    }
    const std::string type = event.value("type", "");
    const std::string phase = event.value("phase", "");

    if (type == "pointer") {
        if (!self->hooks_.pointer) {
            return LIBLIUI_RESULT_UNSUPPORTED;
        }
        core::PointerEvent pointer;
        pointer.type = pointer_phase(phase);
        pointer.button = pointer_button(event.value("button", ""));
        pointer.x = event.value("x", 0.0f);
        pointer.y = event.value("y", 0.0f);
        pointer.scroll_x = event.value("scroll_x", 0.0f);
        pointer.scroll_y = event.value("scroll_y", 0.0f);
        pointer.wheel = event.value("wheel", false);
        pointer.mods = event.value("mods", 0u);
        pointer.click_count = event.value("click_count", 0u);
        pointer.double_click = event.value("double_click", false);
        pointer.cancelled = event.value("cancelled", false);
        self->hooks_.pointer(pointer);
        return LIBLIUI_RESULT_OK;
    }
    if (type == "key") {
        if (!self->hooks_.key) {
            return LIBLIUI_RESULT_UNSUPPORTED;
        }
        static std::string text_storage;
        text_storage = event.value("text", "");
        core::KeyEvent key;
        key.pressed = phase != "release";
        key.keysym = event.value("keysym", 0u);
        if (key.keysym == 0) {
            // 协议允许给 xkbcommon 的 keysym 名（大小写不敏感）。
            const std::string name = event.value("key", "");
            if (!name.empty()) {
                key.keysym = static_cast<std::uint32_t>(xkb_keysym_from_name(
                    name.c_str(), XKB_KEYSYM_CASE_INSENSITIVE));
            }
        }
        key.mods = event.value("mods", 0u);
        key.repeat = event.value("repeat", false);
        key.text = text_storage;
        self->hooks_.key(key);
        return LIBLIUI_RESULT_OK;
    }
    if (type == "text" || type == "ime") {
        if (!self->hooks_.text) {
            return LIBLIUI_RESULT_UNSUPPORTED;
        }
        static std::string commit_storage;
        static std::string preedit_storage;
        commit_storage = event.value("text", event.value("commit", ""));
        preedit_storage = event.value("preedit", "");
        core::TextInputEvent text;
        text.commit = commit_storage;
        text.preedit = preedit_storage;
        text.preedit_cursor = event.value("preedit_cursor", -1);
        text.delete_before = event.value("delete_before", 0u);
        text.delete_after = event.value("delete_after", 0u);
        self->hooks_.text(text);
        return LIBLIUI_RESULT_OK;
    }
    return LIBLIUI_RESULT_UNSUPPORTED;
}

} // namespace yinpanqimen
