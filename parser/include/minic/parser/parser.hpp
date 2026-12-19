#pragma once

// 语法分析驱动（移进-归约总控程序）的公共接口。
//
// 使用方式（对齐约定v1 §3）：
//   minic::Ast ast = minic::parse(tokens, table);          // 常规调用
//   minic::parse(tokens, table, &trace);                   // 需要分析轨迹时
//
// 驱动算法与课程教材《第5章 语法分析——自下而上分析》对齐：
//   * ACTION 四类动作（移进/归约/接受/报错）一一对应（p59）；
//   * 归约按教材公式：弹栈 r 项 → GOTO[s_{m-r}, A] → A 进栈，不消耗输入；
//   * 空白表项（action 返回空）视为报错（p82–83）；
//   * 分析轨迹复刻课程例题表「步骤/状态栈/符号栈/输入串/动作」（p62、p84）。

#include <cstddef>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#include "minic/lexer/token.hpp"
#include "minic/parser/ast.hpp"
#include "minic/parsergen/parse_table.hpp"

namespace minic {

// 分析轨迹的一行，格式复刻课程例题表；仅供演示与测试断言使用。
struct ParseStep {
    std::size_t step = 0;      // 0 为「预备」行，此后每个动作一行
    std::string state_stack;   // 状态栈，空格分隔，如 "0 1 6"
    std::string symbol_stack;  // 符号栈，前置 # 作栈底符，如 "# E +"
    std::string remaining;     // 剩余输入（Token.kind 空格分隔，末位 EOF）
    std::string action;        // 预备 / 移进 / 归约 lhs→rhs(id) / 接受 / 报错
};

// 源码语法错误：携带 1 基行列、出错 Token 的类别与词素，供 D 精确报告。
// what() 为完整的中文消息，如
//   第1行第6列：语法错误：意外的符号 ','，期望 ; 或 =
class SyntaxError : public std::runtime_error {
public:
    SyntaxError(std::size_t line, std::size_t column, std::string token_kind,
                std::string lexeme, std::string reason);

    std::size_t line() const noexcept;              // 1 基行号
    std::size_t column() const noexcept;            // 1 基列号（指向词素首字符）
    const std::string& token_kind() const noexcept; // "EOF" 或原 kind
    const std::string& lexeme() const noexcept;     // 词素原文，EOF 时为空

private:
    std::size_t line_;
    std::size_t column_;
    std::string token_kind_;
    std::string lexeme_;
};

// 移进-归约总控程序：以 Token 序列和 B 的分析表驱动分析，归约时按产生式
// 编号构造 AST。
//
// 参数：
//   tokens  A 输出的 Token 序列，必须非空且末位为 kind=="EOF"（否则抛
//           std::invalid_argument）。
//   table   B 生成的 SLR 分析表；仅通过公开接口查询，不做文法特判。
//   trace   可空出参；非空时每个动作追加一行 ParseStep，行为不变。
// 返回：
//   拥有全部节点的 Ast，根节点为 Program；可独立于 tokens/table 使用。
// 异常：
//   SyntaxError          当前 Token 在分析表中无表项（空白格 = 报错标志）。
//   std::logic_error     分析表或归约动作不一致（产生式签名不符、GOTO 缺失、
//                        语义值类型不符、未知产生式编号、接受时栈顶非 Program）。
//   std::invalid_argument Token 序列违约（空序列、末位非 EOF、中途出现 EOF）。
Ast parse(const std::vector<Token>& tokens, const ParseTable& table,
          std::vector<ParseStep>* trace = nullptr);

// 将 AST 写为 DOT 文本文件（覆盖式）；D 可用 `dot -Tsvg <path> -o <path>.svg` 渲染。
// 节点标签为「种类名 + 关键字段」，可空子节点（无 init / 无 else）不画边，
// 树形状即体现缺省。同一输入产出稳定、可 diff 的 DOT。
// 异常：文件无法打开时抛 std::runtime_error。
void write_dot(const Ast& ast, const std::filesystem::path& out_path);

// 便利重载：直接写 string，D 不想处理 filesystem::path 时用这个。
void write_dot(const Ast& ast, const std::string& out_path);

}  // namespace minic
