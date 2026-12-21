#pragma once

#include "libliui/ui/motion.hpp"

// 动画曲线与弹簧现在是 libliui 的公开原语（B-715）；这里保留
// yinpanqimen::motion 命名空间与本项目的节奏常量，宿主帧泵不变。
namespace yinpanqimen::motion {

using libliui::ui::Bezier;
using libliui::ui::Spring;
using libliui::ui::AnimatedValue;
namespace ease = libliui::ui::ease;

// 节奏（秒）：即时反馈 / hover / 淡入淡出 / 位移 / 进场。
namespace pace {
inline constexpr double snap = 0.085;
inline constexpr double quick = 0.120;
inline constexpr double steady = 0.175;
inline constexpr double glide = 0.250;
inline constexpr double arrive = 0.340;
} // namespace pace

} // namespace yinpanqimen::motion
