#include "rule_reader.hpp"
#include <sstream>
#include <stdexcept>
namespace minic {

std::vector<Rule> read_rules(std::string_view text) {
    constexpr std::string_view utf8_bom = "\xEF\xBB\xBF";
    if (text.substr(0, utf8_bom.size()) == utf8_bom) {
        text.remove_prefix(utf8_bom.size());
    }

    std::vector<Rule> rules;
    std::istringstream input{std::string{text}};
    std::string line;
    std::size_t line_number = 0;

    while (std::getline(input, line)) //逐行读取，记录文件行号
    {
        ++line_number;

        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) {
            continue;
        }

        const auto first_tab = line.find('\t');//查找第一个tab
        if (first_tab == std::string::npos){
            throw std::runtime_error(
                "规则文件第 " + std::to_string(line_number) +
                " 行：每条规则应包含三个字段，并用两个 Tab 分隔");
        }

        const auto second_tab = line.find('\t', first_tab + 1);//从第一个tab下位找第二个
        if (second_tab == std::string::npos ||
            line.find('\t', second_tab + 1) != std::string::npos) {
            throw std::runtime_error(
                "规则文件第 " + std::to_string(line_number) +
                " 行：每条规则应包含三个字段，并用两个 Tab 分隔");
        }

        const auto kind = line.substr(0, first_tab);//提取字段
        const auto mode = line.substr(first_tab + 1, second_tab - first_tab - 1);
        const auto pattern = line.substr(second_tab + 1);

        if (kind.empty() || mode.empty() || pattern.empty()) {
            throw std::runtime_error(
                "规则文件第 " + std::to_string(line_number) +
                " 行：Token 类别、处理方式和正则表达式均不能为空");
        }

        if (mode != "emit" && mode != "skip") //检查字段合法性
        {
            throw std::runtime_error(
                "规则文件第 " + std::to_string(line_number) +
                " 行：处理方式应为 emit 或 skip，实际为「" + mode + "」");
        }

        rules.push_back(Rule{kind, mode == "skip", pattern, line_number});//将四个值按顺序装填
    }

    return rules;
}

}  // namespace minic