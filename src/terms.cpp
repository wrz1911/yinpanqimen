#include "terms.hpp"

#include <fstream>
#include <sstream>

#include <qimen/constants/names.h>
#include <qimen/content/data.h>
#include <qimen/content/detail_formatter.h>

#ifndef YINPANQIMEN_HELP_DIR
#define YINPANQIMEN_HELP_DIR "assets/help"
#endif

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

std::vector<TermBlock> blocks_from_text(std::string_view text) {
    std::vector<TermBlock> result;
    if (text.empty()) {
        return result;
    }
    for (const qimen::content::DetailBlock &block :
         qimen::content::format_detail(text)) {
        TermBlock out;
        switch (block.kind) {
        case qimen::content::DetailBlockKind::Gap:
            out.kind = TermBlockKind::gap;
            out.height = block.height;
            break;
        case qimen::content::DetailBlockKind::Numbered:
            out.kind = TermBlockKind::numbered;
            out.number = block.number;
            out.title = block.title;
            out.description = block.description;
            break;
        case qimen::content::DetailBlockKind::Paragraph:
            out.kind = TermBlockKind::paragraph;
            out.indent = block.indent;
            for (const qimen::content::DetailSpan &span : block.spans) {
                out.spans.push_back(
                    TermSpan{.text = span.text, .bold = span.bold});
            }
            break;
        }
        result.push_back(std::move(out));
    }
    return result;
}

TermEntry from_text(std::string title, std::string_view text) {
    TermEntry entry;
    entry.title = std::move(title);
    entry.paragraphs = split_paragraphs(text);
    entry.blocks = blocks_from_text(text);
    return entry;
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
            from_text(std::move(title), found->second)};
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
        return from_text(found->second.name + " · " + found->second.wx,
                         found->second.text);
    }
    if (kind == "geju") {
        const std::string geju(name);
        const auto found = qimen::content::ge_ju81().find(geju);
        if (found == qimen::content::ge_ju81().end()) {
            return std::nullopt;
        }
        return from_text("格局 · " + geju, found->second);
    }
    if (kind == "shi_shen") {
        const std::string full(qimen::names::ten_god_full(name));
        const auto found = qimen::content::shi_shen_tips().find(full);
        if (found == qimen::content::shi_shen_tips().end()) {
            return std::nullopt;
        }
        return from_tip(full, found->second);
    }
    if (kind == "na_yin") {
        const std::string key(name);
        const auto found = qimen::content::na_yin_tips().find(key);
        if (found == qimen::content::na_yin_tips().end()) {
            return std::nullopt;
        }
        return from_tip(key, found->second);
    }
    if (kind == "shen_sha") {
        const std::string resolved(
            qimen::content::resolve_shen_sha_key(name));
        const auto found = qimen::content::shen_sha_tips().find(resolved);
        if (found == qimen::content::shen_sha_tips().end()) {
            return std::nullopt;
        }
        return from_tip(resolved, found->second);
    }
    if (kind == "wu_cheng") {
        const std::size_t separator = name.find(':');
        if (separator == std::string_view::npos) {
            return std::nullopt;
        }
        const std::string_view table = name.substr(0, separator);
        const std::string lookup_key(name.substr(separator + 1));
        const auto from_map =
            [&lookup_key](const qimen::content::ContentMap<std::string>
                              &map) -> std::optional<TermEntry> {
            const auto found = map.find(lookup_key);
            if (found == map.end()) {
                return std::nullopt;
            }
            return from_text(lookup_key, found->second);
        };
        if (table == "shen") {
            return from_map(qimen::content::wu_cheng_shen());
        }
        if (table == "xing") {
            return from_map(qimen::content::wu_cheng_xing());
        }
        if (table == "men") {
            return from_map(qimen::content::wu_cheng_men());
        }
        if (table == "gan_ke_ying") {
            return from_map(qimen::content::wu_cheng_gan_ke_ying());
        }
        if (table == "san_qi") {
            return from_map(qimen::content::wu_cheng_san_qi());
        }
        return std::nullopt;
    }
    if (kind == "help") {
        // 帮助文本：assets/help/<name>.txt，# 一级标题，## 小节。
        std::ifstream file(std::string(YINPANQIMEN_HELP_DIR) + "/" +
                           std::string(name) + ".txt");
        if (!file) {
            return std::nullopt;
        }
        TermEntry entry;
        std::string plain;
        std::string line;
        while (std::getline(file, line)) {
            if (line.empty()) {
                continue;
            }
            if (line.starts_with("## ")) {
                entry.paragraphs.push_back("【" + line.substr(3) + "】");
                plain += line.substr(3) + "\n";
            } else if (line.starts_with("# ")) {
                entry.title = line.substr(2);
            } else if (line.starts_with("//")) {
                continue; // 来源注释
            } else {
                entry.paragraphs.push_back(line);
                plain += line + "\n";
            }
        }
        if (entry.title.empty()) {
            entry.title = std::string(name);
        }
        entry.blocks = blocks_from_text(plain);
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
