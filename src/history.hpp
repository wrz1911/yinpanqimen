#pragma once

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <qimen/engine/chart_data_factory.h>
#include <qimen/engine/xinpan.h>

namespace yinpanqimen {

// 一条本地历史记录的摘要。id 是文件名 stem，只允许 [A-Za-z0-9._-]。
struct HistoryEntry {
    std::string id;
    std::string title;
    std::string saved_at;
    std::string updated_at;
    std::string note;
    bool favorite = false;
    qimen::PanType pan_type = qimen::PanType::Shi;
};

// 保存/修改历史条目的可编辑元数据。
struct HistoryMeta {
    std::string title;
    std::string note;
    bool favorite = false;
};

// 心盘写回操作：单宫编辑或推算全盘，按顺序重放。
struct XinPanOperation {
    bool fill = false;
    int palace = 0;
    qimen::XinPanCell cell;
    qimen::XinPanFillResult fill_result;
};

struct XinPanOverlay {
    std::string request_key;
    std::vector<XinPanOperation> operations;
};

// 存盘快照：请求、显示状态与主题的纯值。主题保存完整 theme_to_text，
// 恢复时不依赖原主题文件路径。
struct ViewSnapshot {
    int version = 1;
    qimen::ChartDataOptions request;
    int jinkou_difen = -1;
    int rotation = 0;
    int ring_mode = 0;
    bool show_life_stage = false;
    bool show_earth_deity = false;
    bool show_human_deity = false;
    // 旧快照（无此字段）按 Qt 默认把人 / 地八神归零；新存盘置 true 后保留用户开关。
    bool deity_defaults_v2 = false;
    int selected_palace = 0;
    float side_scroll = 0.0f;
    std::string theme_name = "light";
    bool dark = false;
    std::string theme_text;
    std::string font_latin;
    std::string font_cjk;
    std::string font_numeric;
    std::string font_lyrics;
    std::string font_alt;
    std::string export_dir;
    std::string history_url;
    std::optional<XinPanOverlay> xinpan;
    std::string title;
    std::string saved_at;
    std::string updated_at;
    std::string note;
    bool favorite = false;
};

// 历史列表查询：标题搜索 + 分页；limit = 0 表示一页拿全。
struct HistoryListQuery {
    std::string query;
    int limit = 0;
    int offset = 0;
    std::optional<qimen::PanType> pan_type;
    std::string from;  // 含首日，YYYY-MM-DD；空表示不限
    std::string to;    // 含末日，YYYY-MM-DD；空表示不限
    std::string since;  // 增量游标：updated_at > since；空表示不限
};

struct HistoryListPage {
    std::vector<HistoryEntry> entries;
    int total = 0;
    std::vector<std::string> removed; // 服务端 since 增量中的删除 id
};

// 历史弹层每页条数（前端与存储实现共用）。
inline constexpr int kHistoryPageSize = 8;

// 历史存储接口：本地文件、服务端或测试实现都可以替换。
class HistorySource {
public:
    virtual ~HistorySource() = default;
    // 带搜索 / 分页的列表；默认按 list() 过滤标题/盘型并切片（本地 JSON 直接用）。
    virtual std::expected<HistoryListPage, std::string> list_page(
        const HistoryListQuery &query) const;
    virtual std::expected<HistoryEntry, std::string> save(
        const ViewSnapshot &snapshot) const = 0;
    virtual std::expected<std::vector<HistoryEntry>, std::string> list()
        const = 0;
    virtual std::expected<ViewSnapshot, std::string> load(
        std::string_view id) const = 0;
    virtual std::expected<void, std::string> remove(
        std::string_view id) const = 0;

    // 修改标题 / 备注 / 收藏；保留 id 与 saved_at。
    virtual std::expected<void, std::string> update_meta(
        std::string_view id, const HistoryMeta &meta) const;
    // 清空全部，或只清空某一盘型。
    virtual std::expected<void, std::string> clear(
        std::optional<qimen::PanType> pan_type = std::nullopt) const;
    // 历史 JSON（完整快照）导出 / 导入。
    virtual std::expected<std::string, std::string> export_json() const;
    virtual std::expected<int, std::string> import_json(
        std::string_view text) const;
    // 同签名替换 + 保留元数据 + 最多 50 条；给前端“保存”按钮用。
    virtual std::expected<HistoryEntry, std::string> save_unique(
        const ViewSnapshot &snapshot) const;
    virtual std::expected<void, std::string> trim(std::size_t keep) const;
};

// 本地历史目录：一个快照一个 JSON 文件，保存/读取/删除都只处理快照目录。
class HistoryStore final : public HistorySource {
public:
    explicit HistoryStore(std::filesystem::path root);

    std::expected<HistoryEntry, std::string> save(
        const ViewSnapshot &snapshot) const override;
    std::expected<std::vector<HistoryEntry>, std::string> list()
        const override;
    std::expected<ViewSnapshot, std::string> load(
        std::string_view id) const override;
    std::expected<void, std::string> remove(
        std::string_view id) const override;
    std::expected<void, std::string> update_meta(
        std::string_view id, const HistoryMeta &meta) const override;

    [[nodiscard]] const std::filesystem::path &root() const noexcept {
        return root_;
    }

private:
    std::filesystem::path root_;
};

// 快照签名：请求（含地分）+ 心盘 overlay；用于历史去重。
std::string history_signature(const ViewSnapshot &snapshot);
// 当前盘归档（.qimen 文本）；与历史快照 JSON 兼容。
std::string archive_json(const ViewSnapshot &snapshot);
std::expected<ViewSnapshot, std::string> parse_archive(
    std::string_view text);

// XDG_STATE_HOME / HOME/.local/state 下的 yinpanqimen 状态目录。
std::filesystem::path default_state_dir();

// 公开的快照 JSON 编解码，供 HTTP HistorySource 与测试复用。
std::string snapshot_to_json(const ViewSnapshot &snapshot);
std::expected<ViewSnapshot, std::string> snapshot_from_json_text(
    std::string_view text);

// 最近一次状态：独立于历史目录的单文件快照（默认 <state-dir>/last.json）。
std::expected<void, std::string> save_snapshot_file(
    const std::filesystem::path &path, const ViewSnapshot &snapshot);
std::expected<ViewSnapshot, std::string> load_snapshot_file(
    const std::filesystem::path &path);

} // namespace yinpanqimen
