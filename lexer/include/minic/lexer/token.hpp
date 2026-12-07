#pragma once

#include <cstddef>
#include <string>

namespace minic {

struct Token {
    std::string kind;
    std::string lexeme;
    std::size_t line = 1;
    std::size_t column = 1;
    // 声明 kind、lexeme、line、column
};

}  // namespace minic