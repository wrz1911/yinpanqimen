#pragma once

#include <expected>
#include <map>
#include <optional>
#include <sstream>
#include <string>

#include <utility>

#include <qimen/analysis/mingli_panel.h>
#include <qimen/analysis/mingli_table.h>
#include <qimen/analysis/mingli_view.h>
#include <qimen/engine/chart_data_factory.h>
#include <qimen/engine/xinpan.h>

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

// 请求指纹：宿主缓存/写回心盘使用，包含所有影响 ChartData 的选项。
inline std::string chart_request_key(const qimen::ChartDataOptions &options,
                                     int jinkou_difen) {
    std::ostringstream out;
    const auto optional_text = [&out](std::string_view label,
                                      const std::optional<std::string> &value) {
        out << '|' << label << '=';
        if (value) {
            out << 's' << value->size() << ':' << *value;
        } else {
            out << 'n';
        }
    };
    const auto time = [&out](std::string_view label,
                             const std::optional<qimen::CivilTime> &value) {
        out << '|' << label << '=';
        if (!value) {
            out << 'n';
            return;
        }
        out << value->year << ',' << value->month << ',' << value->day << ','
            << value->hour << ',' << value->minute << ',' << value->second;
    };
    out << "pan=" << static_cast<int>(options.pan_type)
        << "|time=" << options.time.year << ',' << options.time.month << ','
        << options.time.day << ',' << options.time.hour << ','
        << options.time.minute << ',' << options.time.second
        << "|jinkou=" << jinkou_difen
        << "|custom=" << options.custom_ju
        << "|degree=" << options.degree
        << "|shanxiang=" << options.shanxiang_variant << ','
        << options.shanxiang_year
        << "|jiangkou=" << options.jinkou_jiang_mode
        << "|now=" << options.now_year;
    optional_text("yinyang", options.custom_ju_yinyang);
    optional_text("name", options.name);
    optional_text("yongshen", options.yong_shen);
    optional_text("nianming", options.nian_ming);
    time("mingli", options.mingli_time);
    out << "|gender=" << options.gender.size() << ':' << options.gender
        << "|guiren=" << options.gui_ren.size() << ':' << options.gui_ren
        << "|shike=" << options.shi_ke.size() << ':' << options.shi_ke
        << "|ziju=" << options.zi_ju.size() << ':' << options.zi_ju;
    return out.str();
}

// 心盘写回缓存：某个请求被手动应用/推算后，切到别的请求再回来时返回
// 修改过的盘；forget() 恢复后端新盘。命理写回走 ViewState::request + last.json。
class ChartSession final : public ChartSource {
public:
    explicit ChartSession(ChartSource &base) : base_(base) {}

    std::expected<qimen::ChartData, std::string>
    fetch(const qimen::ChartDataOptions &options,
          int jinkou_difen = -1) override {
        const std::string key = chart_request_key(options, jinkou_difen);
        if (const auto found = modified_.find(key); found != modified_.end()) {
            return found->second;
        }
        return base_.fetch(options, jinkou_difen);
    }

    void remember(const qimen::ChartDataOptions &options, int jinkou_difen,
                  const qimen::ChartData &chart) {
        modified_[chart_request_key(options, jinkou_difen)] = chart;
    }

    void forget(const qimen::ChartDataOptions &options, int jinkou_difen) {
        modified_.erase(chart_request_key(options, jinkou_difen));
    }

    std::size_t modified_count() const noexcept { return modified_.size(); }

private:
    ChartSource &base_;
    std::map<std::string, qimen::ChartData> modified_;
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
        // Qt 口径：时盘直接起金口诀；心盘只借它的 jin_kou，九宫仍保留心盘背景。
        // 刻盘不再附带金口诀（旧的时盘 + 刻盘口径见 QT-PARITY-AUDIT 第 3 项）。
        const bool shi = options.pan_type == qimen::PanType::Shi;
        const bool xin = options.pan_type == qimen::PanType::Xin;
        if ((shi || xin) && !chart->jin_kou) {
            const std::optional<int> difen =
                jinkou_difen >= 0 ? std::optional<int>(jinkou_difen)
                                  : std::nullopt;
            if (auto with_panel = qimen::create_jinkou_panel(
                    options, options.jinkou_jiang_mode, difen)) {
                if (shi) {
                    return with_panel;
                }
                chart->jin_kou = with_panel->jin_kou;
            }
        }
        return chart;
    }
};

// 心盘推算接口：坤 2 取局和“以此宫推算全盘”由后端给结果，前端只画选择器。
class XinPanSource {
public:
    virtual ~XinPanSource() = default;
    virtual std::pair<std::string, std::string> kun2_options(bool is_yin) = 0;
    virtual qimen::XinPanFillResult fill(
        const qimen::XinPanFillInput &input) = 0;
};

class QimenXinPanSource final : public XinPanSource {
public:
    std::pair<std::string, std::string> kun2_options(bool is_yin) override {
        return qimen::xinpan_kun2_options(is_yin);
    }
    qimen::XinPanFillResult fill(
        const qimen::XinPanFillInput &input) override {
        return qimen::compute_xinpan_fill(input);
    }
};

// 命理下钻查询：只传选择值，不依赖系统时钟；current_year 由应用显式给。
struct MingLiQuery {
    int dayun = -1;
    int year = 0;
    int month = 0;
    int day = 0;
    int day_index = -1;
    int hour = -1;
    int current_year = 0;
};

// 命理大运/流年/流月/流日/流时视图的后端接口。libqimen 已有纯领域实现；
// 宿主只负责把选择值传进去，前端不直接 include analysis 头。
class MingLiSource {
public:
    virtual ~MingLiSource() = default;
    virtual std::expected<qimen::analysis::MingLiViewData, std::string>
    view(const qimen::ChartData &chart, const MingLiQuery &query) = 0;
    virtual std::expected<qimen::analysis::MingLiTable, std::string>
    table(const qimen::ChartData &chart, const MingLiQuery &query) = 0;
    virtual std::expected<qimen::analysis::MingLiPanel, std::string>
    panel(const qimen::ChartData &chart, const MingLiQuery &query) = 0;
};

class QimenMingLiSource final : public MingLiSource {
public:
    std::expected<qimen::analysis::MingLiViewData, std::string>
    view(const qimen::ChartData &chart, const MingLiQuery &query) override {
        return qimen::analysis::build_mingli_view(chart, selection(query),
                                                  query.current_year);
    }
    std::expected<qimen::analysis::MingLiTable, std::string>
    table(const qimen::ChartData &chart, const MingLiQuery &query) override {
        return qimen::analysis::build_mingli_table(chart, selection(query),
                                                   query.current_year);
    }
    std::expected<qimen::analysis::MingLiPanel, std::string>
    panel(const qimen::ChartData &chart, const MingLiQuery &query) override {
        return qimen::analysis::build_mingli_panel(chart, selection(query),
                                                   query.current_year);
    }

private:
    static qimen::analysis::MingLiSelection selection(
        const MingLiQuery &query) {
        return qimen::analysis::MingLiSelection{
            .dayun = query.dayun,
            .year = query.year,
            .month = query.month,
            .day = query.day,
            .day_index = query.day_index,
            .hour = query.hour};
    }
};

} // namespace yinpanqimen
