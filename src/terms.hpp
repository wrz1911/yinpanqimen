#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace yinpanqimen {

// 术语释义：前端只发 key，内容由后端给。
struct TermEntry {
    std::string title;
    std::vector<std::string> paragraphs;
};

// key 形如：
//   "shen:符"   八神（简称）      "xing:任"  九星（简称）
//   "men:杜"    八门（简称）      "gan:己"   天干
//   "gong:4"    宫位              "stage:旺衰" 十二长生
class TermSource {
public:
    virtual ~TermSource() = default;

    virtual std::optional<TermEntry> lookup(std::string_view key) = 0;
};

class QimenTermSource final : public TermSource {
public:
    std::optional<TermEntry> lookup(std::string_view key) override;
};

} // namespace yinpanqimen
