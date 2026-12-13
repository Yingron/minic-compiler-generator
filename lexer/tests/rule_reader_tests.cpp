#include "rule_reader.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

int main() {
    std::ifstream file("minic.lex", std::ios::binary);
    if (!file) {
        std::cerr << "Cannot open minic.lex\n";
        return 1;
    }
    const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    const auto rules = minic::read_rules(text);
    if (rules.size() != 26 || rules.front().kind != "int" || rules.front().skip ||
        rules.back().kind != "WS" || !rules.back().skip || rules.back().pattern != R"([ \t\r\n]+)") {
        std::cerr << "Unexpected rule count, order, mode or whitespace pattern\n";
        return 1;
    }

    const auto sample = minic::read_rules("\xEF\xBB\xBF" "X\temit\tx\r\n\r\nY\tskip\ty\r\n");
    if (sample.size() != 2 || sample[0].kind != "X" || sample[1].line != 3 || sample[1].pattern != "y") {
        std::cerr << "Incorrect BOM, CRLF or blank line handling\n";
        return 1;
    }

    try {
        minic::read_rules("X\tinvalid\tx");
    } catch (const std::runtime_error&) {
        return 0;
    }
    std::cerr << "Invalid rule mode was accepted\n";
    return 1;
}
