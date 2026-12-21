#pragma once

#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "history.hpp"

namespace yinpanqimen {

// HistorySource 的 HTTP 实现：服务端是权威存储，动作即时写穿。
// 协议：GET/POST /v1/history，GET/DELETE /v1/history/<id>。
class HttpHistorySource final : public HistorySource {
public:
    explicit HttpHistorySource(std::string base_url,
                               std::string token = std::string{},
                               std::filesystem::path outbox_path = {});
    ~HttpHistorySource() override;

    std::expected<HistoryEntry, std::string> save(
        const ViewSnapshot &snapshot) const override;
    std::expected<std::vector<HistoryEntry>, std::string> list()
        const override;
    std::expected<HistoryListPage, std::string> list_page(
        const HistoryListQuery &query) const override;
    std::expected<ViewSnapshot, std::string> load(
        std::string_view id) const override;
    std::expected<void, std::string> remove(
        std::string_view id) const override;
    std::expected<void, std::string> update_meta(
        std::string_view id, const HistoryMeta &meta) const override;
    std::expected<HistoryEntry, std::string> save_unique(
        const ViewSnapshot &snapshot) const override;
    std::expected<void, std::string> clear(
        std::optional<qimen::PanType> pan_type = std::nullopt) const override;

private:
    void flush_outbox() const;
    void enqueue_outbox(std::string operation_json) const;
    std::expected<void, std::string> replay_operation(
        std::string_view operation_json) const;
    HistoryListPage cached_page(const HistoryListQuery &query) const;
    void remember_entries(const std::vector<HistoryEntry> &entries) const;
    void remember_snapshot(std::string_view id,
                           const ViewSnapshot &snapshot) const;

    std::string base_url_;
    std::string token_;
    std::filesystem::path outbox_path_;
    mutable std::recursive_mutex operation_mutex_;
    mutable std::mutex outbox_mutex_;
    mutable bool flushing_ = false;
    mutable bool replaying_ = false;
    std::jthread retry_thread_;
    mutable std::vector<HistoryEntry> cache_entries_;
    mutable std::unordered_map<std::string, ViewSnapshot> cache_snapshots_;
    mutable bool cache_loaded_ = false;
};

} // namespace yinpanqimen
