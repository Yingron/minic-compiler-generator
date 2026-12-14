#pragma once

// 测试用 AST 工具：预期树的构造器 + 结构相等比较器。
//
// 预期树与 parse 产出的真实树比较时只看 kind、字段值与子树，不看指针
// 身份；未在某种节点上使用的字段必须双方同为空，避免构造器漏设字段。

#include <string>
#include <utility>
#include <vector>

#include "minic/parser/ast.hpp"

namespace minic::testing {

// --- 预期树构造器 -----------------------------------------------------------

// 语句列表构造：接受可变个数的节点并按序移动（unique_ptr 不可拷贝，
// 不能用花括号初始化列表直接构造 vector<AstNodePtr>）。
inline std::vector<AstNodePtr> stmts() {
    return {};
}

template <typename... Rest>
inline std::vector<AstNodePtr> stmts(AstNodePtr first, Rest... rest) {
    std::vector<AstNodePtr> result;
    result.reserve(1 + sizeof...(rest));
    result.push_back(std::move(first));
    (void)std::initializer_list<int>{(result.push_back(std::move(rest)), 0)...};
    return result;
}

inline AstNodePtr make_node(AstKind kind) {
    auto node = std::make_unique<AstNode>();
    node->kind = kind;
    return node;
}

inline AstNodePtr make_program(std::vector<AstNodePtr> statements) {
    auto node = make_node(AstKind::Program);
    node->statements = std::move(statements);
    return node;
}

inline AstNodePtr make_block(std::vector<AstNodePtr> statements) {
    auto node = make_node(AstKind::Block);
    node->statements = std::move(statements);
    return node;
}

inline AstNodePtr make_var_decl(std::string name, AstNodePtr init = {}) {
    auto node = make_node(AstKind::VarDecl);
    node->name = std::move(name);
    node->init = std::move(init);
    return node;
}

inline AstNodePtr make_assign(std::string name, AstNodePtr value) {
    auto node = make_node(AstKind::Assign);
    node->name = std::move(name);
    node->value = std::move(value);
    return node;
}

inline AstNodePtr make_if(AstNodePtr condition, AstNodePtr then_branch,
                          AstNodePtr else_branch = {}) {
    auto node = make_node(AstKind::If);
    node->condition = std::move(condition);
    node->thenBranch = std::move(then_branch);
    node->elseBranch = std::move(else_branch);
    return node;
}

inline AstNodePtr make_while(AstNodePtr condition, AstNodePtr body) {
    auto node = make_node(AstKind::While);
    node->condition = std::move(condition);
    node->body = std::move(body);
    return node;
}

inline AstNodePtr make_read(std::string name) {
    auto node = make_node(AstKind::Read);
    node->name = std::move(name);
    return node;
}

inline AstNodePtr make_write(AstNodePtr value) {
    auto node = make_node(AstKind::Write);
    node->value = std::move(value);
    return node;
}

inline AstNodePtr make_ident(std::string name) {
    auto node = make_node(AstKind::Identifier);
    node->name = std::move(name);
    return node;
}

inline AstNodePtr make_integer(std::string lexeme) {
    auto node = make_node(AstKind::Integer);
    node->lexeme = std::move(lexeme);
    return node;
}

inline AstNodePtr make_binary(std::string op, AstNodePtr left, AstNodePtr right) {
    auto node = make_node(AstKind::Binary);
    node->op = std::move(op);
    node->left = std::move(left);
    node->right = std::move(right);
    return node;
}

// --- 结构相等比较 -----------------------------------------------------------

inline bool same_ast(const AstNode& a, const AstNode& b) {
    if (a.kind != b.kind || a.name != b.name || a.lexeme != b.lexeme || a.op != b.op) {
        return false;
    }
    using Field = AstNodePtr AstNode::*;
    // 可空子节点逐对比较：一方为空另一方非空即不等。
    const Field fields[] = {&AstNode::init,       &AstNode::value,
                            &AstNode::condition,  &AstNode::thenBranch,
                            &AstNode::body,       &AstNode::elseBranch,
                            &AstNode::left,       &AstNode::right};
    for (Field field : fields) {
        const AstNodePtr& x = a.*field;
        const AstNodePtr& y = b.*field;
        if (static_cast<bool>(x) != static_cast<bool>(y)) {
            return false;
        }
        if (x && !same_ast(*x, *y)) {
            return false;
        }
    }
    if (a.statements.size() != b.statements.size()) {
        return false;
    }
    for (std::size_t k = 0; k < a.statements.size(); ++k) {
        if (!same_ast(*a.statements[k], *b.statements[k])) {
            return false;
        }
    }
    return true;
}

}  // namespace minic::testing
