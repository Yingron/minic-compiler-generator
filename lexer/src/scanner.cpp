#include "minic/lexer/scanner.hpp"

#include "dfa.hpp"
#include "rule_reader.hpp"

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace minic {
namespace {

bool is_utf8_continuation(char byte) {
    return (static_cast<unsigned char>(byte) & 0xC0) == 0x80;
}

struct SourcePosition {
    std::size_t line = 1;
    std::size_t column = 1;

    void advance(std::string_view source, std::size_t begin, std::size_t end) {
        for (auto offset = begin; offset < end; ++offset) {
            const char byte = source[offset];
            if (byte == '\r') {
                ++line;
                column = 1;
            } else if (byte == '\n') {
                // CR 和 LF 即使分属两个词素，也合计一次换行。
                if (offset == 0 || source[offset - 1] != '\r') {
                    ++line;
                }
                column = 1;
            } else if (!is_utf8_continuation(byte)) {
                ++column;
            }
        }
    }
};

std::string_view unrecognized_character(std::string_view source, std::size_t offset) {
    const auto first = static_cast<unsigned char>(source[offset]);
    std::size_t width = 1;
    if (first >= 0xC2 && first <= 0xDF) {
        width = 2;
    } else if (first >= 0xE0 && first <= 0xEF) {
        width = 3;
    } else if (first >= 0xF0 && first <= 0xF4) {
        width = 4;
    }
    std::size_t length = 1;
    while (length < width && length < source.size() - offset &&
           is_utf8_continuation(source[offset + length])) {
        ++length;
    }
    return source.substr(offset, length);
}

}  // namespace

struct Scanner::Data {
    Dfa dfa;
    std::vector<Rule> rules;
};

Scanner::Scanner(std::shared_ptr<const Data> data) : data_(std::move(data)) {}

Scanner generate_lexer(std::string_view rules) {
    auto parsed_rules = read_rules(rules);
    for (const auto& rule : parsed_rules) {
        if (!rule.skip && rule.kind == "EOF") {
            throw std::runtime_error("规则文件第 " + std::to_string(rule.line) +
                                     " 行：EOF 由扫描器生成，不能用作输出类别");
        }
    }
    auto dfa = minimize_dfa(build_dfa(build_rules_nfa(parsed_rules)));
    return Scanner{std::make_shared<Scanner::Data>(
        Scanner::Data{std::move(dfa), std::move(parsed_rules)})};
}

std::vector<Token> Scanner::scan(std::string_view source) const {
    if (!data_) {
        throw std::logic_error("扫描器未持有词法规则");
    }
    const auto& dfa = data_->dfa;
    std::vector<Token> tokens;
    SourcePosition position;

    for (std::size_t start = 0; start < source.size();) {
        auto state = dfa.start;
        auto cursor = start;
        auto accepted_end = start;
        std::optional<std::size_t> accepted_rule;

        // 记住最远的接受位置。读到无转移的字符后，从接受位置继续扫描。
        while (cursor < source.size()) {
            const auto& row = dfa.transitions[state];
            const auto edge = row.find(source[cursor]);
            if (edge == row.end()) {
                break;
            }
            state = edge->second;
            ++cursor;
            if (dfa.accepting_rules[state]) {
                accepted_rule = dfa.accepting_rules[state];
                accepted_end = cursor;
            }
        }

        if (!accepted_rule) {
            const auto lexeme = cursor == start
                ? unrecognized_character(source, start)
                : source.substr(start, cursor - start);
            const auto reason = cursor == source.size()
                ? "词素尚未完成，已到达 EOF"
                : "无法识别词素";
            throw std::runtime_error(
                "词法错误：第 " + std::to_string(position.line) + " 行第 " +
                std::to_string(position.column) + " 列，" + reason + "「" +
                std::string{lexeme} + "」");
        }

        const auto& rule = data_->rules[*accepted_rule];
        if (!rule.skip) {
            tokens.push_back({rule.kind, std::string{source.substr(start, accepted_end - start)},
                              position.line, position.column});
        }
        position.advance(source, start, accepted_end);
        start = accepted_end;
    }

    tokens.push_back({"EOF", "", position.line, position.column});
    return tokens;
}

}  // namespace minic
