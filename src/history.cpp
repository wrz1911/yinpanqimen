#include "history.hpp"

#include "backend.hpp"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <system_error>
#include <sys/file.h>
#include <unistd.h>

#include <nlohmann/json.hpp>

namespace yinpanqimen {
namespace {

using Json = nlohmann::json;

// 本地历史目录的跨进程写锁；只保护 save / update_meta / remove，读取靠原子 rename。
class HistoryFileLock {
public:
    explicit HistoryFileLock(const std::filesystem::path &root) {
        std::error_code error;
        std::filesystem::create_directories(root, error);
        if (error) {
            error_ = "create history directory: " + error.message();
            return;
        }
        fd_ = ::open((root / ".lock").c_str(),
                     O_CREAT | O_RDWR | O_CLOEXEC, 0600);
        if (fd_ < 0) {
            error_ = "open history lock: " + std::string(std::strerror(errno));
            return;
        }
        while (::flock(fd_, LOCK_EX) != 0) {
            if (errno == EINTR) {
                continue;
            }
            error_ = "lock history directory: " +
                     std::string(std::strerror(errno));
            (void)::close(fd_);
            fd_ = -1;
            return;
        }
    }
    ~HistoryFileLock() {
        if (fd_ >= 0) {
            (void)::flock(fd_, LOCK_UN);
            (void)::close(fd_);
        }
    }
    HistoryFileLock(const HistoryFileLock &) = delete;
    HistoryFileLock &operator=(const HistoryFileLock &) = delete;
    [[nodiscard]] bool ok() const noexcept { return fd_ >= 0; }
    [[nodiscard]] const std::string &error() const noexcept { return error_; }

private:
    int fd_ = -1;
    std::string error_;
};

bool valid_id(std::string_view id) noexcept {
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

Json time_json(const qimen::CivilTime &time) {
    return Json{{"year", time.year},   {"month", time.month},
                {"day", time.day},     {"hour", time.hour},
                {"minute", time.minute}, {"second", time.second}};
}

bool read_int(const Json &object, std::string_view key, int &out) {
    const auto found = object.find(std::string(key));
    if (found == object.end() || !found->is_number_integer()) {
        return false;
    }
    out = found->get<int>();
    return true;
}

bool read_str(const Json &object, std::string_view key, std::string &out) {
    const auto found = object.find(std::string(key));
    if (found == object.end() || !found->is_string()) {
        return false;
    }
    out = found->get<std::string>();
    return true;
}

bool read_opt_str(const Json &object, std::string_view key,
                  std::optional<std::string> &out) {
    const auto found = object.find(std::string(key));
    if (found == object.end() || found->is_null()) {
        out.reset();
        return true;
    }
    if (!found->is_string()) {
        return false;
    }
    out = found->get<std::string>();
    return true;
}

bool read_time(const Json &object, qimen::CivilTime &out) {
    if (!object.is_object()) {
        return false;
    }
    return read_int(object, "year", out.year) &&
           read_int(object, "month", out.month) &&
           read_int(object, "day", out.day) &&
           read_int(object, "hour", out.hour) &&
           read_int(object, "minute", out.minute) &&
           read_int(object, "second", out.second);
}

bool read_opt_time(const Json &object, std::string_view key,
                   std::optional<qimen::CivilTime> &out) {
    const auto found = object.find(std::string(key));
    if (found == object.end() || found->is_null()) {
        out.reset();
        return true;
    }
    qimen::CivilTime time;
    if (!read_time(*found, time)) {
        return false;
    }
    out = time;
    return true;
}

Json options_json(const qimen::ChartDataOptions &options) {
    Json request = {
        {"time", time_json(options.time)},
        {"pan_type", qimen::pan_type_value(options.pan_type)},
        {"custom_ju", options.custom_ju},
        {"gender", options.gender},
        {"degree", options.degree},
        {"shanxiang_variant", options.shanxiang_variant},
        {"shanxiang_year", options.shanxiang_year},
        {"gui_ren", options.gui_ren},
        {"shi_ke", options.shi_ke},
        {"zi_ju", options.zi_ju},
        {"jinkou_jiang_mode", options.jinkou_jiang_mode},
        {"now_year", options.now_year},
    };
    if (options.custom_ju_yinyang) {
        request["custom_ju_yinyang"] = *options.custom_ju_yinyang;
    }
    if (options.name) {
        request["name"] = *options.name;
    }
    if (options.yong_shen) {
        request["yong_shen"] = *options.yong_shen;
    }
    if (options.nian_ming) {
        request["nian_ming"] = *options.nian_ming;
    }
    if (options.mingli_time) {
        request["mingli_time"] = time_json(*options.mingli_time);
    }
    return request;
}

bool options_from_json(const Json &request, qimen::ChartDataOptions &out) {
    if (!request.is_object()) {
        return false;
    }
    const auto time = request.find("time");
    if (time == request.end() || !read_time(*time, out.time)) {
        return false;
    }
    int pan_type = 0;
    if (!read_int(request, "pan_type", pan_type)) {
        return false;
    }
    out.pan_type = qimen::pan_type_from_value(pan_type);
    if (!read_int(request, "custom_ju", out.custom_ju) ||
        !read_str(request, "gender", out.gender) ||
        !read_int(request, "degree", out.degree) ||
        !read_int(request, "shanxiang_variant", out.shanxiang_variant) ||
        !read_int(request, "shanxiang_year", out.shanxiang_year) ||
        !read_str(request, "gui_ren", out.gui_ren) ||
        !read_str(request, "shi_ke", out.shi_ke) ||
        !read_str(request, "zi_ju", out.zi_ju) ||
        !read_int(request, "jinkou_jiang_mode", out.jinkou_jiang_mode) ||
        !read_int(request, "now_year", out.now_year)) {
        return false;
    }
    return read_opt_str(request, "custom_ju_yinyang", out.custom_ju_yinyang) &&
           read_opt_str(request, "name", out.name) &&
           read_opt_str(request, "yong_shen", out.yong_shen) &&
           read_opt_str(request, "nian_ming", out.nian_ming) &&
           read_opt_time(request, "mingli_time", out.mingli_time);
}

Json xinpan_cell_json(const qimen::XinPanCell &cell) {
    return Json{{"deity", cell.deity},
                {"heaven_stem", cell.heaven_stem},
                {"heaven_stem2", cell.heaven_stem2},
                {"earth_stem", cell.earth_stem},
                {"earth_stem2", cell.earth_stem2},
                {"star", cell.star},
                {"gate", cell.gate}};
}

bool read_xinpan_cell(const Json &node, qimen::XinPanCell &cell) {
    if (!node.is_object()) {
        return false;
    }
    const auto read = [&](std::string_view key, std::string &out) {
        const auto found = node.find(std::string(key));
        if (found == node.end()) {
            out.clear();
            return true;
        }
        if (!found->is_string()) {
            return false;
        }
        out = found->get<std::string>();
        return true;
    };
    return read("deity", cell.deity) && read("heaven_stem", cell.heaven_stem) &&
           read("heaven_stem2", cell.heaven_stem2) &&
           read("earth_stem", cell.earth_stem) &&
           read("earth_stem2", cell.earth_stem2) &&
           read("star", cell.star) && read("gate", cell.gate);
}

Json xinpan_fill_json(const qimen::XinPanFillResult &fill) {
    Json cells = Json::array();
    Json an_gan = Json::array();
    for (const qimen::XinPanCell &cell : fill.cells) {
        cells.push_back(xinpan_cell_json(cell));
    }
    for (const std::string &stem : fill.an_gan) {
        an_gan.push_back(stem);
    }
    return Json{{"ju_gong", fill.ju_gong},
                {"cells", std::move(cells)},
                {"an_gan", std::move(an_gan)}};
}

bool read_xinpan_fill(const Json &node, qimen::XinPanFillResult &fill) {
    if (!node.is_object() || !node.contains("cells") ||
        !node["cells"].is_array() || node["cells"].size() != 9 ||
        !node.contains("an_gan") || !node["an_gan"].is_array() ||
        node["an_gan"].size() != 9) {
        return false;
    }
    int ju_gong = 0;
    const auto ju = node.find("ju_gong");
    if (ju == node.end() || !ju->is_number_integer()) {
        return false;
    }
    ju_gong = ju->get<int>();
    fill = qimen::XinPanFillResult{};
    fill.ju_gong = ju_gong;
    for (std::size_t index = 0; index < 9; ++index) {
        if (!read_xinpan_cell(node["cells"][index], fill.cells[index]) ||
            !node["an_gan"][index].is_string()) {
            return false;
        }
        fill.an_gan[index] = node["an_gan"][index].get<std::string>();
    }
    return true;
}

Json xinpan_json(const XinPanOverlay &overlay) {
    Json operations = Json::array();
    for (const XinPanOperation &operation : overlay.operations) {
        Json item{{"fill", operation.fill}, {"palace", operation.palace}};
        if (operation.fill) {
            item["fill_result"] = xinpan_fill_json(operation.fill_result);
        } else {
            item["cell"] = xinpan_cell_json(operation.cell);
        }
        operations.push_back(std::move(item));
    }
    return Json{{"request_key", overlay.request_key},
                {"operations", std::move(operations)}};
}

bool read_xinpan_overlay(const Json &node, XinPanOverlay &overlay) {
    if (!node.is_object() || !node.contains("request_key") ||
        !node["request_key"].is_string() || !node.contains("operations") ||
        !node["operations"].is_array()) {
        return false;
    }
    overlay = XinPanOverlay{};
    overlay.request_key = node["request_key"].get<std::string>();
    for (const Json &item : node["operations"]) {
        if (!item.is_object() || !item.contains("fill") ||
            !item["fill"].is_boolean() || !item.contains("palace") ||
            !item["palace"].is_number_integer()) {
            return false;
        }
        XinPanOperation operation;
        operation.fill = item["fill"].get<bool>();
        operation.palace = item["palace"].get<int>();
        if (operation.fill) {
            const auto fill = item.find("fill_result");
            if (fill == item.end() ||
                !read_xinpan_fill(*fill, operation.fill_result)) {
                return false;
            }
        } else {
            const auto cell = item.find("cell");
            if (cell == item.end() ||
                !read_xinpan_cell(*cell, operation.cell)) {
                return false;
            }
        }
        overlay.operations.push_back(std::move(operation));
    }
    return true;
}

Json snapshot_json(const ViewSnapshot &snapshot) {
    Json root = {
        {"version", snapshot.version},
        {"saved_at", snapshot.saved_at},
        {"updated_at", snapshot.updated_at},
        {"title", snapshot.title},
        {"request", options_json(snapshot.request)},
        {"jinkou_difen", snapshot.jinkou_difen},
        {"rotation", snapshot.rotation},
        {"ring_mode", snapshot.ring_mode},
        {"show_life_stage", snapshot.show_life_stage},
        {"show_earth_deity", snapshot.show_earth_deity},
        {"show_human_deity", snapshot.show_human_deity},
        {"deity_defaults_v2", snapshot.deity_defaults_v2},
        {"selected_palace", snapshot.selected_palace},
        {"side_scroll", snapshot.side_scroll},
        {"theme_name", snapshot.theme_name},
        {"dark", snapshot.dark},
        {"theme_text", snapshot.theme_text},
        {"font_latin", snapshot.font_latin},
        {"font_cjk", snapshot.font_cjk},
        {"font_numeric", snapshot.font_numeric},
        {"font_lyrics", snapshot.font_lyrics},
        {"font_alt", snapshot.font_alt},
        {"export_dir", snapshot.export_dir},
        {"history_url", snapshot.history_url},
        {"note", snapshot.note},
        {"favorite", snapshot.favorite},
    };
    if (snapshot.xinpan) {
        root["xinpan"] = xinpan_json(*snapshot.xinpan);
    }
    return root;
}

bool snapshot_from_json(const Json &root, ViewSnapshot &out) {
    if (!root.is_object()) {
        return false;
    }
    int version = 0;
    if (!read_int(root, "version", version) || version != 1) {
        return false;
    }
    out.version = version;
    if (!read_str(root, "saved_at", out.saved_at) ||
        !read_str(root, "title", out.title) ||
        !read_int(root, "jinkou_difen", out.jinkou_difen) ||
        !read_int(root, "rotation", out.rotation) ||
        !read_int(root, "ring_mode", out.ring_mode) ||
        !read_int(root, "selected_palace", out.selected_palace) ||
        !read_str(root, "theme_name", out.theme_name) ||
        !read_str(root, "theme_text", out.theme_text)) {
        return false;
    }
    // Font fields were added after version 1 shipped; absent means defaults.
    const auto read_optional_font = [&](std::string_view key,
                                        std::string &out_font) {
        const auto found = root.find(std::string(key));
        if (found == root.end() || found->is_null()) {
            out_font.clear();
            return true;
        }
        if (!found->is_string()) {
            return false;
        }
        out_font = found->get<std::string>();
        return true;
    };
    if (!read_optional_font("font_latin", out.font_latin) ||
        !read_optional_font("font_cjk", out.font_cjk) ||
        !read_optional_font("font_numeric", out.font_numeric) ||
        !read_optional_font("font_lyrics", out.font_lyrics) ||
        !read_optional_font("font_alt", out.font_alt)) {
        return false;
    }
    const auto read_optional_setting = [&](std::string_view key,
                                           std::string &out_value) {
        const auto found = root.find(std::string(key));
        if (found == root.end() || found->is_null()) {
            out_value.clear();
            return true;
        }
        if (!found->is_string()) {
            return false;
        }
        out_value = found->get<std::string>();
        return true;
    };
    if (!read_optional_setting("export_dir", out.export_dir) ||
        !read_optional_setting("history_url", out.history_url)) {
        return false;
    }
    if (!read_optional_setting("note", out.note)) {
        return false;
    }
    if (!read_optional_setting("title", out.title) ||
        !read_optional_setting("saved_at", out.saved_at) ||
        !read_optional_setting("updated_at", out.updated_at)) {
        return false;
    }
    {
        const auto favorite = root.find("favorite");
        if (favorite == root.end() || favorite->is_null()) {
            out.favorite = false;
        } else if (!favorite->is_boolean()) {
            return false;
        } else {
            out.favorite = favorite->get<bool>();
        }
    }
    const auto xinpan = root.find("xinpan");
    if (xinpan != root.end() && !xinpan->is_null()) {
        XinPanOverlay overlay;
        if (!read_xinpan_overlay(*xinpan, overlay)) {
            return false;
        }
        out.xinpan = std::move(overlay);
    }
    const auto request = root.find("request");
    if (request == root.end() || !options_from_json(*request, out.request)) {
        return false;
    }
    const auto shutter = [&](std::string_view key, bool &value) {
        const auto found = root.find(std::string(key));
        if (found == root.end() || !found->is_boolean()) {
            return false;
        }
        value = found->get<bool>();
        return true;
    };
    if (!shutter("show_life_stage", out.show_life_stage) ||
        !shutter("show_earth_deity", out.show_earth_deity) ||
        !shutter("show_human_deity", out.show_human_deity) ||
        !shutter("dark", out.dark)) {
        return false;
    }
    {
        const auto marker = root.find("deity_defaults_v2");
        if (marker == root.end() || marker->is_null()) {
            out.deity_defaults_v2 = false;
        } else if (!marker->is_boolean()) {
            return false;
        } else {
            out.deity_defaults_v2 = marker->get<bool>();
        }
    }
    const auto scroll = root.find("side_scroll");
    if (scroll == root.end() || !scroll->is_number()) {
        return false;
    }
    out.side_scroll = scroll->get<float>();
    return true;
}

std::string utc_now(std::string_view format) {
    const auto now = std::chrono::system_clock::now();
    const std::time_t time = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
    gmtime_r(&time, &tm);
    char buffer[32]{};
    std::strftime(buffer, sizeof(buffer), std::string(format).c_str(), &tm);
    return buffer;
}

std::string make_id() {
    const auto now = std::chrono::system_clock::now();
    const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(
                            now.time_since_epoch())
                            .count() %
                        1000;
    std::ostringstream stream;
    stream << utc_now("%Y%m%d-%H%M%S") << '-' << std::setfill('0')
           << std::setw(3) << millis;
    return stream.str();
}

} // namespace

std::string snapshot_to_json(const ViewSnapshot &snapshot) {
    return snapshot_json(snapshot).dump();
}

std::expected<ViewSnapshot, std::string> snapshot_from_json_text(
    std::string_view text) {
    try {
        Json root = Json::parse(text.begin(), text.end());
        ViewSnapshot snapshot;
        if (!snapshot_from_json(root, snapshot)) {
            return std::unexpected("history file has unsupported schema");
        }
        snapshot.title = root.value("title", snapshot.title);
        snapshot.saved_at = root.value("saved_at", snapshot.saved_at);
        return snapshot;
    } catch (const std::exception &exception) {
        return std::unexpected(std::string("parse snapshot: ") +
                               exception.what());
    }
}

std::expected<void, std::string> save_snapshot_file(
    const std::filesystem::path &path, const ViewSnapshot &snapshot) {
    std::error_code error;
    if (!path.parent_path().empty()) {
        std::filesystem::create_directories(path.parent_path(), error);
        if (error) {
            return std::unexpected("create state directory: " +
                                   error.message());
        }
    }
    ViewSnapshot copy = snapshot;
    copy.version = 1;
    copy.saved_at = utc_now("%Y-%m-%dT%H:%M:%SZ");
    copy.updated_at = copy.saved_at;
    const std::filesystem::path temporary = path.string() + ".tmp";
    {
        std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
        if (!stream) {
            return std::unexpected("open state file");
        }
        stream << snapshot_json(copy).dump(2);
        if (!stream.good()) {
            return std::unexpected("write state file");
        }
    }
    std::filesystem::rename(temporary, path, error);
    if (error) {
        std::filesystem::remove(temporary, error);
        return std::unexpected("commit state file: " + error.message());
    }
    return {};
}

std::expected<ViewSnapshot, std::string> load_snapshot_file(
    const std::filesystem::path &path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        return std::unexpected("open state file");
    }
    try {
        Json root = Json::parse(stream);
        ViewSnapshot snapshot;
        if (!snapshot_from_json(root, snapshot)) {
            return std::unexpected("state file has unsupported schema");
        }
        snapshot.title = root.value("title", snapshot.title);
        snapshot.saved_at = root.value("saved_at", snapshot.saved_at);
        return snapshot;
    } catch (const std::exception &exception) {
        return std::unexpected(std::string("parse state file: ") +
                               exception.what());
    }
}

HistoryStore::HistoryStore(std::filesystem::path root)
    : root_(std::move(root)) {}

std::expected<HistoryEntry, std::string> HistoryStore::save(
    const ViewSnapshot &snapshot) const {
    HistoryFileLock lock(root_);
    if (!lock.ok()) {
        return std::unexpected(lock.error());
    }
    std::error_code error;
    std::filesystem::create_directories(root_, error);
    if (error) {
        return std::unexpected("create history directory: " +
                               error.message());
    }
    ViewSnapshot copy = snapshot;
    copy.version = 1;
    copy.saved_at = utc_now("%Y-%m-%dT%H:%M:%SZ");
    copy.updated_at = copy.saved_at;
    if (copy.title.empty()) {
        copy.title = "存盘";
    }
    std::string id = make_id();
    for (int attempt = 2;
         std::filesystem::exists(root_ / (id + ".json"), error);
         ++attempt) {
        if (error) {
            return std::unexpected("inspect history directory: " +
                                   error.message());
        }
        id = make_id() + "-" + std::to_string(attempt);
    }
    const std::filesystem::path target = root_ / (id + ".json");
    const std::filesystem::path temporary = root_ / (id + ".json.tmp");
    {
        std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
        if (!stream) {
            return std::unexpected("open history file");
        }
        stream << snapshot_json(copy).dump(2);
        if (!stream.good()) {
            return std::unexpected("write history file");
        }
    }
    std::filesystem::rename(temporary, target, error);
    if (error) {
        std::filesystem::remove(temporary, error);
        return std::unexpected("commit history file: " + error.message());
    }
    return HistoryEntry{.id = id,
                        .title = copy.title,
                        .saved_at = copy.saved_at,
                        .updated_at = copy.updated_at,
                        .note = copy.note,
                        .favorite = copy.favorite,
                        .pan_type = copy.request.pan_type};
}

std::expected<std::vector<HistoryEntry>, std::string> HistoryStore::list()
    const {
    std::vector<HistoryEntry> entries;
    std::error_code error;
    if (!std::filesystem::exists(root_, error)) {
        if (error) {
            return std::unexpected("inspect history directory: " +
                                   error.message());
        }
        return entries;
    }
    for (const auto &item :
         std::filesystem::directory_iterator(root_, error)) {
        if (error) {
            return std::unexpected("read history directory: " +
                                   error.message());
        }
        if (!item.is_regular_file() ||
            item.path().extension() != ".json") {
            continue;
        }
        const std::string id = item.path().stem().string();
        if (!valid_id(id)) {
            continue;
        }
        try {
            std::ifstream stream(item.path(), std::ios::binary);
            Json root = Json::parse(stream);
            ViewSnapshot snapshot;
            if (!snapshot_from_json(root, snapshot)) {
                continue;
            }
            entries.push_back(HistoryEntry{.id = id,
                                           .title = snapshot.title,
                                           .saved_at = snapshot.saved_at,
                                           .updated_at = snapshot.updated_at.empty()
                                               ? snapshot.saved_at
                                               : snapshot.updated_at,
                                           .note = snapshot.note,
                                           .favorite = snapshot.favorite,
                                           .pan_type =
                                               snapshot.request.pan_type});
        } catch (const std::exception &) {
            continue;
        }
    }
    std::sort(entries.begin(), entries.end(),
              [](const HistoryEntry &left, const HistoryEntry &right) {
                  return left.saved_at > right.saved_at;
              });
    return entries;
}

std::expected<ViewSnapshot, std::string> HistoryStore::load(
    std::string_view id) const {
    if (!valid_id(id)) {
        return std::unexpected("invalid history id");
    }
    const std::filesystem::path path = root_ / (std::string(id) + ".json");
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        return std::unexpected("open history file");
    }
    try {
        Json root = Json::parse(stream);
        ViewSnapshot snapshot;
        if (!snapshot_from_json(root, snapshot)) {
            return std::unexpected("history file has unsupported schema");
        }
        snapshot.title = root.value("title", snapshot.title);
        snapshot.saved_at = root.value("saved_at", snapshot.saved_at);
        return snapshot;
    } catch (const std::exception &exception) {
        return std::unexpected(std::string("parse history file: ") +
                               exception.what());
    }
}

