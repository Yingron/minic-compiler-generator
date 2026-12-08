#pragma once

#include "minic/parsergen/parse_table.hpp"

namespace minic::parsergen {

inline constexpr std::string_view end_of_input = "EOF";

struct Grammar {
    std::map<ProductionId, Production> productions;
    std::map<std::string, std::vector<ProductionId>> by_lhs;
};

Grammar read_grammar(std::string_view text);

}  // namespace minic::parsergen
