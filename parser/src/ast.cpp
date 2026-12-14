#include "minic/parser/ast.hpp"

namespace minic {

// Ast 只持有根指针；节点的析构沿 unique_ptr 递归完成。
// 特殊成员函数在 ast.cpp 中定义（此处 AstNode 完整），避免头文件包含方
// 在不完整类型上实例化删除器。

Ast::Ast(AstNodePtr root) : root_(std::move(root)) {}

Ast::Ast(Ast&&) noexcept = default;

Ast& Ast::operator=(Ast&&) noexcept = default;

Ast::~Ast() = default;

const AstNode& Ast::root() const {
    return *root_;
}

}  // namespace minic
