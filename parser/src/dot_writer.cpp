// write_dot：将 AST 导出为 Graphviz DOT 文本。
//
// 设计要点（SPEC §8）：
//  * 先序遍历分配节点编号，同一输入产出稳定、可 diff 的 DOT；
//  * 可空子节点（VarDecl.init / If.elseBranch）**不画边**，树形状体现缺省；
//  * 边按约定顺序输出：Binary left→right，Block/Program 按源码顺序，
//    If thenBranch → elseBranch，VarDecl → init；
//  * 节点标签 = 种类名 + 关键字段；Program / Block 附语句数；
//  * 标识符/词素中的 \ 和 " 转义（防御性，正常 mini-C 不会出现）。

#include "minic/parser/parser.hpp"

#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>

namespace minic {

namespace {

// 节点编号：先序遍历顺序，从 0 开始。
using NodeId = std::uint32_t;

// 节点种类名（首字母大写，与 AstKind 枚举一一对应）。
const char* kind_name(AstKind kind) {
    switch (kind) {
        case AstKind::Program:     return "Program";
        case AstKind::Block:       return "Block";
        case AstKind::VarDecl:     return "VarDecl";
        case AstKind::Assign:      return "Assign";
        case AstKind::If:          return "If";
        case AstKind::While:       return "While";
        case AstKind::Read:        return "Read";
        case AstKind::Write:       return "Write";
        case AstKind::Identifier:  return "Identifier";
        case AstKind::Integer:     return "Integer";
        case AstKind::Binary:      return "Binary";
    }
    return "Unknown";  // 不可达，switch 已穷尽枚举
}

// DOT 字符串转义：仅需处理反斜杠和双引号，换行用 \n。
std::string escape_dot(const std::string& text) {
    std::string escaped;
    escaped.reserve(text.size() + 2);
    for (char c : text) {
        switch (c) {
            case '\\': escaped += "\\\\"; break;
            case '"':  escaped += "\\\""; break;
            case '\n': escaped += "\\n"; break;
            default:   escaped += c;
        }
    }
    return escaped;
}

// 标签拼接：先写种类名；Program / Block 附语句数；其余节点按有意义的字段追加。
std::string build_label(const AstNode& node) {
    std::ostringstream oss;
    oss << kind_name(node.kind);
    switch (node.kind) {
        case AstKind::Program:
        case AstKind::Block:
            oss << "\\n" << node.statements.size() << " statements";
            break;
        case AstKind::VarDecl:
        case AstKind::Assign:
        case AstKind::Read:
            if (!node.name.empty()) oss << "\\nname = " << escape_dot(node.name);
            break;
        case AstKind::If:
        case AstKind::While:
            break;  // 分支结构的核心信息由子树形状表达
        case AstKind::Write:
            break;
        case AstKind::Identifier:
            if (!node.name.empty()) oss << "\\n" << escape_dot(node.name);
            break;
        case AstKind::Integer:
            if (!node.lexeme.empty()) oss << "\\n" << escape_dot(node.lexeme);
            break;
        case AstKind::Binary:
            if (!node.op.empty()) oss << "\\nop = " << escape_dot(node.op);
            break;
    }
    return oss.str();
}

// 先序遍历：输出节点声明，按约定顺序输出子边；返回下一个可用编号。
// 顺序约定（SPEC §8）：Binary left→right；If condition→then→else（可空跳过）；
// VarDecl → init（可空跳过）；While condition→body；Write→value；Read→name
// 不画边；Block/Program 按 statements 源码顺序逐个画边。
NodeId emit(const AstNode& node, NodeId id, std::ostringstream& body) {
    body << "  n" << id << " [label=\"" << build_label(node) << "\"];\n";
    NodeId next = id + 1;

    auto emit_child = [&](const AstNodePtr& child) {
        if (!child) return;
        body << "  n" << id << " -> n" << next << ";\n";
        next = emit(*child, next, body);
    };

    switch (node.kind) {
        case AstKind::Program:
        case AstKind::Block:
            for (const auto& stmt : node.statements) {
                emit_child(stmt);
            }
            break;
        case AstKind::VarDecl:
            // init 可空；不画边即体现无初值
            emit_child(node.init);
            break;
        case AstKind::Assign:
            emit_child(node.value);
            break;
        case AstKind::If:
            emit_child(node.condition);
            emit_child(node.thenBranch);
            emit_child(node.elseBranch);  // 可空；不画边体现无 else
            break;
        case AstKind::While:
            emit_child(node.condition);
            emit_child(node.body);
            break;
        case AstKind::Write:
            emit_child(node.value);
            break;
        case AstKind::Binary:
            emit_child(node.left);
            emit_child(node.right);
            break;
        case AstKind::Read:
        case AstKind::Identifier:
        case AstKind::Integer:
            // 无子节点
            break;
    }
    return next;
}

}  // namespace

void write_dot(const Ast& ast, const std::filesystem::path& out_path) {
    std::ofstream file(out_path, std::ios::binary | std::ios::trunc);
    if (!file.is_open()) {
        throw std::runtime_error("write_dot 无法打开输出文件：" + out_path.string());
    }

    std::ostringstream body;
    emit(ast.root(), /*id=*/0, body);

    file << "digraph ast {\n"
         << "  rankdir=TB\n"
         << "  node [shape=box fontname=\"monospace\"]\n"
         << "  edge [fontname=\"monospace\"]\n"
         << body.str()
         << "}\n";
}

void write_dot(const Ast& ast, const std::string& out_path) {
    write_dot(ast, std::filesystem::path(out_path));
}

}  // namespace minic
