#pragma once

#include <cstdint>
#include <deque>
#include <functional>
#include <span>
#include <string>
#include <unordered_set>
#include <vector>

#include "libliui/agency/agency.h"
#include "libliui/agency_host/host.h"
#include "libliui/core/input.hpp"
#include "libliui/xun.hpp"

#include <qimen/model/chart_data.h>

#include "agency_frame_snapshot.hpp"
#include "intent.hpp"
#include "view.hpp"

namespace yinpanqimen {

// 宿主交给 Agency 的钩子。LAP 的 action / command / input 都经它们回到同一套
// 应用状态机，没有 Agent 专用旁路。
struct AgencyHooks {
    std::function<void(const Intent &)> intent; // 语义动作与命令 → 意图
    std::function<void(const std::string &)> invoke; // 对可交互节点执行一次"点击"
    std::function<void(const libliui::core::PointerEvent &)> pointer;
    std::function<void(const libliui::core::KeyEvent &)> key;
    std::function<void(const libliui::core::TextInputEvent &)> text;
    std::function<void()> request_frame; // render.snapshot 需要一帧时
};

// LAP 接入：World 节点投影、action / command / input handler 与 render.snapshot。
//
// 节点 id 就是 Scene 里的稳定 id（nav.pan.* / board.palace.* / ctl.* / …），
// bounds 取自巽为风 Plan 的 box；动作只有 invoke（与点击走同一条分发）。
class AgencyRuntime {
public:
    AgencyRuntime() = default;
    ~AgencyRuntime();

    AgencyRuntime(const AgencyRuntime &) = delete;
    AgencyRuntime &operator=(const AgencyRuntime &) = delete;

    bool start(const std::string &socket, AgencyHooks hooks);
    void stop();

    [[nodiscard]] bool active() const { return host_ != nullptr; }

    // 把当前 Plan / 视图状态投影成 World 节点；消失的节点会被移除。
    void sync(const libliui::xun::Plan &plan, const ViewState &view,
              const qimen::ChartData &chart,
              const libliui::xun::Plan *popup = nullptr,
              float origin_x = 0.0f, float origin_y = 0.0f);

    // UI 线程 tick：推进 World 时间、轮询 server。
    void tick();

    // World 时间（秒）：LAP time.control 的 pause / step / rate 驱动它；未启动时
    // 返回 0。应用把它当动画时钟，暂停时过渡也会停。
    [[nodiscard]] double world_seconds() const;

    // AT-SPI 投影是否真的起来了（没有可访问性总线时为 false，不影响其它功能）。
    [[nodiscard]] bool atspi_available() const;

    // World 时钟是否暂停 / 当前帧是否还有动画在跑。暂停时由宿主自己按需要帧
    // （time.control 的 step 推进 World 时间后由 tick 要一帧），避免空转。
    [[nodiscard]] bool world_paused() const;
    void set_animating(bool animating);

    // render.snapshot：宿主在 frame 回调里问是否需要一帧，捕获后交回来。
    [[nodiscard]] bool take_want();
    void mark_wanted();
    void set_frame(const std::uint8_t *pixels, std::uint32_t width,
                   std::uint32_t height);

private:
    static libliui_result LIBLIUI_CALL on_action(void *userdata,
                                                 const char *node,
                                                 const char *action,
                                                 const char *args_json);
    static libliui_result LIBLIUI_CALL on_command(void *userdata,
                                                  const char *name,
                                                  const char *args_json,
                                                  char **out_result_json);
    static libliui_result LIBLIUI_CALL on_input(void *userdata,
                                                const char *event_json);

    void set_node(const std::string &id, const char *parent, const char *role,
                  const std::string &name, const std::string &description,
                  const std::string &value, const libliui::xun::Box &box,
                  std::uint32_t flags, std::initializer_list<const char *> actions,
                  float origin_x = 0.0f, float origin_y = 0.0f);

    libliui_agency_host *host_ = nullptr;
    libliui_agency_world *world_ = nullptr;
    AgencyHooks hooks_;
    libliui_example::AgencyFrameSnapshot frame_snapshot_;

    std::deque<std::string> strings_; // set_node 期间保持 c_str 稳定
    std::unordered_set<std::string> projected_;
    bool animating_ = false;
    std::uint64_t command_token_ = 0;
    std::string summary_;            // chart.summary 命令的返回
    int selected_palace_hint_ = 0;   // palace.select 0 = 取消当前选中
};

} // namespace yinpanqimen
