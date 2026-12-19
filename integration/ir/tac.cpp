#include "minic/integration/tac.hpp"

#include <stdexcept>
#include <unordered_map>
#include <vector>

namespace minic {
namespace {

const AstNode& required(const AstNodePtr& node) {
    if (!node) {
        throw std::logic_error("AST 缺少必需的子节点");
    }
    return *node;
}

class Emitter {
public:
    std::string run(const AstNode& root) {
        if (root.kind != AstKind::Program) {
            throw std::logic_error("AST 根节点必须是 Program");
        }
        statement(root);
        return code_;
    }

private:
    std::string code_;
    std::size_t temp_count_ = 0;
    std::size_t label_count_ = 0;
    std::size_t shadow_count_ = 0;
    using Scope = std::unordered_map<std::string, std::string>;
    std::vector<Scope> scopes_;

    std::string label() { return "L" + std::to_string(++label_count_); }

    const std::string* binding(const std::string& name) const {
        for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
            auto found = it->find(name);
            if (found != it->end()) {
                return &found->second;
            }
        }
        return nullptr;
    }

    std::string lookup(const std::string& name) const {
        // 约定允许单独解析 write(x); 等语法样例，不在这里做声明检查。
        const auto* current = binding(name);
        return current ? *current : name;
    }

    std::string declare(const std::string& name) {
        // 只为遮蔽外层变量的声明改名，退出块后恢复外层绑定。
        const auto local = binding(name) ? "%v" + std::to_string(++shadow_count_) : name;
        scopes_.back()[name] = local;
        return local;
    }

    // 后序遍历，先求左、右操作数，再为当前运算分配临时变量。
    std::string expression(const AstNodePtr& child) {
        const auto& node = required(child);
        switch (node.kind) {
        case AstKind::Identifier:
            return lookup(node.name);
        case AstKind::Integer:
            return node.lexeme;
        case AstKind::Binary: {
            const auto left = expression(node.left);
            const auto right = expression(node.right);
            const auto result = "%t" + std::to_string(++temp_count_);
            code_ += result + " = " + left + " " + node.op + " " + right + "\n";
            return result;
        }
        default:
            throw std::logic_error("AST 表达式位置出现非表达式节点");
        }
    }

    void branch(const AstNodePtr& child) {
        // 文法允许单条声明作为 if 或 while 的主体，绑定只在该主体内有效。
        scopes_.emplace_back();
        statement(required(child));
        scopes_.pop_back();
    }

    void statement(const AstNode& node) {
        switch (node.kind) {
        case AstKind::Program:
        case AstKind::Block:
            scopes_.emplace_back();
            for (const auto& child : node.statements) {
                statement(required(child));
            }
            scopes_.pop_back();
            break;
        case AstKind::VarDecl: {
            const auto name = declare(node.name);
            if (node.init) {
                const auto value = expression(node.init);
                code_ += name + " = " + value + "\n";
            }
            break;
        }
        case AstKind::Assign: {
            const auto value = expression(node.value);
            code_ += lookup(node.name) + " = " + value + "\n";
            break;
        }
        case AstKind::Read:
            code_ += "read " + lookup(node.name) + "\n";
            break;
        case AstKind::Write: {
            const auto value = expression(node.value);
            code_ += "write " + value + "\n";
            break;
        }
        case AstKind::If: {
            const auto on_false = label();
            const auto condition = expression(node.condition);
            code_ += "ifz " + condition + " goto " + on_false + "\n";
            branch(node.thenBranch);
            if (node.elseBranch) {
                const auto done = label();
                code_ += "goto " + done + "\n" + on_false + ":\n";
                branch(node.elseBranch);
                code_ += done + ":\n";
            } else {
                code_ += on_false + ":\n";
            }
            break;
        }
        case AstKind::While: {
            const auto test = label();
            const auto done = label();
            // 回边必须落在条件求值之前，循环体可能改变条件中的变量。
            code_ += test + ":\n";
            const auto condition = expression(node.condition);
            code_ += "ifz " + condition + " goto " + done + "\n";
            branch(node.body);
            code_ += "goto " + test + "\n" + done + ":\n";
            break;
        }
        default:
            throw std::logic_error("AST 语句位置出现表达式节点");
        }
    }
};

}  // namespace

std::string emit_tac(const Ast& ast) {
    return Emitter{}.run(ast.root());
}

}  // namespace minic
