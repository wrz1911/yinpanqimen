#include "history_http.hpp"

#include <curl/curl.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

namespace yinpanqimen {
namespace {

using Json = nlohmann::json;

struct Response {
    long status = 0;
    std::string body;
};

std::once_flag curl_once;

void init_curl() {
    std::call_once(curl_once, [] { (void)curl_global_init(CURL_GLOBAL_DEFAULT); });
}

std::size_t write_body(char *data, std::size_t size, std::size_t count,
                       void *userdata) {
    if (userdata == nullptr) {
        return 0;
    }
    static_cast<std::string *>(userdata)->append(data, size * count);
    return size * count;
}

bool valid_id(std::string_view id) {
    if (id.empty() || id == "." || id == "..") {
        return false;
    }
    for (char c : id) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') || c == '-' || c == '_' ||
                        c == '.';
        if (!ok) {
            return false;
        }
    }
    return true;
}

std::expected<Response, std::string> request(std::string_view method,
                                             const std::string &url,
                                             const std::string &body,
                                             std::string_view token) {
    init_curl();
    CURL *curl = curl_easy_init();
    if (curl == nullptr) {
        return std::unexpected("curl_easy_init failed");
    }
    Response response;
    curl_slist *headers = nullptr;
    headers = curl_slist_append(headers, "Accept: application/json");
    if (!body.empty()) {
        headers = curl_slist_append(headers, "Content-Type: application/json");
    }
    if (!token.empty()) {
        const std::string authorization = "Authorization: Bearer " +
                                          std::string(token);
        headers = curl_slist_append(headers, authorization.c_str());
    }
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    // 显式尊重常见的 CA 环境变量：某些 libcurl 构建不会自动读取它们，
    // 也让本地自签证书测试可以注入测试 CA。
    if (const char *ca_bundle = std::getenv("CURL_CA_BUNDLE");
        ca_bundle != nullptr && *ca_bundle != '\0') {
        curl_easy_setopt(curl, CURLOPT_CAINFO, ca_bundle);
    } else if (const char *ca_file = std::getenv("SSL_CERT_FILE");
               ca_file != nullptr && *ca_file != '\0') {
        curl_easy_setopt(curl, CURLOPT_CAINFO, ca_file);
    }
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 2000L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 8000L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_body);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response.body);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    if (method == "POST") {
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.data());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE,
                         static_cast<curl_off_t>(body.size()));
    } else if (method == "DELETE") {
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "DELETE");
    } else if (method == "PATCH") {
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "PATCH");
    }
    const CURLcode result = curl_easy_perform(curl);
    if (result != CURLE_OK) {
        const std::string message = curl_easy_strerror(result);
        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);
        return std::unexpected(std::string("HTTP request failed: ") + message);
    }
    (void)curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response.status);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return response;
}

std::expected<Json, std::string> parse_json(const Response &response) {
    if (response.status < 200 || response.status >= 300) {
        return std::unexpected("HTTP status " +
                               std::to_string(response.status) +
                               (response.body.empty()
                                    ? std::string{}
                                    : ": " + response.body.substr(0, 200)));
    }
    try {
        return Json::parse(response.body);
    } catch (const std::exception &error) {
        return std::unexpected(std::string("invalid server JSON: ") +
                               error.what());
    }
}

std::string url_encode(std::string_view text) {
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(text.size());
    for (const unsigned char c : text) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' ||
            c == '~') {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back('%');
            out.push_back(hex[c >> 4]);
            out.push_back(hex[c & 0x0f]);
        }
    }
    return out;
}

bool transport_error(std::string_view error) {
    return error.starts_with("HTTP request failed");
}

std::expected<std::vector<Json>, std::string> read_outbox(
    const std::filesystem::path &path) {
    std::vector<Json> operations;
    if (path.empty() || !std::filesystem::exists(path)) {
        return operations;
    }
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        return std::unexpected("open history outbox");
    }
    try {
        Json root = Json::parse(stream);
        if (!root.is_object() || root.value("version", 0) != 1 ||
            !root.contains("operations") ||
            !root["operations"].is_array()) {
            return std::unexpected("history outbox schema is invalid");
        }
        for (const Json &operation : root["operations"]) {
            operations.push_back(operation);
        }
    } catch (const std::exception &exception) {
        return std::unexpected(std::string("parse history outbox: ") +
                               exception.what());
    }
    return operations;
}

