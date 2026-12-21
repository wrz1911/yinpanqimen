#pragma once

#include <algorithm>
#include <cmath>

// 动画曲线。思路参考 ~/Src/lyren 的 src/ui/motion.hpp（MIT）：CSS cubic-bezier
// 计时曲线 + 以"到达 99% 的秒数"为 response 的弹簧。这里按本项目需要重新实现，
// 只保留用到的部分。

namespace yinpanqimen::motion {

// CSS 风格的 cubic-bezier 计时曲线，经过 (0,0)、(x1,y1)、(x2,y2)、(1,1)。
struct Bezier {
    float x1 = 0.0f;
    float y1 = 0.0f;
    float x2 = 1.0f;
    float y2 = 1.0f;

    // 时间分数 t ∈ [0,1] → 缓动后的值。
    float operator()(float t) const {
        if (!(t > 0.0f)) {
            return 0.0f;
        }
        if (!(t < 1.0f)) {
            return 1.0f;
        }
        // 两个坐标的三次多项式：((a t + b) t + c) t。
        const float cx = 3.0f * x1;
        const float bx = 3.0f * (x2 - x1) - cx;
        const float ax = 1.0f - cx - bx;
        const float cy = 3.0f * y1;
        const float by = 3.0f * (y2 - y1) - cy;
        const float ay = 1.0f - cy - by;
        const auto sample_x = [&](float u) {
            return ((ax * u + bx) * u + cx) * u;
        };
        // 先用牛顿法；斜率太平时退回二分。
        float u = t;
        for (int i = 0; i < 8; ++i) {
            const float error = sample_x(u) - t;
            if (std::abs(error) < 1e-5f) {
                return ((ay * u + by) * u + cy) * u;
            }
            const float slope = (3.0f * ax * u + 2.0f * bx) * u + cx;
            if (std::abs(slope) < 1e-6f) {
                break;
            }
            u -= error / slope;
        }
        float lo = 0.0f;
        float hi = 1.0f;
        u = t;
        for (int i = 0; i < 32; ++i) {
            const float value = sample_x(u);
            if (std::abs(value - t) < 1e-5f) {
                break;
            }
            (value < t ? lo : hi) = u;
            u = (lo + hi) * 0.5f;
        }
        return ((ay * u + by) * u + cy) * u;
    }
};

namespace ease {
// hover、开关、滑动指示器
inline constexpr Bezier standard{0.2f, 0.0f, 0.0f, 1.0f};
// 进场：页面、弹层、面板
inline constexpr Bezier emphasized{0.05f, 0.7f, 0.1f, 1.0f};
// 离场
inline constexpr Bezier exit{0.3f, 0.0f, 0.8f, 0.15f};
} // namespace ease

// 弹簧：response 是"到达目标的 99%"所需的秒数；bounce ∈ [0,1) 时略微过冲再回稳，
// 0 为临界阻尼。
struct Spring {
    double value = 0.0;
    double velocity = 0.0;

    void advance(double target, double dt, double response,
                 double bounce = 0.0) {
        if (!std::isfinite(target) || !std::isfinite(response) ||
            !std::isfinite(bounce) || std::isnan(dt)) {
            return;
        }
        if (response <= 0.0) {
            value = target;
            velocity = 0.0;
            return;
        }
        if (dt <= 0.0 || (value == target && velocity == 0.0)) {
            return;
        }
        const double omega = 6.64 / response;
        const double offset = value - target;
        if (bounce <= 1e-6) {
            // 临界阻尼的解析解。
            const double carry = velocity + omega * offset;
            const double decay = std::exp(-omega * dt);
            value = target + (offset + carry * dt) * decay;
            velocity = (velocity - omega * carry * dt) * decay;
            return;
        }
        // 欠阻尼：同样的衰减率，按阻尼频率振荡。
        const double zeta = 1.0 - std::min(bounce, 0.999);
        const double natural = omega / zeta;
        const double rate = zeta * natural;
        const double frequency = natural * std::sqrt(1.0 - zeta * zeta);
        const double b = (velocity + rate * offset) / frequency;
        const double decay = std::exp(-rate * dt);
        const double c = std::cos(frequency * dt);
        const double s = std::sin(frequency * dt);
        value = target + decay * (offset * c + b * s);
        velocity = decay * ((b * frequency - rate * offset) * c -
                            (offset * frequency + rate * b) * s);
    }

    [[nodiscard]] bool settled(double target, double epsilon = 0.002) const {
        return std::abs(target - value) < epsilon && std::abs(velocity) < epsilon;
    }
};

// 节奏（秒）。参考 lyren 的 pace：即时反馈 / hover / 淡入淡出 / 位移 / 进场。
namespace pace {
inline constexpr double snap = 0.085;
inline constexpr double quick = 0.120;
inline constexpr double steady = 0.175;
inline constexpr double glide = 0.250;
inline constexpr double arrive = 0.340;
} // namespace pace

} // namespace yinpanqimen::motion
