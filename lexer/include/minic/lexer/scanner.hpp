#pragma once

#include "minic/lexer/token.hpp"

#include <string_view>
#include <vector>

namespace minic {

class Scanner {
public:
    std::vector<Token> scan(std::string_view source) const;
};

Scanner generate_lexer(std::string_view rules);

}  // namespace minic