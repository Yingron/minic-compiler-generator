#pragma once

#include "nfa.hpp"

#include <cstddef>
#include <map>
#include <optional>
#include <vector>

namespace minic {

struct Dfa {
    // 按 DFA 状态编号索引。字符缺少表项时，当前匹配无法继续。
    std::vector<std::map<char, std::size_t>> transitions;
    std::size_t start;
    // 值为原规则列表的下标。nullopt 表示该状态不接受。
    std::vector<std::optional<std::size_t>> accepting_rules;
};

Dfa build_dfa(const RulesNfa& nfa);
Dfa minimize_dfa(const Dfa& dfa);

}  // namespace minic