std::expected<void, std::string> HistoryStore::remove(
    std::string_view id) const {
    if (!valid_id(id)) {
        return std::unexpected("invalid history id");
    }
    HistoryFileLock lock(root_);
    if (!lock.ok()) {
        return std::unexpected(lock.error());
    }
    std::error_code error;
    const std::filesystem::path path = root_ / (std::string(id) + ".json");
    if (!std::filesystem::exists(path, error)) {
        if (error) {
            return std::unexpected("inspect history file: " +
                                   error.message());
        }
        return std::unexpected("history entry not found");
    }
    if (!std::filesystem::remove(path, error)) {
        return std::unexpected("remove history file: " + error.message());
    }
    return {};
}

std::expected<HistoryListPage, std::string> HistorySource::list_page(
    const HistoryListQuery &query) const {
    auto entries = list();
    if (!entries) {
        return std::unexpected(entries.error());
    }
    const auto lower = [](std::string_view text) {
        std::string out;
        out.reserve(text.size());
        for (const unsigned char c : text) {
            out.push_back(static_cast<char>(
                (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c));
        }
        return out;
    };
    const std::string needle = lower(query.query);
    std::vector<HistoryEntry> filtered;
    for (const HistoryEntry &entry : *entries) {
        if (query.pan_type && entry.pan_type != *query.pan_type) {
            continue;
        }
        const std::string date =
            entry.saved_at.size() >= 10 ? entry.saved_at.substr(0, 10)
                                        : entry.saved_at;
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
        if (needle.empty() ||
            lower(entry.title).find(needle) != std::string::npos) {
            filtered.push_back(entry);
        }
    }
    HistoryListPage page;
    page.total = static_cast<int>(filtered.size());
    const int offset = query.offset < 0 ? 0 : query.offset;
    const int limit = query.limit > 0 ? query.limit : page.total;
    for (int at = offset; at < page.total && at < offset + limit; ++at) {
        page.entries.push_back(filtered[static_cast<std::size_t>(at)]);
    }
    return page;
}

std::expected<void, std::string> HistoryStore::update_meta(
    std::string_view id, const HistoryMeta &meta) const {
    if (!valid_id(id)) {
        return std::unexpected("invalid history id");
    }
    HistoryFileLock lock(root_);
    if (!lock.ok()) {
        return std::unexpected(lock.error());
    }
    const std::filesystem::path path = root_ / (std::string(id) + ".json");
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        return std::unexpected("open history file");
    }
    Json root;
    try {
        root = Json::parse(stream);
    } catch (const std::exception &exception) {
        return std::unexpected(std::string("parse history file: ") +
                               exception.what());
    }
    ViewSnapshot snapshot;
    if (!snapshot_from_json(root, snapshot)) {
        return std::unexpected("history file has unsupported schema");
    }
    snapshot.title = meta.title.empty() ? snapshot.title : meta.title;
    snapshot.note = meta.note;
    snapshot.favorite = meta.favorite;
    snapshot.updated_at = utc_now("%Y-%m-%dT%H:%M:%SZ");
    const std::filesystem::path temporary =
        path.parent_path() / (path.filename().string() + ".tmp");
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) {
            return std::unexpected("open history meta temporary file");
        }
        out << snapshot_json(snapshot).dump(2);
        if (!out.good()) {
            return std::unexpected("write history meta temporary file");
        }
    }
    std::error_code error;
    std::filesystem::rename(temporary, path, error);
    if (error) {
        std::filesystem::remove(temporary, error);
        return std::unexpected("commit history meta: " + error.message());
    }
    return {};
}

