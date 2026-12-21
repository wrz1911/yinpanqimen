#pragma once

#include <cstdint>

namespace yinpanqimen {

// Mini 模式的后端视图契约：只描述可见区域与持久化边界，不决定像素/字体/布局。
// 前端按此渲染；Scene 仍由前端用 ViewState 构造。
enum class MiniModeSection : std::uint8_t {
    toolbar,   // 顶部时间/操作栏
    top_info,  // 公历/四柱信息区
    board,     // 九宫盘面
    tools,     // 八神/九星/八门/显示开关工具列
    nav,       // 左栏盘型/参数
    side,      // 右栏信息与详情
};

struct MiniModeContract {
    // Mini 激活时各区域是否可见。
    bool show_toolbar = true;
    bool show_top_info = true;
    bool show_board = true;
    bool show_tools = true;
    bool show_nav = false;
    bool show_side = false;

    // 目标内容尺寸（逻辑像素）。900 是六个盘型在默认字体下、顶栏与信息区
    // 都完整显示（节气等不被省略）的最小宽度；进入 Mini 时窗口收紧到该尺寸。
    float width = 900.0f;
    float height = 680.0f;
    float min_width = 900.0f;
    float min_height = 680.0f;

    // 交互：双击中宫切换；右键菜单/命令接口也可以触发。
    bool double_click_center_toggles = true;
    // Mini 是窗口/会话状态，默认不写入 last.json；需要时由前端显式加入快照。
    bool persist_in_last_state = false;
};

// full=false 时返回完整模式布局（所有区域可见）。
[[nodiscard]] inline constexpr MiniModeContract mini_mode_contract(bool mini) {
    MiniModeContract contract;
    if (!mini) {
        contract.show_nav = true;
        contract.show_side = true;
    }
    return contract;
}

} // namespace yinpanqimen
