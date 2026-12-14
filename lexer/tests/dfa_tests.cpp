#include "dfa.hpp"
#include "rule_reader.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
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
}