std::expected<void, std::string> HistorySource::update_meta(
    std::string_view id, const HistoryMeta &meta) const {
    auto loaded = load(id);
    if (!loaded) {
        return std::unexpected(loaded.error());
    }
    loaded->title = meta.title.empty() ? loaded->title : meta.title;
    loaded->note = meta.note;
    loaded->favorite = meta.favorite;
    if (auto removed = remove(id); !removed) {
        return removed;
    }
    if (auto saved = save(*loaded); !saved) {
        return std::unexpected(saved.error());
    }
    return {};
}

std::expected<void, std::string> HistorySource::clear(
    std::optional<qimen::PanType> pan_type) const {
    auto entries = list();
    if (!entries) {
        return std::unexpected(entries.error());
    }
    for (const HistoryEntry &entry : *entries) {
        if (pan_type && entry.pan_type != *pan_type) {
            continue;
        }
        if (auto removed = remove(entry.id); !removed) {
            return removed;
        }
    }
    return {};
}

std::expected<std::string, std::string> HistorySource::export_json() const {
    auto entries = list();
    if (!entries) {
        return std::unexpected(entries.error());
    }
    Json items = Json::array();
    for (const HistoryEntry &entry : *entries) {
        auto snapshot = load(entry.id);
        if (!snapshot) {
            return std::unexpected(snapshot.error());
        }
        items.push_back(Json::parse(snapshot_to_json(*snapshot)));
    }
    return Json{{"version", 1}, {"entries", std::move(items)}}.dump(2);
}

