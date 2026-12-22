#pragma once

#include <functional>
#include <string>

namespace yinpanqimen {

// 前端 → 后端的意图。
//
// 前端只把输入翻译成意图，不实现任何业务：切换盘型、选宫、点功能按钮、
// 滚动右栏、改时间与参数、查术语、布盘都只是一条意图。后端（或演示用的
// mock 控制器）决定怎么响应。
struct Intent {
    enum class Kind {
        switch_pan,     // 切换盘型；value = qimen::PanType 的数值
        select_palace,  // 选中 / 取消选中宫位；value = 宫号 1–9
        activate,       // 触发一个功能节点（存盘、导出……）；target = 节点 id
        scroll,         // 右栏滚动；value = 逻辑像素增量
        step_field,     // 时间字段步进；target = "ctl.field.<year|month|day|hour|minute>"，
                        // value = ±1；target = "ctl.time.now" 且 value = 0 表示"此刻"
        set_ju,         // 自选局；value = 0 自动，1–9 阴遁 9..1 局，10–18 阳遁 1..9 局
        cycle_param,    // 盘型专属参数；target = "ctl.<param>"；value = ±1 方向
        show_term,      // 术语释义；target = "shen:符" / "xing:任" / "men:杜" /
                        // "gan:己" / "gong:4" / "stage:旺衰"
        dismiss_term,   // 关闭术语弹层
        edit_xinpan,    // 心盘草稿字段选值（Qt 式按钮行）；target = "ctl.xinpan.<field>"；value = 选项下标（0 起）
        apply_xinpan,   // 心盘草稿落地；target = "ctl.xinpan.<apply|fill|clear>"
        set_jinkou,     // 金口诀选课；target = "ctl.jinkou.<0..11>"；value = 地分索引
        select_subchart, // 山向副盘；target = "ctl.sub.<0..12>"；value = 副盘索引
        set_time,       // 直接设置排盘时间；target = "YYYY-MM-DD HH:MM"
        toggle_display, // 工具列开关；target = "ctl.tool.<name>"
        set_rotation,   // 移星换斗；value = 1..7（再点同一个 = 还原）
        cycle_cr,       // 穿壬起课参数；target = "ctl.cr.<name>"
        edit_name,      // 命理姓名；target = "open" / "commit" / "cancel"
        window_control  // 标题栏按钮；target = "win.min" / "win.max" / "win.close"
    };

    Kind kind = Kind::activate;
    std::string target; // 命中的节点 id（稳定 id，见 scene.hpp）
    int value = 0;
};

using IntentSink = std::function<void(const Intent &)>;

} // namespace yinpanqimen
