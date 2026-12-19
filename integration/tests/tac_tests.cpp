#include "minic/integration/tac.hpp"
#include "minic/lexer/scanner.hpp"
#include "minic/parser/parser.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {

std::string read(const char* path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error(std::string("无法打开 ") + path);
    return {std::istreambuf_iterator<char>(in), {}};
}

void test_translation() {
    const auto scanner = minic::generate_lexer(read("lexer/rules/minic.lex"));
    const auto table = minic::generate_table(read("parsergen/grammar/minic.grammar"));
    auto check = [&](const std::string& source, const std::string& expected) {
        const auto ast = minic::parse(scanner.scan(source), table);
        const auto actual = minic::emit_tac(ast);
        if (actual != expected) {
            throw std::runtime_error(source + "\n期望\n" + expected + "实际\n" + actual);
        }
        if (minic::emit_tac(ast) != actual) {
            throw std::runtime_error("重复访问同一棵 AST 时输出发生变化");
        }
    };

    check("", "");
    check(" \t\r\n", "");
    check("int x; {}", "");
    check("int x = 1; write(x);", "x = 1\nwrite x\n");
    check("int intx = 007; write(intx);", "intx = 007\nwrite intx\n");
    check("int t1 = (1 + 2) * (9 / 3); t1 = t1 - 1; write(t1);",
          "%t1 = 1 + 2\n%t2 = 9 / 3\n%t3 = %t1 * %t2\nt1 = %t3\n"
          "%t4 = t1 - 1\nt1 = %t4\nwrite t1\n");
    check("write(10 - 3 - 2 * 2);",
          "%t1 = 10 - 3\n%t2 = 2 * 2\n%t3 = %t1 - %t2\nwrite %t3\n");
    for (const std::string op : {"==", "!=", "<", ">", "<=", ">="}) {
        check("int flag = x " + op + " 2; write(flag);",
              "%t1 = x " + op + " 2\nflag = %t1\nwrite flag\n");
    }
    check("int x = 1; { int x; read(x); x = x + 1; write(x); } write(x);",
          "x = 1\nread %v1\n%t1 = %v1 + 1\n%v1 = %t1\nwrite %v1\nwrite x\n");
    check("if (a) if (b) write(a); else write(b);",
          "ifz a goto L1\nifz b goto L2\nwrite a\ngoto L3\n"
          "L2:\nwrite b\nL3:\nL1:\n");
    check("while (x) { while (y) y = y-1; x = x-1; }",
          "L1:\nifz x goto L2\nL3:\nifz y goto L4\n%t1 = y - 1\ny = %t1\n"
          "goto L3\nL4:\n%t2 = x - 1\nx = %t2\ngoto L1\nL2:\n");
}

}  // namespace

int main() {
    try {
        test_translation();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