bool write_outbox(const std::filesystem::path &path,
                  const std::vector<Json> &operations) {
    if (path.empty()) {
        return true;
    }
    std::error_code error;
    if (!path.parent_path().empty()) {
        std::filesystem::create_directories(path.parent_path(), error);
    }
    const std::filesystem::path temporary =
        path.parent_path() / (path.filename().string() + ".tmp");
    Json root;
    root["version"] = 1;
    root["operations"] = operations;
    {
        std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
        if (!stream) {
            return false;
        }
        stream << root.dump(2);
        if (!stream.good()) {
            return false;
        }
    }
    std::filesystem::rename(temporary, path, error);
    if (error) {
        std::filesystem::remove(temporary, error);
        return false;
    }
    return true;
}

std::expected<HistoryEntry, std::string> parse_entry(const Json &node) {
    if (!node.is_object() || !node.contains("id") ||
        !node["id"].is_string() || !node.contains("title") ||
        !node["title"].is_string() || !node.contains("saved_at") ||
        !node["saved_at"].is_string()) {
        return std::unexpected("server entry is malformed");
    }
    HistoryEntry entry;
    entry.id = node["id"].get<std::string>();
    entry.title = node["title"].get<std::string>();
    entry.saved_at = node["saved_at"].get<std::string>();
    if (node.contains("updated_at") && node["updated_at"].is_string()) {
        entry.updated_at = node["updated_at"].get<std::string>();
    } else {
        entry.updated_at = entry.saved_at;
    }
    if (node.contains("note") && node["note"].is_string()) {
        entry.note = node["note"].get<std::string>();
    }
    if (node.contains("favorite") && node["favorite"].is_boolean()) {
        entry.favorite = node["favorite"].get<bool>();
    }
    if (node.contains("pan_type") && node["pan_type"].is_number_integer()) {
        entry.pan_type =
            static_cast<qimen::PanType>(node["pan_type"].get<int>());
    }
    return entry;
}

std::string lower_text(std::string_view text) {
    std::string result;
    result.reserve(text.size());
    for (const unsigned char character : text) {
        result.push_back(static_cast<char>(std::tolower(character)));
    }
    return result;
}

std::string entry_date(const HistoryEntry &entry) {
    return entry.saved_at.size() >= 10 ? entry.saved_at.substr(0, 10)
                                       : entry.saved_at;
}

} // namespace

HttpHistorySource::HttpHistorySource(std::string base_url,
                                     std::string token,
                                     std::filesystem::path outbox_path)
    : base_url_(std::move(base_url)),
      token_(std::move(token)),
      outbox_path_(std::move(outbox_path)) {
    while (!base_url_.empty() && base_url_.back() == '/') {
        base_url_.pop_back();
    }
    if (!outbox_path_.empty()) {
        retry_thread_ = std::jthread([this](std::stop_token stop) {
            while (!stop.stop_requested()) {
                for (int step = 0; step < 50 && !stop.stop_requested();
                     ++step) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                }
                if (!stop.stop_requested()) {
                    flush_outbox();
                }
            }
        });
    }
}

HttpHistorySource::~HttpHistorySource() {
    if (retry_thread_.joinable()) {
        retry_thread_.request_stop();
        retry_thread_.join();
    }
}

void HttpHistorySource::flush_outbox() const {
    if (outbox_path_.empty()) {
        return;
    }
    std::lock_guard operation_lock(operation_mutex_);
    std::lock_guard lock(outbox_mutex_);
    if (flushing_) {
        return;
    }
    flushing_ = true;
    const bool was_replaying = replaying_;
    replaying_ = true;
    auto operations = read_outbox(outbox_path_);
    if (operations) {
        while (!operations->empty()) {
            const std::string operation = operations->front().dump();
            const auto replayed = replay_operation(operation);
            if (!replayed) {
                break;
            }
            operations->erase(operations->begin());
            (void)write_outbox(outbox_path_, *operations);
        }
    } else {
        std::fprintf(stderr, "history outbox: %s\n",
                     operations.error().c_str());
    }
    replaying_ = was_replaying;
    flushing_ = false;
}

