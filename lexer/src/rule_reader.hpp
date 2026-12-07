#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace minic {

struct Rule //定义规则结构
{
    std::string kind;
    bool skip;
    std::string pattern;
    std::size_t line;
};

std::vector<Rule> read_rules(std::string_view text);

}  // namespace minic
