#include "nfa.hpp"

#include <stdexcept>
#include <string>

namespace minic {
namespace {

std::size_t add_state(NfaTransitions& transitions) {
    const auto state = transitions.size();
    transitions.emplace_back();
    return state;
}

void add_epsilon(NfaTransitions& transitions, std::size_t from, std::size_t to) {
    transitions[from].push_back({to, std::nullopt});
}

NfaFragment make_literal_fragment(NfaTransitions& transitions, char symbol) {
    const auto start = add_state(transitions);
    const auto end = add_state(transitions);
    transitions[start].push_back({end, symbol});//用字符边连接两个状态
    return {start, end};
}

NfaFragment concatenate(NfaTransitions& transitions, NfaFragment left, NfaFragment right) {
    add_epsilon(transitions, left.end, right.start);
    return {left.start, right.end};
}

struct ParsedFragment {
    NfaFragment states;
    bool nullable;
};

class RegexParser {
public:
    RegexParser(NfaTransitions& transitions, const Rule& rule)
        : transitions_(transitions), rule_(rule) {}

    NfaFragment parse() {
        const auto fragment = parse_choice();
        if (position_ != rule_.pattern.size()) {
            fail("出现多余的字符");
        }
        if (fragment.nullable) {
            fail("规则不能匹配空字符串");
        }
        return fragment.states;
    }

private:
    NfaTransitions& transitions_;
    const Rule& rule_;
    std::size_t position_ = 0;

    char peek() const {
        return position_ < rule_.pattern.size() ? rule_.pattern[position_] : '\0';
    }

    bool consume(char symbol) {
        if (peek() != symbol) {
            return false;
        }
        ++position_;
        return true;
    }

    [[noreturn]] void fail(const char* reason) const {
        throw std::runtime_error(
            "规则文件第 " + std::to_string(rule_.line) + " 行（" + rule_.kind +
            "），正则第 " + std::to_string(position_ + 1) + " 列：" + reason);
    }

    ParsedFragment parse_choice() {
        auto left = parse_sequence();
        while (consume('|')) {
            const auto right = parse_sequence();
            const auto start = add_state(transitions_);
            const auto end = add_state(transitions_);
            add_epsilon(transitions_, start, left.states.start);
            add_epsilon(transitions_, start, right.states.start);
            add_epsilon(transitions_, left.states.end, end);
            add_epsilon(transitions_, right.states.end, end);
            left = {{start, end}, left.nullable || right.nullable};
        }
        return left;
    }

    ParsedFragment parse_sequence() {
        auto sequence = parse_repetition();
        while (position_ < rule_.pattern.size() && peek() != ')' && peek() != '|') {
            const auto next = parse_repetition();
            sequence = {
                concatenate(transitions_, sequence.states, next.states),
                sequence.nullable && next.nullable
            };
        }
        return sequence;
    }

    ParsedFragment parse_repetition() {
        const auto atom = parse_atom();
        const char quantifier = peek();
        if (quantifier != '*' && quantifier != '+') {
            return atom;
        }
        ++position_;

        const auto start = add_state(transitions_);
        const auto end = add_state(transitions_);
        add_epsilon(transitions_, start, atom.states.start);
        add_epsilon(transitions_, atom.states.end, atom.states.start);
        add_epsilon(transitions_, atom.states.end, end);
        if (quantifier == '*') {
            add_epsilon(transitions_, start, end);
        }
        return {{start, end}, quantifier == '*' || atom.nullable};
    }

    ParsedFragment parse_atom() {
        if (consume('(')) {
            const auto group = parse_choice();
            if (!consume(')')) {
                fail("缺少右括号");
            }
            return group;
        }
        if (consume('[')) {
            return {parse_character_class(), false};
        }
        switch (peek()) {
        case ')':
        case ']':
        case '|':
        case '*':
        case '+':
            fail("此处需要字符、字符类或分组");
        default:
            return {make_literal_fragment(transitions_, read_character()), false};
        }
    }

    NfaFragment parse_character_class() {
        const auto start = add_state(transitions_);
        const auto end = add_state(transitions_);
        if (peek() == ']') {
            fail("字符类不能为空");
        }

        while (peek() != ']') {
            const auto first = static_cast<unsigned char>(read_character());
            auto last = first;
            if (peek() == '-' && position_ + 1 < rule_.pattern.size() &&
                rule_.pattern[position_ + 1] != ']') {
                ++position_;
                last = static_cast<unsigned char>(read_character());
                if (last < first) {
                    fail("字符范围的终点小于起点");
                }
            }
            for (int symbol = first; symbol <= last; ++symbol) {
                transitions_[start].push_back({end, static_cast<char>(symbol)});
            }
        }
        ++position_;
        return {start, end};
    }

    char read_character() {
        if (position_ == rule_.pattern.size()) {
            fail("正则意外结束");
        }
        if (!consume('\\')) {
            return rule_.pattern[position_++];
        }

        char escaped;
        switch (peek()) {
        case 't': escaped = '\t'; break;
        case 'r': escaped = '\r'; break;
        case 'n': escaped = '\n'; break;
        case '\\':
        case '(':
        case ')':
        case '[':
        case ']':
        case '|':
        case '*':
        case '+':
        case '-':
            escaped = peek();
            break;
        default:
            fail("不支持的转义");
        }
        ++position_;
        return escaped;
    }
};

}  // namespace

Nfa build_literal_nfa(std::string_view literal) {
    if (literal.empty()) {
        throw std::invalid_argument("字面规则不能为空");
    }

    Nfa nfa{};
    nfa.fragment = make_literal_fragment(nfa.transitions, literal.front());
    for (const char symbol : literal.substr(1)) {
        const auto next = make_literal_fragment(nfa.transitions, symbol);
        nfa.fragment = concatenate(nfa.transitions, nfa.fragment, next);
    }
    return nfa;
}

RulesNfa build_rules_nfa(const std::vector<Rule>& rules) {
    if (rules.empty()) {
        throw std::invalid_argument("规则文件至少需要一条词法规则");
    }

    RulesNfa nfa{};
    nfa.start = add_state(nfa.transitions);
    for (std::size_t rule_index = 0; rule_index < rules.size(); ++rule_index) {
        const auto fragment = RegexParser{nfa.transitions, rules[rule_index]}.parse();
        add_epsilon(nfa.transitions, nfa.start, fragment.start);
        nfa.accepting_rules.resize(nfa.transitions.size());
        nfa.accepting_rules[fragment.end] = rule_index;
    }
    return nfa;
}

}  // namespace minic
