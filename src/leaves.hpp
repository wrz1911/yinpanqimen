#pragma once

#include "libliui/ui/theme.hpp"
#include "libliui/xun.hpp"

#include <qimen/model/chart_data.h>

#include "view.hpp"

namespace yinpanqimen {

// custom leaf：巽为风把 box 与解析后的样式算好，质感用公开 Canvas 原语自己画。
//
//   ypq.hairline       1 物理像素分隔线（横竖由 box 决定）
//   ypq.card           卡片：阴影 + 圆角填充 + 描边（颜色/圆角取自节点 Style）
//   ypq.nav.indicator  左栏选中指示条
//   ypq.ring           空亡圈等圆环标记
//   ypq.swatch         小色块（颜色取自节点 Style 的 fill）
//   ypq.scrim          弹层遮罩
//   ypq.mini_board     山向副盘缩略图（节点 id 末尾是副盘索引）
//   ypq.mini_chart     移星换斗缩略图（节点 id 末尾是 rotation）
//   ypq.nav.bg         左栏项背景：阴影 + 底色，强度跟随选中 / 悬停弹簧
//   ypq.fx             通用反馈层：按节点 Style 画填充 / 描边，透明度取 style.opacity
//   ypq.board.fade     盘面淡入遮罩（按节点 opacity）
//   ypq.board.marks    盘外标记：四边暗干 + 四角驿马（按盘面几何自己定位）
//   ypq.palace.stage   宫内长生注音：按节点 box 上方绘制，不参与宫格排版
//   ypq.board.frame    九宫格最外圈框线（按内层格面绘制，不包住暗干带）
//
// theme、chart 与 view 的引用必须在 resources 存活期间保持有效。
void register_leaves(libliui::xun::DrawResources &resources,
                     const libliui::ui::Theme &theme,
                     const qimen::ChartData &chart, const ViewState &view);

} // namespace yinpanqimen
