#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace yinpanqimen {

// 术语释义：前端只发 key，内容由后端给。
struct TermSpan {
    std::string text;
    bool bold = false;
};

enum class TermBlockKind : unsigned char {
    paragraph,
    numbered,
    gap,
};

struct TermBlock {
    TermBlockKind kind = TermBlockKind::paragraph;
    std::vector<TermSpan> spans;
    bool indent = true;
    std::string number;
    std::string title;
    std::string description;
    double height = 6.0;
};

struct TermEntry {
    std::string title;
    std::vector<std::string> paragraphs;
    // 可选的详解结构（编号 / 段落 / 间隔）；为空时前端按 paragraphs 渲染。
    std::vector<TermBlock> blocks;
};

// key 形如：
//   "shen:符"   八神（简称）      "xing:任"  九星（简称）
//   "men:杜"    八门（简称）      "gan:己"   天干
//   "gong:4"    宫位              "stage:旺衰" 十二长生
//   "geju:乙丙" 八十一格局        "shi_shen:食神" 十神
//   "na_yin:海中金" 纳音          "shen_sha:天乙贵人" 神煞
//   "wu_cheng:<table>:<name>" 五行成象（table: shen/xing/men/gan_ke_ying/san_qi）
//   "help:<name>" 帮助文本（xuannv / jinkou）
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
