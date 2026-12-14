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

Dfa minimize_dfa(const Dfa& dfa) {
    const auto sink = dfa.transitions.size();
    std::set<char> alphabet;
    for (const auto& row : dfa.transitions) {
        for (const auto& edge : row) {
            alphabet.insert(edge.first);
        }
    }

    // 划分时把缺失的转移视为进入同一个不接受的陷阱状态。
    const auto target = [&](std::size_t state, char symbol) {
        if (state == sink) {
            return sink;
        }
        const auto& row = dfa.transitions[state];
        const auto edge = row.find(symbol);
        return edge == row.end() ? sink : edge->second;
    };

    std::vector<std::size_t> groups(sink + 1);
    std::map<std::optional<std::size_t>, std::size_t> output_groups;
    for (std::size_t state = 0; state < groups.size(); ++state) {
        const auto rule = state == sink ? std::nullopt : dfa.accepting_rules[state];
        groups[state] = output_groups.try_emplace(rule, output_groups.size()).first->second;
    }

    // 保留当前组号，再按每个字符的目标组号细分，直到划分稳定。
    while (true) {
        std::map<std::vector<std::size_t>, std::size_t> signatures;
        std::vector<std::size_t> next(groups.size());
        for (std::size_t state = 0; state < groups.size(); ++state) {
            std::vector<std::size_t> signature{groups[state]};
            for (char symbol : alphabet) {
                signature.push_back(groups[target(state, symbol)]);
            }
            next[state] = signatures.try_emplace(signature, signatures.size()).first->second;
        }
        if (next == groups) {
            break;
        }
        groups = std::move(next);
    }

    const auto sink_group = groups[sink];
    const auto start_group = groups[dfa.start];
    if (start_group == sink_group) {
        return {{{}}, 0, {std::nullopt}};
    }

    std::vector<std::size_t> representatives(groups.size());
    for (std::size_t state = 0; state < sink; ++state) {
        representatives[groups[state]] = state;
    }

    // 从初始组给可达组重新编号。输出保留稀疏转移，省略陷阱组。
    Dfa result{};
    std::vector<std::optional<std::size_t>> state_ids(groups.size());
    std::vector<std::size_t> reachable{start_group};
    state_ids[start_group] = result.start;
    for (std::size_t index = 0; index < reachable.size(); ++index) {
        const auto representative = representatives[reachable[index]];
        result.accepting_rules.push_back(dfa.accepting_rules[representative]);
        auto& row = result.transitions.emplace_back();
        for (const auto& [symbol, destination] : dfa.transitions[representative]) {
            const auto group = groups[destination];
            if (group == sink_group) {
                continue;
            }
            if (!state_ids[group]) {
                state_ids[group] = reachable.size();
                reachable.push_back(group);
            }
            row.emplace(symbol, *state_ids[group]);
        }
    }
    return result;
}

}  // namespace minic
