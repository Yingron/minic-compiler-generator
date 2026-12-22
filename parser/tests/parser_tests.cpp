// parser 模块测试：手写 Token + B 的真实分析表，覆盖 SPEC §10 的 T1–T13。
// 风格与 parsergen 的测试一致：require(condition, 描述)，失败即抛异常。

#include "minic/parser/parser.hpp"

#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ast_matcher.hpp"
#include "token_builder.hpp"

namespace {

using namespace minic;
using minic::testing::same_ast;
using Builder = minic::testing::TokenBuilder;

// 与 parsergen/grammar/minic.grammar 同内容的文法文本（含首行注释）。
// 若 B 修改文法，此处与 SPEC §5 的映射表必须同步。
const char* kGrammar = R"GRAM(# Production IDs 1 to 37 follow the assignment appendix.
%start S

1 S -> Program
2 Program -> StatementList
3 StatementList -> Statement StatementList
4 StatementList -> %empty

5 Statement -> VarDecl
6 Statement -> AssignStmt
7 Statement -> IfStmt
8 Statement -> WhileStmt
9 Statement -> ReadStmt
10 Statement -> WriteStmt
11 Statement -> CompoundStmt

12 VarDecl -> int IDENT ;
13 VarDecl -> int IDENT = Expr ;
14 AssignStmt -> IDENT = Expr ;
15 CompoundStmt -> { StatementList }
16 IfStmt -> if ( Expr ) Statement
17 IfStmt -> if ( Expr ) Statement else Statement
18 WhileStmt -> while ( Expr ) Statement
19 ReadStmt -> read ( IDENT ) ;
20 WriteStmt -> write ( Expr ) ;

21 Expr -> RelExpr
22 RelExpr -> AddExpr < AddExpr
23 RelExpr -> AddExpr > AddExpr
24 RelExpr -> AddExpr == AddExpr
25 RelExpr -> AddExpr != AddExpr
26 RelExpr -> AddExpr <= AddExpr
27 RelExpr -> AddExpr >= AddExpr
28 RelExpr -> AddExpr
29 AddExpr -> AddExpr + Term
30 AddExpr -> AddExpr - Term
31 AddExpr -> Term
32 Term -> Term * Factor
33 Term -> Term / Factor
34 Term -> Factor
35 Factor -> IDENT
36 Factor -> NUMBER
37 Factor -> ( Expr )
)GRAM";

const ParseTable& table() {
    static const ParseTable the_table = generate_table(kGrammar);
    return the_table;
}

void require(bool condition, std::string_view description) {
    if (!condition) {
        throw std::runtime_error(std::string(description));
    }
}

// --- 轨迹辅助 ---------------------------------------------------------------

// 从轨迹动作串「归约 xxx(id)」中提取全部产生式编号。
std::vector<ProductionId> reduction_ids(const std::vector<ParseStep>& trace) {
    std::vector<ProductionId> ids;
    for (const ParseStep& step : trace) {
        if (step.action.rfind("归约", 0) != 0) {
            continue;
        }
        // 产生式文本本身可能含 '('（如 write ( Expr ) ），故取末尾的编号括号。
        const std::size_t open = step.action.find_last_of('(');
        const std::size_t close = step.action.find(')', open);
        require(open != std::string::npos && close != std::string::npos,
                "轨迹的归约动作缺少产生式编号");
        ids.push_back(static_cast<ProductionId>(
            std::stoul(step.action.substr(open + 1, close - open - 1))));
    }
    return ids;
}

// ids 是否按顺序包含 pattern 的全部编号（子序列）。
bool contains_in_order(const std::vector<ProductionId>& ids,
                       const std::vector<ProductionId>& pattern) {
    std::size_t k = 0;
    for (ProductionId id : ids) {
        if (k < pattern.size() && id == pattern[k]) {
            ++k;
        }
    }
    return k == pattern.size();
}

std::size_t count_words(const std::string& text) {
    std::size_t words = 0;
    bool in_word = false;
    for (char c : text) {
        if (c != ' ' && !in_word) {
            ++words;
            in_word = true;
        } else if (c == ' ') {
            in_word = false;
        }
    }
    return words;
}

