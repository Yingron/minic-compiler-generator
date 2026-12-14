#pragma once

#include "minic/lexer/token.hpp"

#include <memory>
#include <string_view>
#include <vector>

namespace minic {

class Scanner {
public:
    std::vector<Token> scan(std::string_view source) const;

private:
    struct Data;
    explicit Scanner(std::shared_ptr<const Data> data);

    std::shared_ptr<const Data> data_;

    friend Scanner generate_lexer(std::string_view rules);
};

Scanner generate_lexer(std::string_view rules);

}  // namespace minic
