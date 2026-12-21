#pragma once

#include <string>

#include "history.hpp"

namespace yinpanqimen {

// HistorySource 的 HTTP 实现：服务端是权威存储，动作即时写穿。
// 协议：GET/POST /v1/history，GET/DELETE /v1/history/<id>。
class HttpHistorySource final : public HistorySource {
public:
    explicit HttpHistorySource(std::string base_url,
                               std::string token = std::string{});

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

private:
    std::string base_url_;
    std::string token_;
};

} // namespace yinpanqimen