// 每行轨迹满足不变式（SPEC §6.3）：内部栈 states.size() == symbols.size() + 1；
// 显示的符号栈前置了栈底 #，故显示词数与状态数相等。
void require_trace_invariants(const std::vector<ParseStep>& trace) {
    for (const ParseStep& step : trace) {
        require(count_words(step.state_stack) == count_words(step.symbol_stack),
                "轨迹违反不变式 states.size() == symbols.size() + 1（步骤 " +
                    std::to_string(step.step) + "）");
    }
}

// --- 用例 -------------------------------------------------------------------

// T1：首条交接用例（约定v1 §5）。归约序列含 30→13→20，EOF 接受，AST 逐字段一致。
void test_first_handshake() {
    Builder b;
    b.kw("int").id("x").sym("=").num("10").sym("-").num("3").sym(";");
    b.newline();
    b.kw("write").sym("(").id("x").sym(")").sym(";");
    const std::vector<Token> tokens = b.build();

    std::vector<ParseStep> trace;
    Ast ast = parse(tokens, table(), &trace);

    require(!trace.empty() && trace.back().action == "接受",
            "首条用例未在轨迹末尾接受");
    require(contains_in_order(reduction_ids(trace), {30, 13, 20}),
            "首条用例归约序列缺少 30→13→20");

    auto expected = testing::make_program(testing::stmts(
        testing::make_var_decl(
            "x", testing::make_binary("-", testing::make_integer("10"),
                                      testing::make_integer("3"))),
        testing::make_write(testing::make_ident("x"))));
    require(same_ast(ast.root(), *expected), "首条用例的 AST 与约定v1 预期不一致");
}

// T2：优先级与左结合。
void test_precedence() {
    Builder b;
    b.kw("write").sym("(").num("1").sym("+").num("2").sym("*").num("3").sym(")").sym(";");
    Ast ast = parse(b.build(), table());
    auto expected = testing::make_program(testing::stmts(testing::make_write(
        testing::make_binary("+", testing::make_integer("1"),
                             testing::make_binary("*", testing::make_integer("2"),
                                                  testing::make_integer("3"))))));
    require(same_ast(ast.root(), *expected), "1 + 2 * 3 的优先级不符合预期");

    Builder c;
    c.kw("write").sym("(").num("10").sym("-").num("3").sym("-").num("2").sym("*")
         .num("2").sym(")").sym(";");
    Ast ast2 = parse(c.build(), table());
    auto expected2 = testing::make_program(testing::stmts(testing::make_write(
        testing::make_binary("-", testing::make_binary("-", testing::make_integer("10"),
                                                       testing::make_integer("3")),
                             testing::make_binary("*", testing::make_integer("2"),
                                                  testing::make_integer("2"))))));
    require(same_ast(ast2.root(), *expected2), "10 - 3 - 2 * 2 应为 (10-3)-(2*2)");
}

// T3：空程序（仅 EOF）经 ε 归约得到空 Program。
void test_empty_program() {
    Builder b;
    Ast ast = parse(b.build(), table());
    auto expected = testing::make_program({});
    require(same_ast(ast.root(), *expected), "空程序应得到空 Program");
}

// T4：悬空 else 归最近的 if（内层带 else，外层 elseBranch 为空）。
void test_dangling_else() {
    Builder b;
    b.kw("if").sym("(").id("a").sym(")").kw("if").sym("(").id("b").sym(")")
         .kw("write").sym("(").id("a").sym(")").sym(";")
         .kw("else").kw("write").sym("(").id("b").sym(")").sym(";");
    Ast ast = parse(b.build(), table());
    auto expected = testing::make_program(testing::stmts(testing::make_if(
        testing::make_ident("a"),
        testing::make_if(testing::make_ident("b"),
                         testing::make_write(testing::make_ident("a")),
                         testing::make_write(testing::make_ident("b"))))));
    require(same_ast(ast.root(), *expected), "悬空 else 应归内层 if");
}

// T5：常规 If-Else 两分支齐全。
void test_if_else() {
    Builder b;
    b.kw("if").sym("(").id("a").sym(")").kw("write").sym("(").id("a").sym(")").sym(";")
         .kw("else").kw("write").sym("(").id("b").sym(")").sym(";");
    Ast ast = parse(b.build(), table());
    auto expected = testing::make_program(testing::stmts(testing::make_if(
        testing::make_ident("a"), testing::make_write(testing::make_ident("a")),
        testing::make_write(testing::make_ident("b")))));
    require(same_ast(ast.root(), *expected), "If-Else 结构不符合预期");
}