void HttpHistorySource::enqueue_outbox(std::string operation_json) const {
    if (outbox_path_.empty()) {
        return;
    }
    std::lock_guard lock(outbox_mutex_);
    auto operations = read_outbox(outbox_path_);
    if (!operations) {
        operations = std::vector<Json>{};
    }
    operations->push_back(Json::parse(operation_json));
    if (!write_outbox(outbox_path_, *operations)) {
        std::fprintf(stderr, "history outbox: write failed\n");
    }
}

std::expected<void, std::string> HttpHistorySource::replay_operation(
    std::string_view operation_json) const {
    Json operation;
    try {
        operation = Json::parse(operation_json);
    } catch (const std::exception &exception) {
        return std::unexpected(std::string("parse outbox operation: ") +
                               exception.what());
    }
    if (!operation.is_object() || !operation.contains("kind") ||
        !operation["kind"].is_string()) {
        return std::unexpected("outbox operation is malformed");
    }
    const std::string kind = operation["kind"].get<std::string>();
    if (kind == "save" || kind == "save_unique") {
        if (!operation.contains("snapshot")) {
            return std::unexpected("outbox save has no snapshot");
        }
        const auto snapshot = snapshot_from_json_text(
            operation["snapshot"].dump());
        if (!snapshot) {
            return std::unexpected(snapshot.error());
        }
        const auto saved =
            kind == "save_unique" ? save_unique(*snapshot) : save(*snapshot);
        if (!saved) {
            return std::unexpected(saved.error());
        }
        return {};
    }
    if (kind == "update_meta") {
        if (!operation.contains("id") || !operation["id"].is_string() ||
            !operation.contains("meta") || !operation["meta"].is_object()) {
            return std::unexpected("outbox update_meta is malformed");
        }
        const Json &meta_node = operation["meta"];
        HistoryMeta meta;
        meta.title = meta_node.value("title", std::string());
        meta.note = meta_node.value("note", std::string());
        meta.favorite = meta_node.value("favorite", false);
        return update_meta(operation["id"].get<std::string>(), meta);
    }
    if (kind == "remove") {
        if (!operation.contains("id") || !operation["id"].is_string()) {
            return std::unexpected("outbox remove is malformed");
        }
        return remove(operation["id"].get<std::string>());
    }
    if (kind == "clear") {
        std::optional<qimen::PanType> pan_type;
        if (operation.contains("pan_type") &&
            operation["pan_type"].is_number_integer()) {
            pan_type = static_cast<qimen::PanType>(
                operation["pan_type"].get<int>());
        }
        return clear(pan_type);
    }
    return std::unexpected("unknown outbox operation: " + kind);
}

void HttpHistorySource::remember_entries(
    const std::vector<HistoryEntry> &entries) const {
    for (const HistoryEntry &entry : entries) {
        const auto existing = std::find_if(
            cache_entries_.begin(), cache_entries_.end(),
            [&](const HistoryEntry &candidate) {
                return candidate.id == entry.id;
            });
        if (existing == cache_entries_.end()) {
            cache_entries_.push_back(entry);
        } else {
            *existing = entry;
        }
    }
}

void HttpHistorySource::remember_snapshot(std::string_view id,
                                          const ViewSnapshot &snapshot) const {
    cache_snapshots_[std::string(id)] = snapshot;
}