std::expected<int, std::string> HistorySource::import_json(
    std::string_view text) const {
    Json root;
    try {
        root = Json::parse(text);
    } catch (const std::exception &exception) {
        return std::unexpected(std::string("parse history JSON: ") +
                               exception.what());
    }
    if (!root.is_object() || root.value("version", 0) != 1 ||
        !root.contains("entries") || !root["entries"].is_array()) {
        return std::unexpected("history JSON version or entries invalid");
    }
    int imported = 0;
    for (const Json &node : root["entries"]) {
        ViewSnapshot snapshot;
        if (!snapshot_from_json(node, snapshot)) {
            continue;
        }
        if (auto saved = save(snapshot); !saved) {
            return std::unexpected(saved.error());
        }
        ++imported;
    }
    return imported;
}

std::expected<HistoryEntry, std::string> HistorySource::save_unique(
    const ViewSnapshot &snapshot) const {
    const std::string incoming_signature = history_signature(snapshot);
    auto entries = list();
    if (!entries) {
        return std::unexpected(entries.error());
    }
    ViewSnapshot copy = snapshot;
    for (const HistoryEntry &entry : *entries) {
        auto loaded = load(entry.id);
        if (!loaded) {
            continue;
        }
        if (history_signature(*loaded) != incoming_signature) {
            continue;
        }
        if (copy.note.empty()) {
            copy.note = loaded->note;
        }
        copy.favorite = copy.favorite || loaded->favorite;
        if (auto removed = remove(entry.id); !removed) {
            return std::unexpected(removed.error());
        }
        break;
    }
    auto saved = save(copy);
    if (!saved) {
        return saved;
    }
    if (auto trimmed = trim(50); !trimmed) {
        return std::unexpected(trimmed.error());
    }
    return saved;
}