// T6：While + 复合语句（演示用例之一）。
void test_while_block() {
    Builder b;
    b.kw("while").sym("(").id("x").sym(">").num("0").sym(")").sym("{")
         .id("x").sym("=").id("x").sym("-").num("1").sym(";").sym("}");
    Ast ast = parse(b.build(), table());
    auto expected = testing::make_program(testing::stmts(testing::make_while(
        testing::make_binary(">", testing::make_ident("x"), testing::make_integer("0")),
        testing::make_block(testing::stmts(testing::make_assign(
            "x", testing::make_binary("-", testing::make_ident("x"),
                                      testing::make_integer("1"))))))));
    require(same_ast(ast.root(), *expected), "While+Block 结构不符合预期");
}

// T7：无初值声明与输入语句（init 为空指针）。
void test_var_decl_and_read() {
    Builder b;
    b.kw("int").id("x").sym(";").kw("read").sym("(").id("x").sym(")").sym(";");
    Ast ast = parse(b.build(), table());
    auto expected = testing::make_program(
        testing::stmts(testing::make_var_decl("x"), testing::make_read("x")));
    require(same_ast(ast.root(), *expected), "VarDecl/Read 结构不符合预期");
}

// T8：报错四件套——位置、出错 Token 类别与中文原因（SPEC §7.2 表）。
// 输入均按真实源文本布局（含空格）用 at() 显式定位。
void test_syntax_errors() {
    // int a,b; → ',' 处报错
    Builder b;
    b.at(1, 1).kw("int").at(1, 5).id("a").at(1, 6).sym(",").at(1, 7).id("b")
         .at(1, 8).sym(";");
    try {
        parse(b.build(), table());
        require(false, "int a,b; 应报语法错误");
    } catch (const SyntaxError& e) {
        require(e.line() == 1 && e.column() == 6,
                "int a,b; 应在第 1 行第 6 列报错（实际：" + std::string(e.what()) + "）");
        require(e.token_kind() == ",", "int a,b; 应在 ',' 上报错");
        require(std::string(e.what()).find("期望") != std::string::npos,
                "报错消息应包含期望集合");
    }

    // write(1 < 2 < 3); → 第二个 '<'（第 13 列）报错
    Builder c;
    c.at(1, 1).kw("write").at(1, 6).sym("(").at(1, 7).num("1").at(1, 9).sym("<")
         .at(1, 11).num("2").at(1, 13).sym("<").at(1, 15).num("3").at(1, 16)
         .sym(")").at(1, 17).sym(";");
    try {
        parse(c.build(), table());
        require(false, "write(1 < 2 < 3); 应报语法错误");
    } catch (const SyntaxError& e) {
        require(e.line() == 1 && e.column() == 13, "连续比较应在第 13 列报错");
        require(e.token_kind() == "<", "连续比较应在 '<' 上报错");
    }

    // int x = 1（缺分号）→ EOF（第 1 行第 10 列）报错
    Builder d;
    d.at(1, 1).kw("int").at(1, 5).id("x").at(1, 7).sym("=").at(1, 9).num("1");
    try {
        parse(d.build(), table());
        require(false, "缺分号应报语法错误");
    } catch (const SyntaxError& e) {
        require(e.line() == 1 && e.column() == 10, "缺分号应在 EOF（第 10 列）报错");
        require(e.token_kind() == "EOF", "缺分号应在 EOF 上报错");
        require(std::string(e.what()).find("输入意外结束") != std::string::npos,
                "EOF 报错消息应为「输入意外结束」");
    }

    // write(1 + 2; → 缺右括号，';'（第 12 列）处报错
    Builder e;
    e.at(1, 1).kw("write").at(1, 6).sym("(").at(1, 7).num("1").at(1, 9).sym("+")
         .at(1, 11).num("2").at(1, 12).sym(";");
    try {
        parse(e.build(), table());  // build() 追加 EOF；报错发生在 ';' 上
        require(false, "write(1 + 2; 应报语法错误");
    } catch (const SyntaxError& err) {
        require(err.line() == 1 && err.column() == 12, "缺右括号应在 ';'（第 12 列）报错");
    }
}

// T9：前导零与最长匹配标识符（intx 是单个 IDENT）。
void test_leading_zero_and_ident() {
    Builder b;
    b.kw("int").id("intx").sym("=").num("007").sym(";");
    Ast ast = parse(b.build(), table());
    auto expected = testing::make_program(testing::stmts(
        testing::make_var_decl("intx", testing::make_integer("007"))));
    require(same_ast(ast.root(), *expected), "前导零与 intx 识别不符合预期");
}

