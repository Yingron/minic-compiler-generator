#include "dfa.hpp"

#include <set>
#include <utility>

namespace minic {
namespace {

using StateSet = std::set<std::size_t>;

StateSet epsilon_closure(const RulesNfa& nfa, StateSet states) {
    std::vector<std::size_t> pending(states.begin(), states.end());
    while (!pending.empty()) {
        const auto state = pending.back();
        pending.pop_back();
        for (const auto& edge : nfa.transitions[state]) {
            if (!edge.symbol && states.insert(edge.target).second) {
                pending.push_back(edge.target);
            }
        }
    }
    return states;
}

std::optional<std::size_t> accepting_rule(const RulesNfa& nfa, const StateSet& states) {
    std::optional<std::size_t> first;
    for (const auto state : states) {
        const auto rule = nfa.accepting_rules[state];
        if (rule && (!first || *rule < *first)) {
            first = rule;
        }
    }
    return first;
}

}  // namespace

Dfa build_dfa(const RulesNfa& nfa) {
    Dfa dfa{};
    std::vector<StateSet> subsets{epsilon_closure(nfa, {nfa.start})};
    std::map<StateSet, std::size_t> state_ids{{subsets.front(), dfa.start}};

    // subsets 同时充当待处理队列。新发现的集合会追加到末尾。
    for (std::size_t state = 0; state < subsets.size(); ++state) {
        dfa.accepting_rules.push_back(accepting_rule(nfa, subsets[state]));

        // 把同一字符的所有字符边目标合在一起，即对当前集合做 move。
        std::map<char, StateSet> destinations;
        for (const auto member : subsets[state]) {
            for (const auto& edge : nfa.transitions[member]) {
                if (edge.symbol) {
                    destinations[*edge.symbol].insert(edge.target);
                }
            }
        }

        dfa.transitions.emplace_back();
        for (auto& [symbol, targets] : destinations) {
            auto next = epsilon_closure(nfa, std::move(targets));
            const auto [entry, inserted] = state_ids.try_emplace(next, subsets.size());
            if (inserted) {
                subsets.push_back(std::move(next));
            }
            dfa.transitions.back().emplace(symbol, entry->second);
        }
    }
    return dfa;
}

}  // namespace minic