HistoryListPage HttpHistorySource::cached_page(
    const HistoryListQuery &query) const {
    std::vector<HistoryEntry> filtered;
    const std::string needle = lower_text(query.query);
    for (const HistoryEntry &entry : cache_entries_) {
        if (query.pan_type && entry.pan_type != *query.pan_type) {
            continue;
        }
        const std::string date = entry_date(entry);
        if (!query.from.empty() && date < query.from) {
            continue;
        }
        if (!query.to.empty() && date > query.to) {
            continue;
        }
        const std::string &updated =
            entry.updated_at.empty() ? entry.saved_at : entry.updated_at;
        if (!query.since.empty() && updated <= query.since) {
            continue;
        }
        if (!needle.empty() &&
            lower_text(entry.title).find(needle) == std::string::npos) {
            continue;
        }
        filtered.push_back(entry);
    }
    std::sort(filtered.begin(), filtered.end(),
              [](const HistoryEntry &left, const HistoryEntry &right) {
                  if (left.saved_at != right.saved_at) {
                      return left.saved_at > right.saved_at;
                  }
                  return left.id > right.id;
              });
    HistoryListPage page;
    page.total = static_cast<int>(filtered.size());
    const int offset = std::max(0, query.offset);
    const int limit = query.limit > 0 ? query.limit : 500;
    for (int index = offset;
         index < static_cast<int>(filtered.size()) &&
         static_cast<int>(page.entries.size()) < limit;
         ++index) {
        page.entries.push_back(filtered[static_cast<std::size_t>(index)]);
    }
    return page;
}

std::expected<HistoryEntry, std::string> HttpHistorySource::save(
    const ViewSnapshot &snapshot) const {
    std::lock_guard operation_lock(operation_mutex_);
    if (!replaying_) {
        flush_outbox();
    }
    Json body;
    body["snapshot"] = Json::parse(snapshot_to_json(snapshot));
    const auto response = request("POST", base_url_ + "/v1/history",
                                  body.dump(), token_);
    if (!response) {
        if (!replaying_ && transport_error(response.error())) {
            enqueue_outbox(Json{{"kind", "save"},
                                {"snapshot", body["snapshot"]}}
                               .dump());
        }
        return std::unexpected(response.error());
    }
    const auto parsed = parse_json(*response);
    if (!parsed) {
        return std::unexpected(parsed.error());
    }
    if (!parsed->contains("entry")) {
        return std::unexpected("server response has no entry");
    }
    auto entry = parse_entry((*parsed)["entry"]);
    if (entry) {
        remember_entries({*entry});
        remember_snapshot(entry->id, snapshot);
    }
    return entry;
}

std::expected<HistoryEntry, std::string> HttpHistorySource::save_unique(
    const ViewSnapshot &snapshot) const {
    std::lock_guard operation_lock(operation_mutex_);
    Json body;
    body["snapshot"] = Json::parse(snapshot_to_json(snapshot));
    body["signature"] = history_signature(snapshot);
    if (!replaying_) {
        flush_outbox();
    }
    const auto response = request("POST", base_url_ + "/v1/history?unique=1",
                                  body.dump(), token_);
    if (!response) {
        if (!replaying_ && transport_error(response.error())) {
            enqueue_outbox(Json{{"kind", "save_unique"},
                                {"snapshot", body["snapshot"]}}
                               .dump());
        }
        return std::unexpected(response.error());
    }
    const auto parsed = parse_json(*response);
    if (!parsed) {
        return std::unexpected(parsed.error());
    }
    if (!parsed->contains("entry")) {
        return std::unexpected("server response has no entry");
    }
    auto entry = parse_entry((*parsed)["entry"]);
    if (entry) {
        remember_entries({*entry});
        remember_snapshot(entry->id, snapshot);
    }
    return entry;
}

std::expected<std::vector<HistoryEntry>, std::string> HttpHistorySource::list()
    const {
    std::lock_guard operation_lock(operation_mutex_);
    if (!replaying_) {
        flush_outbox();
    }
    std::vector<HistoryEntry> entries;
    int offset = 0;
    for (;;) {
        const std::string url = base_url_ +
                                "/v1/history?limit=200&offset=" +
                                std::to_string(offset);
        const auto response = request("GET", url, "", token_);
        if (!response) {
            if (cache_loaded_) {
                return cache_entries_;
            }
            return std::unexpected(response.error());
        }
        const auto parsed = parse_json(*response);
        if (!parsed) {
            return std::unexpected(parsed.error());
        }
        if (!parsed->contains("entries") ||
            !(*parsed)["entries"].is_array()) {
            return std::unexpected("server response has no entries array");
        }
        const auto &batch = (*parsed)["entries"];
        for (const Json &node : batch) {
            auto entry = parse_entry(node);
            if (!entry) {
                return std::unexpected(entry.error());
            }
            entries.push_back(std::move(*entry));
        }
        if (batch.empty()) {
            break;
        }
        offset += static_cast<int>(batch.size());
        if (!parsed->contains("total") ||
            offset >= (*parsed)["total"].get<int>()) {
            break;
        }
    }
    cache_entries_ = entries;
    cache_loaded_ = true;
    for (const HistoryEntry &entry : entries) {
        const auto cached = cache_snapshots_.find(entry.id);
        (void)cached;
    }
    return entries;
}