// T10：违约输入——空序列、末位非 EOF、中途提前出现 EOF。
void test_contract_violations() {
    Builder b;
    b.kw("int").id("x").sym(";");
    try {
        parse({}, table());
        require(false, "空 Token 序列应抛 invalid_argument");
    } catch (const std::invalid_argument&) {
    }
    try {
        parse(b.take(), table());
        require(false, "末位非 EOF 应抛 invalid_argument");
    } catch (const std::invalid_argument&) {
    }

    // 中途 EOF：若按 Accept 接受会静默丢弃其后的 write(x);（AST 不完整）。
    std::vector<Token> early_eof = b.take();
    early_eof.push_back(Token{"EOF", "", 1, 7});
    early_eof.push_back(Token{"write", "write", 1, 8});
    early_eof.push_back(Token{"(", "(", 1, 13});
    early_eof.push_back(Token{"IDENT", "x", 1, 14});
    early_eof.push_back(Token{")", ")", 1, 15});
    early_eof.push_back(Token{";", ";", 1, 16});
    early_eof.push_back(Token{"EOF", "", 1, 17});
    try {
        parse(early_eof, table());
        require(false, "中途出现 EOF 应抛 invalid_argument");
    } catch (const std::invalid_argument& error) {
        require(std::string(error.what()).find("提前出现 EOF") != std::string::npos,
                "中途 EOF 的消息应说明「提前出现 EOF」");
    }
}

// T13：产生式编号漂移守卫——文法里调换 12/13 号后，parse 必须在入口 fail-fast，
// 而不是按旧映射把「带初始化的声明」错当「无初始化的声明」。
void test_production_signature_guard() {
    const char* drifted_grammar = R"GRAM(%start S

1 S -> Program
2 Program -> StatementList
3 StatementList -> Statement StatementList
4 StatementList -> %empty
5 Statement -> VarDecl
6 Statement -> AssignStmt
7 Statement -> IfStmt
8 Statement -> WhileStmt
9 Statement -> ReadStmt
10 Statement -> WriteStmt
11 Statement -> CompoundStmt
12 VarDecl -> int IDENT = Expr ;
13 VarDecl -> int IDENT ;
14 AssignStmt -> IDENT = Expr ;
15 CompoundStmt -> { StatementList }
16 IfStmt -> if ( Expr ) Statement
17 IfStmt -> if ( Expr ) Statement else Statement
18 WhileStmt -> while ( Expr ) Statement
19 ReadStmt -> read ( IDENT ) ;
20 WriteStmt -> write ( Expr ) ;
21 Expr -> RelExpr
22 RelExpr -> AddExpr < AddExpr
23 RelExpr -> AddExpr > AddExpr
24 RelExpr -> AddExpr == AddExpr
25 RelExpr -> AddExpr != AddExpr
26 RelExpr -> AddExpr <= AddExpr
27 RelExpr -> AddExpr >= AddExpr
28 RelExpr -> AddExpr
29 AddExpr -> AddExpr + Term
30 AddExpr -> AddExpr - Term
31 AddExpr -> Term
32 Term -> Term * Factor
33 Term -> Term / Factor
34 Term -> Factor
35 Factor -> IDENT
36 Factor -> NUMBER
37 Factor -> ( Expr )
)GRAM";
    const ParseTable drifted = generate_table(drifted_grammar);

    Builder b;
    b.kw("int").id("x").sym(";");
    try {
        parse(b.build(), drifted);
        require(false, "产生式编号漂移应在 parse 入口抛 logic_error");
    } catch (const std::invalid_argument&) {
        require(false, "编号漂移应抛 logic_error 而非 invalid_argument");
    } catch (const std::logic_error& error) {
        const std::string message = error.what();
        require(message.find("产生式 12") != std::string::npos,
                "漂移消息应指出产生式 12：" + message);
        require(message.find("期望") != std::string::npos &&
                    message.find("实际") != std::string::npos,
                "漂移消息应同时给出期望与实际：" + message);
    }
}

