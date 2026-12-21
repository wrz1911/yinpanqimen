#include "terms.hpp"

#include <qimen/constants/names.h>
#include <qimen/content/data.h>

namespace yinpanqimen {
namespace {

std::vector<std::string> split_paragraphs(std::string_view text) {
    std::vector<std::string> result;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t end = text.find('\n', start);
        const std::string_view line = text.substr(
            start, end == std::string_view::npos ? std::string_view::npos
                                                 : end - start);
        if (!line.empty()) {
            result.emplace_back(line);
        }
        if (end == std::string_view::npos) {
            break;
        }
        start = end + 1;
    }
    if (result.empty()) {
        result.emplace_back("暂无释义");
    }
    return result;
}

TermEntry from_tip(std::string title, const qimen::content::TermTip &tip) {
    TermEntry entry;
    entry.title = std::move(title);
    if (!tip.c.empty()) {
        entry.paragraphs.push_back(tip.c);
    }
    if (!tip.q.empty()) {
        entry.paragraphs.push_back(tip.q);
    }
    if (!tip.jx.empty()) {
        entry.paragraphs.push_back("吉凶：" + tip.jx);
    }
    if (!tip.g.empty()) {
        entry.paragraphs.push_back(tip.g);
    }
    if (entry.paragraphs.empty()) {
        entry.paragraphs.push_back("暂无释义");
    }
    return entry;
}

} // namespace

std::optional<TermEntry> QimenTermSource::lookup(std::string_view key) {
    const std::size_t colon = key.find(':');
    if (colon == std::string_view::npos) {
        return std::nullopt;
    }
    const std::string_view kind = key.substr(0, colon);
    const std::string_view name = key.substr(colon + 1);
    if (name.empty()) {
        return std::nullopt;
    }

    // 表的键是显示名：八神 / 九星 / 八门要先把简称换成全名再查。
    const auto from_text_map =
        [](const qimen::content::ContentMap<std::string> &map,
           const std::string &lookup_key, std::string title) {
        const auto found = map.find(lookup_key);
        if (found == map.end()) {
            return std::optional<TermEntry>{};
        }
        return std::optional<TermEntry>{
            TermEntry{std::move(title), split_paragraphs(found->second)}};
    };

    if (kind == "shen") {
        const std::string full(qimen::names::deity_full_name(name));
        return from_text_map(qimen::content::shen_full(), full, full);
    }
    if (kind == "xing") {
        const std::string full(qimen::names::star_full_name(name));
        return from_text_map(qimen::content::xing_full(), full, full);
    }
    if (kind == "men") {
        const std::string full(qimen::names::gate_full_name(name));
        return from_text_map(qimen::content::men_full(), full, full);
    }
    if (kind == "gan") {
        const std::string stem(name);
        return from_text_map(qimen::content::gan_full(), stem, stem);
    }
    if (kind == "gong") {
        const auto found = qimen::content::gong_full().find(name);
        if (found == qimen::content::gong_full().end()) {
            return std::nullopt;
        }
        TermEntry entry;
        entry.title = found->second.name + " · " + found->second.wx;
        entry.paragraphs = split_paragraphs(found->second.text);
        return entry;
    }
    if (kind == "stage") {
        const auto found = qimen::content::zhang_sheng_tips().find(name);
        if (found == qimen::content::zhang_sheng_tips().end()) {
            return std::nullopt;
        }
        return from_tip(std::string(name), found->second);
    }
    return std::nullopt;
}

} // namespace yinpanqimen
