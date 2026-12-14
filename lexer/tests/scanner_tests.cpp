#include "minic/lexer/scanner.hpp"

#include <cctype>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

std::string read_file(const char* path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw std::runtime_error(std::string{"Cannot open "} + path);
    }
    return {std::istreambuf_iterator<char>{file}, {}};
}

// 测试夹具里的字符串都是普通可打印文本。
std::string tokens_as_json(const std::vector<minic::Token>& tokens) {
    std::ostringstream json;
    json << '[';
    bool first = true;
    for (const auto& token : tokens) {
        if (!first) json << ',';
        first = false;
        json << "{\"kind\":" << std::quoted(token.kind)
             << ",\"lexeme\":" << std::quoted(token.lexeme)
             << ",\"line\":" << token.line
             << ",\"column\":" << token.column << '}';
    }
    json << ']';
    return json.str();
}

std::string compact_json(std::string_view text) {
    std::string result;
    bool in_string = false;
    bool escaped = false;
    for (char byte : text) {
        if (in_string || !std::isspace(static_cast<unsigned char>(byte))) {
            result += byte;
        }
        if (escaped) {
            escaped = false;
        } else if (in_string && byte == '\\') {
            escaped = true;
        } else if (byte == '"') {
            in_string = !in_string;
        }
    }
    return result;
}

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void require_error(const minic::Scanner& scanner, std::string_view source,
                   std::string_view position, std::string_view lexeme,
                   std::string_view reason) {
    try {
        scanner.scan(source);
    } catch (const std::runtime_error& error) {
        const std::string_view message{error.what()};
        require(message.find(position) != std::string_view::npos &&
                    message.find(lexeme) != std::string_view::npos &&
                    message.find(reason) != std::string_view::npos,
                error.what());
        return;
    }
    throw std::runtime_error("Expected a lexical error");
}

}  // namespace

int main() {
    // 工厂返回后，读取规则文件得到的临时字符串已经释放。
    const auto scanner = minic::generate_lexer(read_file("minic.lex"));
    const auto fixture = scanner.scan(read_file("../tests/decl.mc"));
    require(tokens_as_json(fixture) == compact_json(read_file("../tests/decl.expected.json")),
            "Unexpected tokens for decl.mc");

    const auto comparison = scanner.scan("write(1 <= 2);");
    require(comparison.size() == 8 && comparison[3].kind == "<=" &&
                comparison[3].lexeme == "<=" && comparison[3].column == 9,
            "Expected a single <= token");

    const auto positioned = scanner.scan("int\r\n\tintx");
    require(positioned.size() == 3 && positioned[0].kind == "int" &&
                positioned[1].kind == "IDENT" && positioned[1].line == 2 &&
                positioned[1].column == 2 && positioned[2].kind == "EOF" &&
                positioned[2].line == 2 && positioned[2].column == 6,
            "Incorrect CRLF, tab or EOF position");

    const auto empty = scanner.scan("");
    const auto whitespace = scanner.scan(" \r\n\t");
    require(empty.size() == 1 && empty.front().kind == "EOF" &&
                empty.front().lexeme.empty() && empty.front().line == 1 &&
                empty.front().column == 1, "Incorrect EOF for empty input");
    require(whitespace.size() == 1 && whitespace.front().kind == "EOF" &&
                whitespace.front().line == 2 && whitespace.front().column == 2,
            "Incorrect whitespace-only input");

    require_error(scanner, "int x = @;", "第 1 行第 9 列", "@", "无法识别词素");
    require_error(scanner, "\r\n\t!", "第 2 行第 2 列", "!", "EOF");

    // 第二条路径可以继续读 b，但到 EOF 时尚未接受。
    // 应回到最近的接受位置，输出 a 后再独立扫描 b。
    const auto fallback = minic::generate_lexer(
        "A\temit\ta\nABC\temit\tabc\nB\temit\tb").scan("ab");
    require(fallback.size() == 3 && fallback[0].kind == "A" &&
                fallback[1].kind == "B" && fallback[1].column == 2,
            "Scanner did not resume from the last accepting position");

    // 自定义规则把 CR、LF 拆成两条跳过规则，换行仍只计一次。
    const auto unicode = minic::generate_lexer(
        "WORD\temit\t中\nCR\tskip\t\\r\nLF\tskip\t\\n\nX\temit\tx");
    const auto columns = unicode.scan("中x\r\nx");
    require(columns.size() == 4 && columns[0].lexeme == "中" &&
                columns[1].column == 2 && columns[2].line == 2 &&
                columns[2].column == 1 && columns[3].column == 2,
            "Incorrect UTF-8 or split CRLF position");
    require_error(unicode, "中@", "第 1 行第 2 列", "@", "无法识别词素");
}