// T12：int x; 的完整分析轨迹（SPEC §6.4 示例表，状态号除外）。
void test_trace_of_decl() {
    Builder b;
    b.kw("int").id("x").sym(";");
    std::vector<ParseStep> trace;
    parse(b.build(), table(), &trace);

    const std::vector<std::string> expected_actions = {
        "预备",
        "移进",
        "移进",
        "移进",
        "归约 VarDecl→int IDENT ;(12)",
        "归约 Statement→VarDecl(5)",
        "归约 StatementList→ε(4)",
        "归约 StatementList→Statement StatementList(3)",
        "归约 Program→StatementList(2)",
        "归约 S→Program(1)",
        "接受",
    };
    require(trace.size() == expected_actions.size(),
            "int x; 的轨迹步骤数应为 11");
    for (std::size_t k = 0; k < expected_actions.size(); ++k) {
        require(trace[k].action == expected_actions[k],
                "int x; 轨迹第 " + std::to_string(k) + " 步动作不符：" + trace[k].action);
    }
    require_trace_invariants(trace);
}

// T11：write_dot 的文本正确性（graphviz 缺失时仍可通过）。
// 断言首条用例的 DOT 文本：必需标题行、根节点 n0 为 Program、Binary op=-、
// 叶子 Integer 10/3、Identifier x，可空子节点（VarDecl.init）无多余边。
void test_write_dot() {
    Builder b;
    b.kw("int").id("x").sym("=").num("10").sym("-").num("3").sym(";");
    b.newline();
    b.kw("write").sym("(").id("x").sym(")").sym(";");
    Ast ast = parse(b.build(), table());

    // 跨平台临时目录（Windows 无 /tmp，硬编码会让 CTest 在 Windows 上失败）。
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "minic_parser_t11.dot";
    write_dot(ast, path);

    std::ifstream file(path);
    require(file.is_open(), "write_dot 产出文件应可打开");
    std::ostringstream oss;
    oss << file.rdbuf();
    const std::string dot = oss.str();

    // 必需片段
    require(dot.find("digraph ast {") != std::string::npos, "DOT 缺少 digraph 头");
    require(dot.find("rankdir=TB") != std::string::npos, "DOT 缺少 rankdir");
    require(dot.find("Program") != std::string::npos, "DOT 缺少 Program 根");
    require(dot.find("Binary") != std::string::npos && dot.find("op = -") != std::string::npos,
            "DOT 缺少 Binary 节点");
    require(dot.find("Integer") != std::string::npos && dot.find("10") != std::string::npos &&
                dot.find("3") != std::string::npos,
            "DOT 缺少 Integer 叶子");
    require(dot.find("Identifier") != std::string::npos && dot.find("x") != std::string::npos,
            "DOT 缺少 Identifier 叶子");

    // 可空子节点不画边
    require(dot.find("VarDecl") != std::string::npos, "DOT 缺少 VarDecl");

    // 渲染尝试：未装 graphviz 时 dot 返回非零即跳过，不阻塞测试。
    // 空设备名按平台选择，避免依赖 Unix 的 which / /dev/null。
#ifdef _WIN32
    const std::string quiet = " >NUL 2>&1";
#else
    const std::string quiet = " >/dev/null 2>&1";
#endif
    const std::filesystem::path svg = path.parent_path() / "minic_parser_t11.svg";
    const std::string command =
        "dot -Tsvg \"" + path.string() + "\" -o \"" + svg.string() + "\"" + quiet;
    if (std::system(command.c_str()) == 0) {
        // Graphviz 的 SVG 头部含 XML 声明、DOCTYPE、注释，`<svg` 出现在第 6–7 行。
        // 只读第一行会误判失败，故读取全文再断言。
        std::ifstream rendered(svg);
        std::ostringstream svg_oss;
        svg_oss << rendered.rdbuf();
        const std::string svg_text = svg_oss.str();
        require(svg_text.find("<svg") != std::string::npos, "graphviz 应输出 SVG");
    }
}

}  // namespace

int main() {
    try {
        test_first_handshake();
        test_precedence();
        test_empty_program();
        test_dangling_else();
        test_if_else();
        test_while_block();
        test_var_decl_and_read();
        test_syntax_errors();
        test_leading_zero_and_ident();
        test_contract_violations();
        test_production_signature_guard();
        test_trace_of_decl();
        test_write_dot();
    } catch (const std::exception& error) {
        std::cerr << "parser 测试失败：" << error.what() << std::endl;
        return 1;
    }
    std::cout << "parser 测试全部通过（13 组用例）" << std::endl;
    return 0;
}