std::expected<void, std::string> HistorySource::trim(std::size_t keep) const {
    auto entries = list();
    if (!entries) {
        return std::unexpected(entries.error());
    }
    if (keep >= entries->size()) {
        return {};
    }
    for (std::size_t index = keep; index < entries->size(); ++index) {
        if (auto removed = remove((*entries)[index].id); !removed) {
            return removed;
        }
    }
    return {};
}

std::string history_signature(const ViewSnapshot &snapshot) {
    std::string out = chart_request_key(snapshot.request, snapshot.jinkou_difen);
    if (snapshot.xinpan) {
        out += "|xinpan=";
        out += xinpan_json(*snapshot.xinpan).dump();
    }
    return out;
}

std::string archive_json(const ViewSnapshot &snapshot) {
    return snapshot_json(snapshot).dump(2);
}

std::expected<ViewSnapshot, std::string> parse_archive(
    std::string_view text) {
    try {
        Json root = Json::parse(text);
        ViewSnapshot snapshot;
        if (!snapshot_from_json(root, snapshot)) {
            return std::unexpected("archive schema is unsupported");
        }
        return snapshot;
    } catch (const std::exception &exception) {
        return std::unexpected(std::string("parse archive: ") +
                               exception.what());
    }
}

std::filesystem::path default_state_dir() {
    if (const char *state = std::getenv("XDG_STATE_HOME");
        state != nullptr && *state != '\0') {
        return std::filesystem::path(state) / "yinpanqimen";
    }
    if (const char *home = std::getenv("HOME");
        home != nullptr && *home != '\0') {
        return std::filesystem::path(home) / ".local" / "state" /
               "yinpanqimen";
    }
    return std::filesystem::path("yinpanqimen-state");
}

} // namespace yinpanqimen
