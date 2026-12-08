#include "grammar.hpp"

#include <charconv>
#include <set>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace minic::parsergen {
namespace {

[[noreturn]] void grammar_error(std::size_t line, const std::string& message) {
    throw std::runtime_error("grammar line " + std::to_string(line) + ": " + message);
}

std::vector<std::string> split_fields(const std::string& line) {
    std::istringstream input(line);
    std::vector<std::string> fields;
    std::string field;
    while (input >> field) {
        fields.push_back(std::move(field));
    }
    return fields;
}

bool is_symbol(std::string_view text) {
    return text != "->" && text != "%start" && text != "%empty" && text != end_of_input;
}

ProductionId read_id(std::string_view text, std::size_t line) {
    ProductionId id = 0;
    const char* end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, id);
    if (result.ec != std::errc{} || result.ptr != end || id == 0) {
        grammar_error(line, "expected a positive production ID; 0 is reserved");
    }
    return id;
}

}  // namespace

Grammar read_grammar(std::string_view text) {
    constexpr std::string_view utf8_bom = "\xEF\xBB\xBF";
    if (text.substr(0, utf8_bom.size()) == utf8_bom) {
        text.remove_prefix(utf8_bom.size());
    }

    Grammar grammar;
    std::string start;
    std::size_t start_line = 0;
    std::set<std::string> symbols;
    std::istringstream input{std::string(text)};
    std::string line;
    std::size_t line_number = 0;
    while (std::getline(input, line)) {
        ++line_number;
        const auto fields = split_fields(line);
        if (fields.empty() || fields.front().front() == '#') {
            continue;
        }
        if (fields.front() == "%start") {
            if (fields.size() != 2 || !is_symbol(fields[1])) {
                grammar_error(line_number, "expected %start followed by one nonterminal");
            }
            if (!start.empty()) {
                grammar_error(line_number, "duplicate %start declaration");
            }
            start = fields[1];
            start_line = line_number;
            continue;
        }
        if (fields.size() < 4 || fields[2] != "->" || !is_symbol(fields[1])) {
            grammar_error(line_number, "expected ID LHS -> RHS (use %empty for an empty RHS)");
        }

        const ProductionId id = read_id(fields.front(), line_number);
        Production production{id, fields[1], {}};
        if (fields.size() != 4 || fields[3] != "%empty") {
            for (auto it = fields.begin() + 3; it != fields.end(); ++it) {
                if (!is_symbol(*it)) {
                    grammar_error(line_number, "reserved symbol '" + *it + "' in RHS");
                }
                production.rhs.push_back(*it);
            }
        }

        symbols.insert(production.lhs);
        symbols.insert(production.rhs.begin(), production.rhs.end());
        if (!grammar.productions.emplace(id, std::move(production)).second) {
            grammar_error(line_number, "duplicate production ID " + std::to_string(id));
        }
        grammar.by_lhs[fields[1]].push_back(id);
    }
    if (start.empty()) {
        throw std::runtime_error("grammar is missing a %start declaration");
    }
    if (grammar.by_lhs.count(start) == 0) {
        grammar_error(start_line, "start symbol '" + start + "' has no productions");
    }

    // Choose a fresh name even when the grammar already uses S' as a symbol.
    std::string augmented = start + "'";
    while (symbols.count(augmented) != 0) {
        augmented += '\'';
    }
    grammar.productions.emplace(0, Production{0, augmented, {start}});
    grammar.by_lhs[augmented].push_back(0);
    return grammar;
}

}  // namespace minic::parsergen