std::expected<HistoryListPage, std::string> HttpHistorySource::list_page(
    const HistoryListQuery &query) const {
    std::lock_guard operation_lock(operation_mutex_);
    if (!replaying_) {
        flush_outbox();
    }
    const int limit = query.limit > 0 ? query.limit : 500;
    const int offset = query.offset < 0 ? 0 : query.offset;
    std::string url = base_url_ + "/v1/history?limit=" +
                      std::to_string(limit) + "&offset=" +
                      std::to_string(offset);
    if (!query.query.empty()) {
        url += "&q=" + url_encode(query.query);
    }
    if (query.pan_type) {
        url += "&pan_type=" +
               std::to_string(static_cast<int>(*query.pan_type));
    }
    if (!query.from.empty()) {
        url += "&from=" + url_encode(query.from);
    }
    if (!query.to.empty()) {
        url += "&to=" + url_encode(query.to);
    }
    if (!query.since.empty()) {
        url += "&since=" + url_encode(query.since);
    }
    const auto response = request("GET", url, "", token_);
    if (!response) {
        if (cache_loaded_) {
            return cached_page(query);
        }
        return std::unexpected(response.error());
    }
    const auto parsed = parse_json(*response);
    if (!parsed) {
        return std::unexpected(parsed.error());
    }
    if (!parsed->contains("entries") || !(*parsed)["entries"].is_array()) {
        return std::unexpected("server response has no entries array");
    }
    HistoryListPage page;
    for (const Json &node : (*parsed)["entries"]) {
        auto entry = parse_entry(node);
        if (!entry) {
            return std::unexpected(entry.error());
        }
        page.entries.push_back(std::move(*entry));
    }
    page.total = static_cast<int>(page.entries.size());
    if (parsed->contains("total") && (*parsed)["total"].is_number_integer()) {
        page.total = (*parsed)["total"].get<int>();
    }
    if (parsed->contains("removed") && (*parsed)["removed"].is_array()) {
        for (const Json &removed : (*parsed)["removed"]) {
            if (removed.is_string()) {
                page.removed.push_back(removed.get<std::string>());
            }
        }
    }
    remember_entries(page.entries);
    cache_loaded_ = true;
    return page;
}

std::expected<ViewSnapshot, std::string> HttpHistorySource::load(
    std::string_view id) const {
    std::lock_guard operation_lock(operation_mutex_);
    if (!replaying_) {
        flush_outbox();
    }
    if (!valid_id(id)) {
        return std::unexpected("invalid history id");
    }
    const auto response =
        request("GET", base_url_ + "/v1/history/" + std::string(id), "",
            token_);
    if (!response) {
        const auto cached = cache_snapshots_.find(std::string(id));
        if (cached != cache_snapshots_.end()) {
            return cached->second;
        }
        return std::unexpected(response.error());
    }
    const auto parsed = parse_json(*response);
    if (!parsed) {
        return std::unexpected(parsed.error());
    }
    if (!parsed->contains("snapshot")) {
        return std::unexpected("server response has no snapshot");
    }
    auto snapshot = snapshot_from_json_text((*parsed)["snapshot"].dump());
    if (snapshot) {
        remember_snapshot(id, *snapshot);
    }
    return snapshot;
}

