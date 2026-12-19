#pragma once

#include "minic/lexer/token.hpp"

#include <ostream>
#include <string_view>
#include <vector>

namespace minic {

inline void write_json_string(std::ostream& out, std::string_view text) {
    constexpr char hex[] = "0123456789abcdef";
    out << '"';
    for (unsigned char c : text) {
        if (c == '"' || c == '\\') {
            out << '\\' << c;
        } else if (c < 0x20) {
            out << "\\u00" << hex[c >> 4] << hex[c & 15];
        } else {
            out << c;
        }
    }
    out << '"';
}

inline void write_tokens_json(std::ostream& out, const std::vector<Token>& tokens) {
    out << "[\n";
    bool first = true;
    for (const auto& token : tokens) {
        if (!first) out << ",\n";
        first = false;
        out << "  {\"kind\": ";
        write_json_string(out, token.kind);
        out << ", \"lexeme\": ";
        write_json_string(out, token.lexeme);
        out << ", \"line\": " << token.line << ", \"column\": " << token.column << "}";
    }
    out << "\n]\n";
}

}  // namespace minic
