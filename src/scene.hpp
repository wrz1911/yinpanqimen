#pragma once

#include "libliui/xun.hpp"

#include <qimen/model/chart_data.h>

#include "view.hpp"

namespace yinpanqimen {

// 纯函数：视图状态 + 盘面数据 → 巽为风 Scene。
//
// 只写作者值（id、kind、role、约束、显式状态/样式、内容），不写任何坐标或
// 计算结果；box、行盒、裁剪都由 Engine::solve 得出。
//
// 节点 id 是稳定的，命中测试与后端意图都按 id 对齐：
//   nav.pan.<shi|ke|xin|shanxiang|chuanren|mingli>   左栏盘型
//   board.palace.<1..9>                              九宫
//   ctl.<group>.<name>                               顶部控件（时间 / 自选局 / 盘型参数）
//   ctl.xinpan.<field>.<option-index>                心盘布盘草稿（Qt 式按钮选值）
//   ctl.xinpan.<apply|fill|clear>                    心盘布盘动作
//   popup.scrim / popup.card.close                   术语弹层遮罩与关闭
//   side.*                                           右栏
libliui::xun::Scene build_scene(const ViewState &view,
                                const qimen::ChartData &chart);

// 术语释义弹层：返回弹层根节点；build_scene 会把它作为 layout_exempt 子节点
// 追加到主 Scene，交给同一个 Plan 求解、绘制与命中。
libliui::xun::Scene build_term_scene(const ViewState &view);
libliui::xun::Scene build_history_scene(const ViewState &view);
libliui::xun::Scene build_settings_scene(const ViewState &view);

// 为 Scene 中引用了动画通道但没有现值的节点补 0/字面量值。
// 只在调用方决定不重建时用于补齐；已存在的通道不会覆盖。
void seed_scene_channels(libliui::xun::Scene &scene);
} // namespace yinpanqimen