std::expected<void, std::string> HttpHistorySource::update_meta(
    std::string_view id, const HistoryMeta &meta) const {
    std::lock_guard operation_lock(operation_mutex_);
    if (!replaying_) {
        flush_outbox();
    }
    if (!valid_id(id)) {
        return std::unexpected("invalid history id");
    }
    Json body{{"title", meta.title},
              {"note", meta.note},
              {"favorite", meta.favorite}};
    const auto response = request(
        "PATCH", base_url_ + "/v1/history/" + std::string(id), body.dump(),
        token_);
    if (!response) {
        if (!replaying_ && transport_error(response.error())) {
            enqueue_outbox(Json{{"kind", "update_meta"},
                                {"id", std::string(id)},
                                {"meta",
                                 {{"title", meta.title},
                                  {"note", meta.note},
                                  {"favorite", meta.favorite}}}}
                               .dump());
        }
        return std::unexpected(response.error());
    }
    if (response->status < 200 || response->status >= 300) {
        return std::unexpected("HTTP status " +
                               std::to_string(response->status) +
                               (response->body.empty()
                                    ? std::string{}
                                    : ": " + response->body.substr(0, 200)));
    }
    for (HistoryEntry &entry : cache_entries_) {
        if (entry.id == id) {
            entry.title = meta.title.empty() ? entry.title : meta.title;
            entry.note = meta.note;
            entry.favorite = meta.favorite;
        }
    }
    return {};
}

std::expected<void, std::string> HttpHistorySource::remove(
    std::string_view id) const {
    std::lock_guard operation_lock(operation_mutex_);
    if (!replaying_) {
        flush_outbox();
    }
    if (!valid_id(id)) {
        return std::unexpected("invalid history id");
    }
    const auto response =
        request("DELETE", base_url_ + "/v1/history/" + std::string(id), "",
            token_);
    if (!response) {
        if (!replaying_ && transport_error(response.error())) {
            enqueue_outbox(Json{{"kind", "remove"},
                                {"id", std::string(id)}}.dump());
        }
        cache_entries_.erase(
            std::remove_if(cache_entries_.begin(), cache_entries_.end(),
                           [&](const HistoryEntry &entry) {
                               return entry.id == id;
                           }),
            cache_entries_.end());
        cache_snapshots_.erase(std::string(id));
        return std::unexpected(response.error());
    }
    if (response->status < 200 || response->status >= 300) {
        return std::unexpected("HTTP status " +
                               std::to_string(response->status) +
                               (response->body.empty()
                                    ? std::string{}
                                    : ": " + response->body.substr(0, 200)));
    }
    cache_entries_.erase(
        std::remove_if(cache_entries_.begin(), cache_entries_.end(),
                       [&](const HistoryEntry &entry) {
                           return entry.id == id;
                       }),
        cache_entries_.end());
    cache_snapshots_.erase(std::string(id));
    return {};
}

std::expected<void, std::string> HttpHistorySource::clear(
    std::optional<qimen::PanType> pan_type) const {
    std::lock_guard operation_lock(operation_mutex_);
    if (!replaying_) {
        flush_outbox();
    }
    std::string url = base_url_ + "/v1/history";
    if (pan_type) {
        url += "?pan_type=" +
               std::to_string(static_cast<int>(*pan_type));
    }
    const auto response = request("DELETE", url, "", token_);
    if (!response) {
        if (!replaying_ && transport_error(response.error())) {
            Json operation{{"kind", "clear"}};
            if (pan_type) {
                operation["pan_type"] = static_cast<int>(*pan_type);
            }
            enqueue_outbox(operation.dump());
        }
        return std::unexpected(response.error());
    }
    if (response->status < 200 || response->status >= 300) {
        return std::unexpected("HTTP status " +
                               std::to_string(response->status) +
                               (response->body.empty()
                                    ? std::string{}
                                    : ": " + response->body.substr(0, 200)));
    }
    if (!pan_type) {
        cache_entries_.clear();
        cache_snapshots_.clear();
    } else {
        std::vector<std::string> removed;
        cache_entries_.erase(
            std::remove_if(cache_entries_.begin(), cache_entries_.end(),
                           [&](const HistoryEntry &entry) {
                               if (entry.pan_type == *pan_type) {
                                   removed.push_back(entry.id);
                                   return true;
                               }
                               return false;
                           }),
            cache_entries_.end());
        for (const std::string &id : removed) {
            cache_snapshots_.erase(id);
        }
    }
    return {};
}

} // namespace yinpanqimen
