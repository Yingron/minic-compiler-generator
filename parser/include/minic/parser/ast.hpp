#pragma once

// AST 公共契约（C → D 的接口，字段名与约定v1 §3 逐字一致）。
//
// 设计要点：
//  * 单一 AstNode 结构体 + AstKind 枚举：字段名与约定v1 的接口表逐字对齐，
//    D 遍历时不做任何名称转换；哪个字段在哪类节点上有意义由 kind 决定。
//  * 树拥有全部子节点（unique_ptr），parse 返回的 Ast 可独立于 Token 和分析表使用。
//  * 可空子节点（无初值声明、无 else 分支）用空指针表达。

#include <memory>
#include <string>
#include <vector>

namespace minic {

// 节点种类：语句类（Program/Block/VarDecl/Assign/If/While/Read/Write）
// 与表达式类（Identifier/Integer/Binary）。
enum class AstKind {
    Program,
    Block,
    VarDecl,
    Assign,
    If,
    While,
    Read,
    Write,
    Identifier,
    Integer,
    Binary,
};

struct AstNode;
using AstNodePtr = std::unique_ptr<AstNode>;

// 统一节点结构。字段与种类的对应关系：
//  * Program / Block        : statements
//  * VarDecl                : name, init（可空）
//  * Assign                 : name, value
//  * If                     : condition, thenBranch, elseBranch（可空）
//  * While                  : condition, body
//  * Read                   : name
//  * Write                  : value
//  * Identifier             : name
//  * Integer                : lexeme（十进制词素原文，保留前导零）
//  * Binary                 : op, left, right
struct AstNode {
    AstKind kind;
    std::string name;                    // VarDecl / Assign / Read / Identifier
    std::string lexeme;                  // Integer
    std::string op;                      // Binary
    AstNodePtr init;                     // VarDecl（可空）
    AstNodePtr value;                    // Assign / Write
    AstNodePtr condition;                // If / While
    AstNodePtr thenBranch;               // If
    AstNodePtr body;                     // While
    AstNodePtr elseBranch;               // If（可空）
    AstNodePtr left;                     // Binary
    AstNodePtr right;                    // Binary
    std::vector<AstNodePtr> statements;  // Program / Block
};

// 语法分析的结果：拥有整棵树的只读视图，D 通过 root() 遍历。
class Ast {
public:
    explicit Ast(AstNodePtr root);

    Ast(const Ast&) = delete;
    Ast& operator=(const Ast&) = delete;
    Ast(Ast&&) noexcept;
    Ast& operator=(Ast&&) noexcept;
    ~Ast();

    // 返回根节点（恒为 Program，且非空——由 parse 的接受动作保证）。
    const AstNode& root() const;

private:
    AstNodePtr root_;
};

}  // namespace minic
