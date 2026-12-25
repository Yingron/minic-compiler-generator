#include "minic/parser/parser.hpp"

#include <algorithm>
#include <utility>
#include <variant>

namespace minic {

namespace {

// ---------------------------------------------------------------------------
// 语义栈条目：移进时压 Token 副本，归约时压 AST 节点或语句列表。
// 课程教材只要求归约时「输出产生式编号」（p24），本模块在此之上用语义栈
// 额外携带构造 AST 所需的值。
// ---------------------------------------------------------------------------
using StmtList = std::vector<AstNodePtr>;
using SemanticValue = std::variant<Token, AstNodePtr, StmtList>;

// mini-C 的全部已知终结符（与 A 的 Token.kind、B 的文法终结符一致）。
// 用途：报错时在出错状态逐个试探 action()，反推该状态的期望符号集合
// （ParseTable 未提供按状态枚举终结符的接口，探测是唯一可行方式）。
// 注意：EOF 不在其中——报错点上 action(state, "EOF") 必为空，无需探测。
const std::vector<std::string>& known_terminals() {
    static const std::vector<std::string> terminals = {
        "int", "if", "else", "while", "read", "write",
        "IDENT", "NUMBER",
        "+", "-", "*", "/", "==", "!=", "<=", "<", ">", ">=", "=",
        ";", ",", "(", ")", "{", "}",
    };
    return terminals;
}

// --- 节点构造辅助 -----------------------------------------------------------

AstNodePtr new_node(AstKind kind) {
    auto node = std::make_unique<AstNode>();
    node->kind = kind;
    return node;
}

AstNodePtr make_binary_node(std::string op, AstNodePtr left, AstNodePtr right) {
    auto node = new_node(AstKind::Binary);
    node->op = std::move(op);
    node->left = std::move(left);
    node->right = std::move(right);
    return node;
}

// --- 语义值类型守卫 ---------------------------------------------------------
// 类型不符说明分析表与归约动作映射不一致（§7.3），按接口不一致处理而非
// 用户可见的语法错误。

const Token& expect_token(const SemanticValue& value, ProductionId id) {
    if (const auto* token = std::get_if<Token>(&value)) {
        return *token;
    }
    throw std::logic_error("产生式 " + std::to_string(id) +
                           " 归约时语义值类型不符：期望 Token");
}

AstNodePtr expect_node(SemanticValue& value, ProductionId id) {
    if (auto* node = std::get_if<AstNodePtr>(&value)) {
        return std::move(*node);
    }
    throw std::logic_error("产生式 " + std::to_string(id) +
                           " 归约时语义值类型不符：期望 AST 节点");
}

StmtList expect_list(SemanticValue& value, ProductionId id) {
    if (auto* list = std::get_if<StmtList>(&value)) {
        return std::move(*list);
    }
    throw std::logic_error("产生式 " + std::to_string(id) +
                           " 归约时语义值类型不符：期望语句列表");
}

// --- 报错辅助 ---------------------------------------------------------------

// 出错状态上逐个探测已知终结符，收集所有存在表项者，以「 或 」连接。
std::string expected_terminals_at(const ParseTable& table, StateId state) {
    std::string joined;
    for (const std::string& terminal : known_terminals()) {
        if (!table.action(state, terminal)) {
            continue;
        }
        if (!joined.empty()) {
            joined += " 或 ";
        }
        joined += terminal;
    }
    return joined;
}

// 组装 SyntaxError 的原因子句（行列前缀由异常构造函数统一添加）。
std::string build_reason(const ParseTable& table, StateId state, const Token& token) {
    const std::string expected = expected_terminals_at(table, state);
    if (token.kind == "EOF") {
        std::string reason = "输入意外结束";
        if (!expected.empty()) {
            reason += "，期望 " + expected;
        }
        return reason;
    }
    std::string reason = "意外的符号 '" + (token.lexeme.empty() ? token.kind : token.lexeme) + "'";
    if (!expected.empty()) {
        reason += "，期望 " + expected;
    }
    return reason;
}

// --- 轨迹辅助 ---------------------------------------------------------------

std::string join_states(const std::vector<StateId>& states) {
    std::string joined;
    for (StateId state : states) {
        if (!joined.empty()) {
            joined += ' ';
        }
        joined += std::to_string(state);
    }
    return joined;
}

std::string join_symbols(const std::vector<std::string>& symbols) {
    // 栈底隐含课程例题中的 '#'（p21），仅作显示。
    std::string joined = "#";
    for (const std::string& symbol : symbols) {
        joined += ' ';
        joined += symbol;
    }
    return joined;
}

std::string join_remaining(const std::vector<Token>& tokens, std::size_t from) {
    std::string joined;
    for (std::size_t k = from; k < tokens.size(); ++k) {
        if (!joined.empty()) {
            joined += ' ';
        }
        joined += tokens[k].kind;
    }
    return joined;
}

void append_trace(std::vector<ParseStep>* trace, const std::vector<StateId>& states,
                  const std::vector<std::string>& symbols,
                  const std::vector<Token>& tokens, std::size_t cursor,
                  std::string action) {
    if (trace == nullptr) {
        return;
    }
    ParseStep step;
    step.step = trace->size();  // 「预备」行记 0，此后每动作一行
    step.state_stack = join_states(states);
    step.symbol_stack = join_symbols(symbols);
    step.remaining = join_remaining(tokens, cursor);
    step.action = std::move(action);
    trace->push_back(std::move(step));
}

// 产生式的显示形式：A→β（ε 右部显示为 ε）。
std::string format_production(const Production& production) {
    std::string text = production.lhs + "→";
    if (production.rhs.empty()) {
        return text + "ε";
    }
    for (std::size_t k = 0; k < production.rhs.size(); ++k) {
        if (k != 0) {
            text += ' ';
        }
        text += production.rhs[k];
    }
    return text;
}

// --- 产生式签名校验（防止外部文法编号漂移） ---------------------------------
//
// reduce() 按产生式编号硬编码语义动作（SPEC §5），编号却由 B 的文法决定。
// 若 B 重排或调换编号（仍在 0–37 内），reduce 会把新的右部按旧语义解释，
// 静默构造出字段错位的 AST，测试全绿而结果错误。故每次 parse 前核对签名，
// 一旦漂移立即 fail-fast，把隐式耦合变成显式可校验的契约。
// 0 号增广产生式由 B 自动生成，左部名随起始符派生（S'、S'' 等），只校验右部。

struct ProductionSignature {
    ProductionId id;
    std::string_view lhs;
    std::vector<std::string_view> rhs;
};

const std::vector<ProductionSignature>& expected_productions() {
    static const std::vector<ProductionSignature> expected = {
        {0, "S'", {"S"}},
        {1, "S", {"Program"}},
        {2, "Program", {"StatementList"}},
        {3, "StatementList", {"Statement", "StatementList"}},
        {4, "StatementList", {}},
        {5, "Statement", {"VarDecl"}},
        {6, "Statement", {"AssignStmt"}},
        {7, "Statement", {"IfStmt"}},
        {8, "Statement", {"WhileStmt"}},
        {9, "Statement", {"ReadStmt"}},
        {10, "Statement", {"WriteStmt"}},
        {11, "Statement", {"CompoundStmt"}},
        {12, "VarDecl", {"int", "IDENT", ";"}},
        {13, "VarDecl", {"int", "IDENT", "=", "Expr", ";"}},
        {14, "AssignStmt", {"IDENT", "=", "Expr", ";"}},
        {15, "CompoundStmt", {"{", "StatementList", "}"}},
        {16, "IfStmt", {"if", "(", "Expr", ")", "Statement"}},
        {17, "IfStmt", {"if", "(", "Expr", ")", "Statement", "else", "Statement"}},
        {18, "WhileStmt", {"while", "(", "Expr", ")", "Statement"}},
        {19, "ReadStmt", {"read", "(", "IDENT", ")", ";"}},
        {20, "WriteStmt", {"write", "(", "Expr", ")", ";"}},
        {21, "Expr", {"RelExpr"}},
        {22, "RelExpr", {"AddExpr", "<", "AddExpr"}},
        {23, "RelExpr", {"AddExpr", ">", "AddExpr"}},
        {24, "RelExpr", {"AddExpr", "==", "AddExpr"}},
        {25, "RelExpr", {"AddExpr", "!=", "AddExpr"}},
        {26, "RelExpr", {"AddExpr", "<=", "AddExpr"}},
        {27, "RelExpr", {"AddExpr", ">=", "AddExpr"}},
        {28, "RelExpr", {"AddExpr"}},
        {29, "AddExpr", {"AddExpr", "+", "Term"}},
        {30, "AddExpr", {"AddExpr", "-", "Term"}},
        {31, "AddExpr", {"Term"}},
        {32, "Term", {"Term", "*", "Factor"}},
        {33, "Term", {"Term", "/", "Factor"}},
        {34, "Term", {"Factor"}},
        {35, "Factor", {"IDENT"}},
        {36, "Factor", {"NUMBER"}},
        {37, "Factor", {"(", "Expr", ")"}},
    };
    return expected;
}

std::string summarize(const ProductionSignature& signature) {
    std::string text(signature.lhs);
    text += "→";
    if (signature.rhs.empty()) {
        return text + "ε";
    }
    for (std::size_t k = 0; k < signature.rhs.size(); ++k) {
        if (k != 0) {
            text += ' ';
        }
        text += signature.rhs[k];
    }
    return text;
}

bool same_rhs(const std::vector<std::string>& actual,
              const std::vector<std::string_view>& expected) {
    return actual.size() == expected.size() &&
           std::equal(actual.begin(), actual.end(), expected.begin(),
                      [](const std::string& left, std::string_view right) { return left == right; });
}

void verify_production_signatures(const ParseTable& table) {
    for (const ProductionSignature& expected : expected_productions()) {
        const Production* actual = nullptr;
        try {
            actual = &table.production(expected.id);
        } catch (const std::out_of_range&) {
            throw std::logic_error("分析表缺少产生式 " + std::to_string(expected.id) +
                                   "：归约动作映射与文法不一致");
        }
        // 0 号只校验右部：左部非终结符名由 B 依起始符派生。
        const bool lhs_ok = expected.id == 0 || actual->lhs == expected.lhs;
        const bool short_write = expected.id == 20 &&
            same_rhs(actual->rhs, {"write", "Expr", ";"});
        if (!lhs_ok || (!short_write && !same_rhs(actual->rhs, expected.rhs))) {
            throw std::logic_error(
                "分析表与归约动作映射不一致：产生式 " + std::to_string(expected.id) + " 期望「" +
                summarize(expected) + "」，实际「" + format_production(*actual) + "」");
        }
    }
}

// --- 归约动作映射（SPEC §5，产生式 0–37 全表） -------------------------------
//
// args 按文法原顺序排列（args[i] 对应右部第 i 个符号）。动作分三类：
//  * 透传：单节点右部直接上传语义值（1、5–11、21、28、31、34，以及 0 号——
//          B 的表在增广完成处给 Accept，正常路径不会归约 0 号，防御性透传）；
//  * 透传中段：37 号 Factor→( Expr ) 透传中间的 Expr（括号不生成节点）；
//  * 建节点：其余产生式按 SPEC §4 的字段契约构造节点，或按 3 号前插、
//            4 号置空攒出语句列表。
SemanticValue reduce(ProductionId id, std::vector<SemanticValue> args) {
    switch (id) {
        // ---- 透传：右部为单个节点 ----
        case 0:  // S' → S（B 的表以 Accept 处理，防御性保留）
        case 1:  // S → Program
        case 5:  // Statement → VarDecl
        case 6:  // Statement → AssignStmt
        case 7:  // Statement → IfStmt
        case 8:  // Statement → WhileStmt
        case 9:  // Statement → ReadStmt
        case 10: // Statement → WriteStmt
        case 11: // Statement → CompoundStmt
        case 21: // Expr → RelExpr
        case 28: // RelExpr → AddExpr
        case 31: // AddExpr → Term
        case 34: // Term → Factor
            return expect_node(args[0], id);

        // ---- 透传：括号无节点，取中间的 Expr ----
        case 37: // Factor → ( Expr )
            return expect_node(args[1], id);

        // ---- 程序与语句列表 ----
        case 2: { // Program → StatementList
            auto program = new_node(AstKind::Program);
            program->statements = expect_list(args[0], id);
            return program;
        }
        case 3: { // StatementList → Statement StatementList
            // 文法右递归：栈顶是「后攒的列表」，其下方是先完成的语句。
            // 前插使列表保持源码顺序（从后往前攒）。
            auto statement = expect_node(args[0], id);
            auto list = expect_list(args[1], id);
            list.insert(list.begin(), std::move(statement));
            return list;
        }
        case 4: // StatementList → ε（弹零项，压入空列表）
            return StmtList{};

        // ---- 语句 ----
        case 12: { // VarDecl → int IDENT ;
            auto node = new_node(AstKind::VarDecl);
            node->name = expect_token(args[1], id).lexeme;
            return node;
        }
        case 13: { // VarDecl → int IDENT = Expr ;
            auto node = new_node(AstKind::VarDecl);
            node->name = expect_token(args[1], id).lexeme;
            node->init = expect_node(args[3], id);
            return node;
        }
        case 14: { // AssignStmt → IDENT = Expr ;
            auto node = new_node(AstKind::Assign);
            node->name = expect_token(args[0], id).lexeme;
            node->value = expect_node(args[2], id);
            return node;
        }
        case 15: { // CompoundStmt → { StatementList }
            auto node = new_node(AstKind::Block);
            node->statements = expect_list(args[1], id);
            return node;
        }
        case 16: { // IfStmt → if ( Expr ) Statement
            auto node = new_node(AstKind::If);
            node->condition = expect_node(args[2], id);
            node->thenBranch = expect_node(args[4], id);
            return node;
        }
        case 17: { // IfStmt → if ( Expr ) Statement else Statement
            auto node = new_node(AstKind::If);
            node->condition = expect_node(args[2], id);
            node->thenBranch = expect_node(args[4], id);
            node->elseBranch = expect_node(args[6], id);
            return node;
        }
        case 18: { // WhileStmt → while ( Expr ) Statement
            auto node = new_node(AstKind::While);
            node->condition = expect_node(args[2], id);
            node->body = expect_node(args[4], id);
            return node;
        }
        case 19: { // ReadStmt → read ( IDENT ) ;
            auto node = new_node(AstKind::Read);
            node->name = expect_token(args[2], id).lexeme;
            return node;
        }
        case 20: { // WriteStmt → write ( Expr ) ; 或 write Expr ;
            auto node = new_node(AstKind::Write);
            // 解析前已逐符号核对签名。省去圆括号时 Expr 前移一位。
            node->value = expect_node(args[args.size() == 3 ? 1 : 2], id);
            return node;
        }

        // ---- 二元表达式：op 统一取自中间的运算符 Token ----
        case 22: // RelExpr → AddExpr < AddExpr
        case 23: // RelExpr → AddExpr > AddExpr
        case 24: // RelExpr → AddExpr == AddExpr
        case 25: // RelExpr → AddExpr != AddExpr
        case 26: // RelExpr → AddExpr <= AddExpr
        case 27: // RelExpr → AddExpr >= AddExpr
        case 29: // AddExpr → AddExpr + Term
        case 30: // AddExpr → AddExpr - Term
        case 32: // Term → Term * Factor
        case 33: // Term → Term / Factor
        {
            auto op = expect_token(args[1], id).lexeme;
            auto left = expect_node(args[0], id);
            auto right = expect_node(args[2], id);
            return make_binary_node(std::move(op), std::move(left), std::move(right));
        }

        // ---- 因子 ----
        case 35: { // Factor → IDENT
            auto node = new_node(AstKind::Identifier);
            node->name = expect_token(args[0], id).lexeme;
            return node;
        }
        case 36: { // Factor → NUMBER（保留词素原文，含前导零）
            auto node = new_node(AstKind::Integer);
            node->lexeme = expect_token(args[0], id).lexeme;
            return node;
        }

        default:
            throw std::logic_error("未知产生式编号 " + std::to_string(id) +
                                   "：归约动作映射与文法不一致");
    }
}

}  // namespace

// ---------------------------------------------------------------------------
// SyntaxError
// ---------------------------------------------------------------------------

SyntaxError::SyntaxError(std::size_t line, std::size_t column, std::string token_kind,
                         std::string lexeme, std::string reason)
    : std::runtime_error("第" + std::to_string(line) + "行第" + std::to_string(column) +
                         "列：语法错误：" + std::move(reason)),
      line_(line),
      column_(column),
      token_kind_(std::move(token_kind)),
      lexeme_(std::move(lexeme)) {}

std::size_t SyntaxError::line() const noexcept {
    return line_;
}

std::size_t SyntaxError::column() const noexcept {
    return column_;
}

const std::string& SyntaxError::token_kind() const noexcept {
    return token_kind_;
}

const std::string& SyntaxError::lexeme() const noexcept {
    return lexeme_;
}

// ---------------------------------------------------------------------------
// 移进-归约总控程序
// ---------------------------------------------------------------------------

Ast parse(const std::vector<Token>& tokens, const ParseTable& table,
          std::vector<ParseStep>* trace) {
    // 契约校验 1：末位必须是一个 EOF（课程例题中的 '#'，p21）。
    if (tokens.empty() || tokens.back().kind != "EOF") {
        throw std::invalid_argument("Token 序列必须非空且以 kind==\"EOF\" 结尾");
    }

    // 契约校验 2：EOF 只能出现在末位。中途的 EOF 会让分析在该处直接 Accept，
    // 静默丢弃其后的全部 Token——AST 不完整却不报错，故按契约违约处理。
    for (std::size_t k = 0; k + 1 < tokens.size(); ++k) {
        if (tokens[k].kind != "EOF") {
            continue;
        }
        throw std::invalid_argument(
            "Token 序列第 " + std::to_string(k + 1) + " 个 Token（第" +
            std::to_string(tokens[k].line) + "行第" + std::to_string(tokens[k].column) +
            "列）提前出现 EOF：只允许序列末位为 EOF");
    }

    // 契约校验 3：产生式编号必须与 §5 映射逐条一致，否则按旧语义构造错树。
    verify_production_signatures(table);

    // 三栈一指针（SPEC §6.1）：状态栈、符号栈（仅供轨迹显示）、语义栈、输入指针。
    std::vector<StateId> states{table.start_state()};
    std::vector<std::string> symbols;
    std::vector<SemanticValue> values;
    std::size_t cursor = 0;

    append_trace(trace, states, symbols, tokens, cursor, "预备");

    for (;;) {
        const Token& current = tokens[cursor];
        // 空白格 = 报错标志（p82–83）：该状态面临当前 Token 无任何合法动作。
        const std::optional<Action> action = table.action(states.back(), current.kind);
        if (!action) {
            append_trace(trace, states, symbols, tokens, cursor, "报错");
            throw SyntaxError(current.line, current.column, current.kind, current.lexeme,
                              build_reason(table, states.back(), current));
        }

        if (const auto* shift = std::get_if<Shift>(&*action)) {
            // 移进（p59 动作 1）：状态与符号进栈，读头后移；语义栈压 Token 副本。
            values.emplace_back(current);
            symbols.push_back(current.kind);
            states.push_back(shift->target_state);
            ++cursor;
            append_trace(trace, states, symbols, tokens, cursor, "移进");
        } else if (const auto* reduce_action = std::get_if<Reduce>(&*action)) {
            // 归约（p59 动作 2）：弹栈 r 项 → GOTO[s_{m-r}, A] → A 进栈。
            // 不消耗输入；栈同步进退保证 states.size() == symbols.size() + 1。
            const ProductionId id = reduce_action->production_id;
            const Production& production = table.production(id);
            const std::size_t r = production.rhs.size();
            if (values.size() < r) {
                throw std::logic_error("产生式 " + std::to_string(id) +
                                       " 归约时语义栈深度不足：表与归约动作不一致");
            }

            // 逆序弹出后反转，使 args[i] 对应右部第 i 个符号（文法原顺序）。
            // 状态栈同步弹出 r 项，使 s_{m-r} 成为栈顶（课程 p59 归约公式）。
            std::vector<SemanticValue> args;
            args.reserve(r);
            for (std::size_t k = 0; k < r; ++k) {
                args.push_back(std::move(values.back()));
                values.pop_back();
                symbols.pop_back();
                states.pop_back();
            }
            std::reverse(args.begin(), args.end());

            SemanticValue result = reduce(id, std::move(args));

            const std::optional<StateId> next = table.go_to(states.back(), production.lhs);
            if (!next) {
                throw std::logic_error("分析表不一致：状态 " +
                                       std::to_string(states.back()) + " 按产生式 " +
                                       std::to_string(id) + " 归约后缺少 GOTO[" +
                                       production.lhs + "]");
            }
            states.push_back(*next);
            symbols.push_back(production.lhs);
            values.push_back(std::move(result));
            append_trace(trace, states, symbols, tokens, cursor,
                         "归约 " + format_production(production) + "(" + std::to_string(id) + ")");
        } else {
            // 接受（p59 动作 3）：增广产生式完成且向前看为 EOF。
            // 根节点在语义栈顶，必须是 Program（0 号产生式右部为 S → Program）。
            auto* root = std::get_if<AstNodePtr>(&values.back());
            if (root == nullptr || (*root)->kind != AstKind::Program) {
                throw std::logic_error("接受时语义栈顶不是 Program 节点：表或归约动作不一致");
            }
            append_trace(trace, states, symbols, tokens, cursor, "接受");
            return Ast(std::move(*root));
        }
    }
}

}  // namespace minic
