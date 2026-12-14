#include "dfa.hpp"
#include "rule_reader.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

std::optional<std::size_t> match(const minic::Dfa& dfa, std::string_view input) {
    auto state = dfa.start;
    for (char symbol : input) {
        const auto& row = dfa.transitions[state];
        const auto edge = row.find(symbol);
        if (edge == row.end()) {
            return std::nullopt;
        }
        state = edge->second;
    }
    return dfa.accepting_rules[state];
}

// 同时遍历两个 DFA。用 nullopt 表示已经进入隐含陷阱状态。
bool equivalent(const minic::Dfa& left, const minic::Dfa& right) {
    using State = std::optional<std::size_t>;
    using StatePair = std::pair<State, State>;
    const auto advance = [](const minic::Dfa& dfa, State state, char symbol) -> State {
        if (!state) {
            return std::nullopt;
        }
        const auto& row = dfa.transitions[*state];
        const auto edge = row.find(symbol);
        if (edge == row.end()) {
            return std::nullopt;
        }
        return edge->second;
    };
    std::set<char> alphabet;
    for (const auto* dfa : {&left, &right}) {
        for (const auto& row : dfa->transitions) {
            for (const auto& edge : row) {
                alphabet.insert(edge.first);
            }
        }
    }

    std::vector<StatePair> pending{{left.start, right.start}};
    std::set<StatePair> visited{pending.front()};
    for (std::size_t index = 0; index < pending.size(); ++index) {
        const auto [a, b] = pending[index];
        const auto left_rule = a ? left.accepting_rules[*a] : std::nullopt;
        const auto right_rule = b ? right.accepting_rules[*b] : std::nullopt;
        if (left_rule != right_rule) {
            return false;
        }
        for (char symbol : alphabet) {
            const StatePair next{advance(left, a, symbol), advance(right, b, symbol)};
            if (visited.insert(next).second) {
                pending.push_back(next);
            }
        }
    }
    return true;
}

bool check_minimization() {
    // 1、2 经 x 接受同一规则，可以合并。3 经 x 接受另一规则，应保留。
    // 6 是显式陷阱，7 从初态不可达。初态编号为 8。
    const minic::Dfa example{
        {
            {}, {{'x', 4}}, {{'x', 4}}, {{'x', 5}}, {}, {},
            {{'z', 6}}, {}, {{'a', 1}, {'b', 2}, {'c', 3}, {'z', 6}}
        },
        8,
        {std::nullopt, std::nullopt, std::nullopt, std::nullopt,
         0, 1, std::nullopt, 2, std::nullopt}
    };
    const auto minimal = minic::minimize_dfa(example);
    if (minimal.transitions.size() != 5 || !equivalent(example, minimal) ||
        match(minimal, "ax") != 0 || match(minimal, "cx") != 1) {
        return false;
    }

    const minic::Dfa rejects_all{{{{'a', 0}}}, 0, {std::nullopt}};
    const auto minimal_empty = minic::minimize_dfa(rejects_all);
    return minimal_empty.transitions.size() == 1 && equivalent(rejects_all, minimal_empty);
}

}  // namespace

int main() {
    std::ifstream file("minic.lex", std::ios::binary);
    if (!file) {
        std::cerr << "Cannot open minic.lex\n";
        return 1;
    }
    const std::string text{std::istreambuf_iterator<char>{file}, {}};
    const auto rules = minic::read_rules(text);
    const auto dfa = minic::build_dfa(minic::build_rules_nfa(rules));

    const std::vector<std::string_view> examples{
        "int", "if", "else", "while", "read", "write", "intx", "007",
        "+", "-", "*", "/", "==", "!=", "<=", ">=", "<", ">", "=", ";", ",",
        "(", ")", "{", "}", " \t\r\n"
    };
    if (rules.size() != examples.size()) {
        std::cerr << "Unexpected rule count\n";
        return 1;
    }
    for (std::size_t index = 0; index < examples.size(); ++index) {
        if (match(dfa, examples[index]) != index) {
            std::cerr << "Incorrect DFA match for rule " << rules[index].kind << '\n';
            return 1;
        }
    }
    if (match(dfa, "") || match(dfa, "!") || match(dfa, "12x") || match(dfa, "@")) {
        std::cerr << "Unexpected accepting state\n";
        return 1;
    }
    const auto minimal = minic::minimize_dfa(dfa);
    if (minimal.transitions.size() >= dfa.transitions.size() ||
        !equivalent(dfa, minimal) || !check_minimization()) {
        std::cerr << "DFA minimization failed\n";
        return 1;
    }
    std::cout << "MiniC DFA states: " << dfa.transitions.size()
              << " -> " << minimal.transitions.size() << '\n';
}
