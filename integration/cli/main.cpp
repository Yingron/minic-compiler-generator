#include "grammar_check.hpp"
#include "tokens_json.hpp"

#include "minic/integration/tac.hpp"
#include "minic/lexer/scanner.hpp"
#include "minic/parser/parser.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace {
namespace fs = std::filesystem;

// Windows 控制台可能使用 GBK 等代码页，直接写 Unicode，避免改变调用方的设置。
// 管道、文件重定向和其他平台仍使用 UTF-8，供 CTest 等工具读取。
void print_message(std::ostream& stream, const std::string& text) {
#ifdef _WIN32
    const HANDLE handle = GetStdHandle(&stream == &std::cerr ? STD_ERROR_HANDLE : STD_OUTPUT_HANDLE);
    DWORD mode;
    if (GetConsoleMode(handle, &mode)) {
        // UTF-16 码元数不会超过 UTF-8 字节数。
        std::wstring wide(text.size(), L'\0');
        const int size = static_cast<int>(text.size());
        const int count = MultiByteToWideChar(CP_UTF8, 0, text.data(), size, wide.data(), size);
        DWORD written;
        if (count > 0 && WriteConsoleW(handle, wide.data(), count, &written, nullptr)) {
            return;
        }
    }
#endif
    stream << text;
}

constexpr auto usage =
    "minic --lex <rules> --grammar <grammar> --source <source> --out <directory>\n"
    "  输出 tokens.json、ast.dot 和 ir.tac。请使用新的输出目录。\n";

struct Options {
    fs::path lex, grammar, source, out;
};

Options parse_options(const std::vector<fs::path>& args) {
    Options options;
    std::map<std::string, fs::path*> fields{
        {"--lex", &options.lex}, {"--grammar", &options.grammar},
        {"--source", &options.source}, {"--out", &options.out}};
    for (std::size_t i = 0; i < args.size(); i += 2) {
        const auto key = args[i].u8string();
        const auto it = fields.find(key);
        if (it == fields.end()) throw std::invalid_argument("未知选项 " + key);
        if (!it->second->empty()) throw std::invalid_argument("重复选项 " + key);
        if (i + 1 == args.size() || args[i + 1].empty() ||
            args[i + 1].u8string().compare(0, 2, "--") == 0) {
            throw std::invalid_argument("缺少路径 " + key);
        }
        *it->second = args[i + 1];
    }
    for (const auto& field : fields) {
        if (field.second->empty()) throw std::invalid_argument("缺少选项 " + field.first);
    }
    return options;
}

std::string read_text(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input || !fs::is_regular_file(path)) {
        throw std::runtime_error("无法打开输入文件");
    }
    std::string text{std::istreambuf_iterator<char>(input), {}};
    if (text.compare(0, 3, "\xef\xbb\xbf") == 0) {
        text.erase(0, 3);
    }
    return text;
}

void prepare_output(const fs::path& dir) {
    fs::create_directories(dir);
    // 只检查本次要写的三个文件，防止误覆盖输入或把旧的 IR 误认为本次结果。
    for (auto name : {"tokens.json", "ast.dot", "ir.tac"}) {
        if (fs::exists(fs::symlink_status(dir / name))) {
            throw std::runtime_error(std::string(name) + " 已存在，请改用新的输出目录");
        }
    }
}

template<class F>
auto stage(const char* name, const fs::path& path, F work) {
    try {
        return work();
    } catch (const minic::SyntaxError& error) {
        const auto suffix = error.token_kind() == "EOF" ? " (EOF)" : "";
        throw std::runtime_error(std::string(name) + " [" + path.u8string() + "] " +
                                 error.what() + suffix);
    } catch (const std::exception& error) {
        throw std::runtime_error(std::string(name) + " [" + path.u8string() + "] " + error.what());
    }
}

template<class F>
void write_file(const fs::path& path, F write) {
    stage("写入文件", path, [&] {
        std::ofstream out;
        out.exceptions(std::ios::failbit | std::ios::badbit);
        out.open(path, std::ios::binary);
        write(out);
        out.close();
    });
}

void compile(const Options& opt) {
    const auto scanner = stage("词法规则", opt.lex, [&] {
        return minic::generate_lexer(read_text(opt.lex));
    });
    const auto table = stage("文法建表", opt.grammar, [&] {
        auto result = minic::generate_table(read_text(opt.grammar));
        minic::check_ast_grammar(result);
        return result;
    });
    stage("输出目录", opt.out, [&] { prepare_output(opt.out); });

    const auto tokens = stage("词法分析", opt.source, [&] {
        return scanner.scan(read_text(opt.source));
    });
    write_file(opt.out / "tokens.json", [&](std::ostream& out) {
        minic::write_tokens_json(out, tokens);
    });

    const auto ast = stage("语法分析", opt.source, [&] {
        return minic::parse(tokens, table);
    });
    const auto dot = opt.out / "ast.dot";
    stage("导出 AST", dot, [&] { minic::write_dot(ast, dot); });

    const auto tac = stage("三地址代码生成", opt.source, [&] {
        return minic::emit_tac(ast);
    });
    write_file(opt.out / "ir.tac", [&](std::ostream& out) { out << tac; });
    print_message(std::cout, "编译成功，" + std::to_string(tokens.size()) +
                  " 个 Token（含 EOF），输出目录 " + opt.out.u8string() + "\n");
}

}  // namespace

// Windows 使用宽字符入口，避免中文路径经过本地代码页时丢失字符。
#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
    try {
        const std::vector<fs::path> args(argv + 1, argv + argc);
        if (args.size() == 1 && (args.front() == "--help" || args.front() == "-h")) {
            print_message(std::cout, usage);
            return 0;
        }
        compile(parse_options(args));
        return 0;
    } catch (const std::invalid_argument& error) {
        print_message(std::cerr, std::string("参数错误 ") + error.what() + "\n" + usage);
        return 2;
    } catch (const std::exception& error) {
        print_message(std::cerr, std::string(error.what()) + "\n");
        return 1;
    }
}
