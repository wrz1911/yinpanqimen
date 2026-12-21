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
//   ctl.xinpan.<field>.<prev|next>                   心盘布盘草稿
//   ctl.xinpan.<apply|fill|clear>                    心盘布盘动作
//   popup.scrim / popup.card.close                   术语弹层遮罩与关闭
//   side.*                                           右栏
libliui::xun::Scene build_scene(const ViewState &view,
                                const qimen::ChartData &chart);

// 术语释义弹层：独立的 Scene（root 就是浮层），由宿主单独 solve 并叠加绘制。
// 巽为风没有"不参与布局"的节点，浮层放进主 Scene 会分走主布局的高度。
libliui::xun::Scene build_term_scene(const ViewState &view);
} // namespace yinpanqimen
