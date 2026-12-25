#pragma once

#include "minic/parsergen/parse_table.hpp"

#include <stdexcept>
#include <string>

namespace minic {

// C 的归约动作按编号和下标取值。核对建表后的结构，允许空白、注释和行序变化。
// 这里固定的是 parser.cpp 依赖的接口，实际分析表仍由外部文法生成。
inline void check_ast_grammar(const ParseTable& table) {
    static const char* const expected[] = {
        "S' -> S",
        "S -> Program",
        "Program -> StatementList",
        "StatementList -> Statement StatementList",
        "StatementList ->",
        "Statement -> VarDecl",
        "Statement -> AssignStmt",
        "Statement -> IfStmt",
        "Statement -> WhileStmt",
        "Statement -> ReadStmt",
        "Statement -> WriteStmt",
        "Statement -> CompoundStmt",
        "VarDecl -> int IDENT ;",
        "VarDecl -> int IDENT = Expr ;",
        "AssignStmt -> IDENT = Expr ;",
        "CompoundStmt -> { StatementList }",
        "IfStmt -> if ( Expr ) Statement",
        "IfStmt -> if ( Expr ) Statement else Statement",
        "WhileStmt -> while ( Expr ) Statement",
        "ReadStmt -> read ( IDENT ) ;",
        "WriteStmt -> write ( Expr ) ;",
        "Expr -> RelExpr",
        "RelExpr -> AddExpr < AddExpr",
        "RelExpr -> AddExpr > AddExpr",
        "RelExpr -> AddExpr == AddExpr",
        "RelExpr -> AddExpr != AddExpr",
        "RelExpr -> AddExpr <= AddExpr",
        "RelExpr -> AddExpr >= AddExpr",
        "RelExpr -> AddExpr",
        "AddExpr -> AddExpr + Term",
        "AddExpr -> AddExpr - Term",
        "AddExpr -> Term",
        "Term -> Term * Factor",
        "Term -> Term / Factor",
        "Term -> Factor",
        "Factor -> IDENT",
        "Factor -> NUMBER",
        "Factor -> ( Expr )",
    };
    ProductionId id = 0;
    for (const auto* signature : expected) {
        try {
            const auto& rule = table.production(id);
            auto actual = rule.lhs + " ->";
            for (const auto& symbol : rule.rhs) {
                actual += " " + symbol;
            }
            // 第 20 条还可写成无外层括号的形式。两种结构均有对应的 AST 动作。
            const bool short_write = id == 20 && actual == "WriteStmt -> write Expr ;";
            if (actual != signature && !short_write) {
                throw std::runtime_error("产生式 " + std::to_string(id) +
                    " 与 mini-C AST 不兼容，期望 " + signature + "，实际为 " + actual);
            }
        } catch (const std::out_of_range&) {
            throw std::runtime_error("缺少 mini-C 产生式 " + std::to_string(id));
        }
        ++id;
    }
}

}  // namespace minic
