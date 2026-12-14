#pragma once

#include "rule_reader.hpp"

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace minic {

struct NfaTransition //表示一条边
{
    std::size_t target;//状态编号
    std::optional<char> symbol;  // nullopt 表示 ε 边。
};

struct NfaFragment //记录图的入口出口
{
    std::size_t start;
    std::size_t end;
};

using NfaTransitions = std::vector<std::vector<NfaTransition>>;//所有状态的出边

struct Nfa 
{
    NfaTransitions transitions;
    NfaFragment fragment;
};

struct RulesNfa 
{
    NfaTransitions transitions;
    std::size_t start;
    // 按状态编号索引。值为 rules 中的下标，越小优先级越高
    std::vector<std::optional<std::size_t>> accepting_rules;
};

// 将非空字面字符序列构造成 NFA
Nfa build_literal_nfa(std::string_view literal);

// 按规则文件顺序合并各规则的 NFA，并检查规则不能匹配空串
RulesNfa build_rules_nfa(const std::vector<Rule>& rules);

}  // namespace minic
