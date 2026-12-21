#pragma once

#include <expected>
#include <string>

#include <qimen/engine/chart_data_factory.h>

namespace yinpanqimen {

// 后端接口。
//
// 前端只通过它取盘面数据，自己不写任何排盘或规则。默认实现直接包 libqimen
// 的统一入口 create_chart_data（六种盘型都走它）；后端接手时换成任何能产出
// qimen::ChartData 的实现即可，前端的 Scene 不需要改。
class ChartSource {
public:
    virtual ~ChartSource() = default;

    virtual std::expected<qimen::ChartData, std::string>
    fetch(const qimen::ChartDataOptions &options, int jinkou_difen = -1) = 0;
};

class QimenChartSource final : public ChartSource {
public:
    std::expected<qimen::ChartData, std::string>
    fetch(const qimen::ChartDataOptions &options,
          int jinkou_difen = -1) override {
        auto chart = qimen::create_chart_data(options);
        if (!chart) {
            return chart;
        }
        // 时盘 / 刻盘顺带起一课金口诀（后端接口 create_jinkou_panel 会把它挂到
        // ChartData::jin_kou）。起课失败不影响主盘。
        const bool wants_jinkou = options.pan_type == qimen::PanType::Shi ||
                                  options.pan_type == qimen::PanType::Ke;
        if (wants_jinkou && !chart->jin_kou) {
            const std::optional<int> difen =
                jinkou_difen >= 0 ? std::optional<int>(jinkou_difen)
                                  : std::nullopt;
            if (auto with_panel = qimen::create_jinkou_panel(
                    options, options.jinkou_jiang_mode, difen)) {
                return with_panel;
            }
        }
        return chart;
    }
};

} // namespace yinpanqimen
