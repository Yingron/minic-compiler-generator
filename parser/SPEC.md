# parser 模块设计与实现规格（SPEC v1）

负责人：C（庞乐鸣）｜提交范围：`parser/`｜状态：待组内审查，尚未编码。

依据：《编译原理-期末项目(2026)》任务书、根目录 [README.md](../README.md)、[约定v1.md](../约定v1.md)、[parsergen/README.md](../parsergen/README.md)、教材《第5章 语法分析——自下而上分析》PPT。本文中的接口签名、产生式编号、字段名均已与上游代码逐条核对，驱动算法已与课程教材逐点对齐（§2.4、§6）。

---

## 1　任务书要点（与 C 相关的部分）

- 语法分析器的输入是**单词符号的内部表达（Token 序列）**，输出是**抽象语法树 AST**；AST 需要**可视化展示**（答辩时展示）。
- **对错误源代码要有报错功能**（这是评分点，不是可选项）。
- 答辩演示源程序须覆盖：变量声明、赋值、条件分支、循环、输入输出——我的测试样例必须覆盖全部五类。
- GenAI 规范：核心算法逻辑（移进-归约驱动、归约构造 AST）必须能向答辩老师解释清楚；文档末尾需附 GenAI 使用说明（D 汇总）。

## 2　上游接口依赖（已核对）

### 2.1　A → C：Token

[lexer/include/minic/lexer/token.hpp](../lexer/include/minic/lexer/token.hpp)：

```cpp
struct Token { std::string kind, lexeme; std::size_t line = 1, column = 1; };
```

- 终结符与 `Token.kind` 一致：关键字 `int if else while read write`（kind=原文）、`IDENT`、`NUMBER`、符号 `+ - * / == != <= >= < > = ; , ( ) { }`（kind=原文）。
- A 恰好追加一个 `kind="EOF", lexeme=""` 作为最后一个 Token；行列 1 基，指向词素首字符。
- `,` 已列入词法表但文法未使用 → `int a,b;` 应在 `,` 处报语法错误（约定v1 §5 用例）。
- A 的扫描器尚未实现（仅规则读取器），测试阶段**手写 Token 序列**；接口不变，A 完成后无感接入。

### 2.2　B → C：ParseTable

[parsergen/include/minic/parsergen/parse_table.hpp](../parsergen/include/minic/parsergen/parse_table.hpp)，B 已完整实现：

| 接口 | 行为 |
|---|---|
| `start_state()` | 起始状态编号，用于初始化状态栈 |
| `action(state, kind)` | 返回 `std::optional<Action>`；**空值 = 该位置语法错误** |
| `Action` | `std::variant<Shift, Reduce, Accept>`；移进读 `Shift::target_state`，归约读 `Reduce::production_id` |
| `go_to(state, lhs)` | 归约弹栈后用**新栈顶状态 + 左部**查询；合法归约后查不到 = 表/接口不一致 |
| `production(id)` | `{id, lhs, rhs}`，右部按书写顺序；**ε 产生式右部为空 vector** |
| `resolved_conflicts()` | 已解决的冲突记录（悬空 else 等），驱动**不**自行特判 else |

- 0 号增广产生式由 B 自动生成（`S' -> S`，[grammar.cpp:107](../parsergen/src/grammar.cpp#L107)）；`Accept` 出现在增广完成项目的 `EOF` 列 → **遇到 Accept 时 AST 根在语义栈顶**。
- 结束符字符串为 `"EOF"`（[grammar.hpp:7](../parsergen/src/grammar.hpp#L7)），与 A 对齐。
- 查询不存在的状态/产生式编号抛 `std::out_of_range`。

### 2.3　文法核对结果（开工前审阅重点）

[minic.grammar](../parsergen/grammar/minic.grammar) 与 PDF 第 4–6 页附录**逐条一致**（1–37 号全部核对 ✓）。PDF 附录备注三条均与约定一致：

1. `IDENT` 为标识符、`NUMBER` 为整型常数（词法返回）；
2. 关系表达式**不支持连续比较**（`a < b < c` 报语法错误）；
3. `else` 与**最近的、尚未匹配**的 `if` 配对（B 已在表中选移进解决，见 [parsergen/README.md](../parsergen/README.md) 的 FOLLOW 来源分析）。

### 2.4　课程教材对齐（第 5 章 PPT）

已通读《第5章 语法分析——自下而上分析》PPT（148 页），驱动算法与课程表述逐点对应：

| 课程表述（页码） | 本模块实现 |
|---|---|
| 移进-归约：符号栈＋输入缓冲区，`#` 作栈底与结束符（p21–22） | `#` 由末位 `EOF` Token 承担；符号栈显示时前置 `#` |
| 归约「以产生式左部替代栈顶符号串，同时输出产生式编号」（p24） | 分析轨迹记录产生式编号（§6.4）；测试断言归约序列 |
| LR 架构：总控程序对所有 LR 分析器相同，分析表由生成器产生（p55、p64） | 本模块就是通用总控程序，不含任何 mini-C 文法特判 |
| ACTION 四类动作：移进 / 归约 / 接受 / 报错（p59） | §6.2 主循环四分支一一对应 |
| 归约 A→β：弹栈 r 项（r 为右部长度），以 `GOTO[s_{m-r}, A]` 求下一状态，A 进栈（p59–60） | §6.2 归约分支；归约不消耗输入 |
| 空白表项均置报错标志（p82–83） | `action()` 返回空 → `SyntaxError`（§7.2） |
| SLR：归约项只填 FOLLOW 列；移进/归约冲突按输入符号分流，「此外，报错」（p86–87） | B 的表已按此构造并解决悬空 else；驱动零特判 |
| 拓广文法 S'→S，含 `S'→S·` 的状态是唯一接受态（p72） | B 的 0 号产生式；`Accept` 出现处即接受态，根取语义栈顶 |

课程例题的「步骤/状态栈/符号栈/输入串」分析表（p62、p84）被复刻为可选轨迹输出（§6.4），答辩可直接投影。

## 3　对外接口（C → D）

公共头放 `parser/include/minic/parser/`，与约定v1 §3 的拟定签名逐字一致：

```cpp
// ast.hpp + parser.hpp，命名空间 minic
struct ParseStep {             // 分析轨迹的一行（§6.4，答辩演示与测试断言用）
    std::size_t step;          // 0 为「预备」行，此后每个动作一行
    std::string state_stack;   // 状态栈，空格分隔，如 "0 1 6"
    std::string symbol_stack;  // 符号栈，前置 #，如 "# E +"
    std::string remaining;     // 剩余输入（Token.kind 空格分隔，末位 EOF）
    std::string action;        // 预备 / 移进 / 归约 lhs→rhs(id) / 接受 / 报错
};

Ast parse(const std::vector<Token>& tokens, const ParseTable& table,
          std::vector<ParseStep>* trace = nullptr);   // trace 可空：约定v1 调用形式不变
void write_dot(const Ast& ast, const std::filesystem::path& out_path);
```

- `parse` 成功返回拥有全部节点的 `Ast`；树可独立于 Token 和分析表使用（标识符文本已复制进节点）。
- `trace` 为可空出参：空时零开销、行为与约定v1 形式完全一致；非空时每个动作追加一行轨迹（§6.4）。
- 失败抛 `SyntaxError`（见 §7）；D 在阶段边界捕获并写 stderr。
- `write_dot` 覆盖写 UTF-8 DOT 文本；输出目录由调用方（D）保证存在。

## 4　AST 节点契约

**实现形式**：单一 `AstNode` 结构体 + `AstKind` 枚举 + `std::unique_ptr` 拥有子节点。字段名与约定v1 §3 的接口表**逐字一致**（D 核对时零转换成本）；哪个字段在哪类节点上有意义，由 `kind` 决定：

| `AstKind` | 有意义的字段 | 可空字段 | 说明 |
|---|---|---|---|
| `Program` | `statements` | — | 根节点；语句按源码顺序 |
| `Block` | `statements` | — | `{ ... }` 对应；可为空列表 |
| `VarDecl` | `name`, `init` | `init` 可空 | 声明类型固定 int；无初值 → init 为空 |
| `Assign` | `name`, `value` | — | `value` 必填 |
| `If` | `condition`, `thenBranch`, `elseBranch` | `elseBranch` 可空 | 悬空 else 已由表解决 |
| `While` | `condition`, `body` | — | |
| `Read` | `name` | — | 目标标识符 |
| `Write` | `value` | — | 输出表达式 |
| `Identifier` | `name` | — | 取 `Token.lexeme` |
| `Integer` | `lexeme` | — | 十进制词素原文，**保留前导零** |
| `Binary` | `op`, `left`, `right` | — | op 取 `Token.lexeme`（如 `-`、`<=`） |

- 括号**不生成节点**，优先级由树形体现（文法左递归保证，`write(10 - 3 - 2 * 2)` 归约出 `(10-3)-(2*2)`）。
- 语句与表达式是两类节点；`statements` 中元素均为语句类节点。
- 不变量（由归约动作保证，测试断言）：`Assign.value`、`If.condition`、`While.condition/body`、`Write.value`、`Binary.left/right` 非空；`VarDecl.init` 与 `If.elseBranch` 可空。

```cpp
struct AstNode;
using AstNodePtr = std::unique_ptr<AstNode>;

enum class AstKind { Program, Block, VarDecl, Assign, If, While, Read, Write,
                     Identifier, Integer, Binary };

struct AstNode {
    AstKind kind;
    std::string name;        // VarDecl / Assign / Read / Identifier
    std::string lexeme;      // Integer
    std::string op;          // Binary
    AstNodePtr init;         // VarDecl（可空）
    AstNodePtr value;        // Assign / Write
    AstNodePtr condition;    // If / While
    AstNodePtr thenBranch;   // If；While 的 body 复用此字段名则不满足约定，故分开：
    AstNodePtr body;         // While
    AstNodePtr elseBranch;   // If（可空）
    AstNodePtr left, right;  // Binary
    std::vector<AstNodePtr> statements;  // Program / Block
};

class Ast {
public:
    explicit Ast(AstNodePtr root);
    const AstNode& root() const;   // 只读根节点，D 由此遍历
};
```

> 注：上表 `thenBranch`/`body` 分列为两个字段，避免一个字段承担两种约定名。

## 5　产生式编号 → 归约动作映射（0–37 全表）

归约时按 `Reduce::production_id` 分派。语义栈条目为 `std::variant<Token, AstNodePtr, StmtList>`（`StmtList = std::vector<AstNodePtr>`），移进压 Token 副本，归约产 AST 节点或列表。

| 产生式 | 右部长度 | 归约动作 |
|---|---|---|
| 0 `S' → S` | 1 | **接受**：取语义栈顶为根（必须是 Program 节点，否则接口不一致） |
| 1 `S → Program` | 1 | 透传（不建节点，避免 Program 套 Program） |
| 2 `Program → StatementList` | 1 | 建 `Program`，持有语句列表 |
| 3 `StatementList → Statement StatementList` | 2 | 取栈顶列表 `list` 与其下方的语句 `stmt`，**前插**：`list.insert(begin, stmt)`（文法右递归，从后往前攒） |
| 4 `StatementList → ε` | 0 | **弹零项**，压入空列表 |
| 5–11 `Statement → VarDecl/AssignStmt/IfStmt/WhileStmt/ReadStmt/WriteStmt/CompoundStmt` | 1 | 全部透传 |
| 12 `VarDecl → int IDENT ;` | 3 | `VarDecl(name, init=null)` |
| 13 `VarDecl → int IDENT = Expr ;` | 5 | `VarDecl(name, init=Expr)` |
| 14 `AssignStmt → IDENT = Expr ;` | 4 | `Assign(name, value=Expr)` |
| 15 `CompoundStmt → { StatementList }` | 3 | `Block(statements)` |
| 16 `IfStmt → if ( Expr ) Statement` | 5 | `If(cond, then, else=null)` |
| 17 `IfStmt → if ( Expr ) Statement else Statement` | 7 | `If(cond, then, else=Stmt)` |
| 18 `WhileStmt → while ( Expr ) Statement` | 5 | `While(cond, body=Stmt)` |
| 19 `ReadStmt → read ( IDENT ) ;` | 5 | `Read(name=IDENT.lexeme)` |
| 20 `WriteStmt → write ( Expr ) ;`（默认） | 5 | `Write(value=Expr)`，取 `args[2]` |
| 20 `WriteStmt → write Expr ;`（替换默认右部时） | 3 | `Write(value=Expr)`，取 `args[1]` |
| 21 `Expr → RelExpr` | 1 | 透传 |
| 22–27 `RelExpr → AddExpr <op> AddExpr` | 3 | `Binary(op)`，op ∈ `< > == != <= >=` |
| 28 `RelExpr → AddExpr` | 1 | 透传 |
| 29 `AddExpr → AddExpr + Term` | 3 | `Binary("+")` |
| 30 `AddExpr → AddExpr - Term` | 3 | `Binary("-")` |
| 31 `AddExpr → Term` | 1 | 透传 |
| 32 `Term → Term * Factor` | 3 | `Binary("*")` |
| 33 `Term → Term / Factor` | 3 | `Binary("/")` |
| 34 `Term → Factor` | 1 | 透传 |
| 35 `Factor → IDENT` | 1 | `Identifier(name=lexeme)` |
| 36 `Factor → NUMBER` | 1 | `Integer(lexeme)` |
| 37 `Factor → ( Expr )` | 3 | 透传（括号无节点） |

映射以 `switch(production_id)` 实现，`default` 分支视为接口不一致错误。**产生式编号是本模块最关键的耦合点**，若 B 调整文法必须同步此表。

**验收归约序列**（约定v1 §5）：`int x = 10 - 3; write(x);` 依次按 30、13、20 归约，最终在 EOF 上接受；AST 为 `Program([VarDecl("x", Binary("-", Integer("10"), Integer("3"))), Write(Identifier("x"))])`。

## 6　驱动算法（对齐课程第 5 章）

### 6.1　三栈一指针

| 结构 | 内容 | 课程对应 |
|---|---|---|
| 状态栈 `states` | `std::vector<StateId>`，初始 `[table.start_state()]` | 例题表的「状态」列（p62、p84） |
| 符号栈 `symbols` | 文法符号名：移进压 `Token.kind`，归约压产生式左部；显示时前置 `#` | 例题表的「符号」列；`#` 即课程栈底符（p21） |
| 语义栈 `values` | `std::variant<Token, AstNodePtr, StmtList>` | 课程无此栈——课程归约只「输出产生式编号」（p24），本项目在此之上构造 AST |
| 输入指针 `i` | `tokens[i]`；末位 `EOF` 扮演课程 `#` | 例题表的「输入串」列剩余部分 |

符号栈只为轨迹显示服务，与语义栈同步进退，开销可忽略。

### 6.2　主循环：ACTION 四类动作（p59）

```
states ← [start_state()]；symbols ← 空；values ← 空；i ← 0
校验 1：tokens 非空且末位 kind=="EOF"，否则 std::invalid_argument
校验 2：tokens[0..n-2] 不得出现 EOF（中途 EOF 会让分析提前 Accept、
        静默丢弃后续输入），否则 std::invalid_argument（消息带序号与行列）
校验 3：table 的 0–37 号产生式签名与 §5 映射逐条一致，否则 std::logic_error
        （防 B 调整编号后按旧语义静默构造错树）
轨迹（若启用）：追加「预备」行（step = 0）

循环：
  act ← table.action(states.top(), tokens[i].kind)   // 空白格 = 报错标志（p82）

  移进（p59 动作 1）：
    s ← Shift.target_state
    values.push(tokens[i])；symbols.push(tokens[i].kind)；states.push(s)；i++
    轨迹：「移进」，记录移动后的栈与剩余输入

  归约（p59 动作 2）：
    p ← table.production(Reduce.production_id)        // A→β，r = 右部长度
    断言 values.size() ≥ r，否则 logic_error（接口不一致，§7.3）
    从 values 弹 r 项（β 逆序弹出，按文法原顺序交给 §5 映射构造 node）
    从 symbols 弹 r 项                                  // ε 归约：两栈均弹零项
    g ← table.go_to(states.top(), p.lhs)               // s' = GOTO[s_{m-r}, A]
    g 缺失 → logic_error（消息含状态号与左部，§7.3）
    states.push(g)；symbols.push(p.lhs)；values.push(node)
    不消耗 Token                                        // 输入串不变
    轨迹：「归约 A→β(id)」

  接受（p59 动作 3）：
    断言 values 栈顶为 kind==Program 的节点，否则 logic_error
    轨迹：「接受」，返回 Ast(根)

  报错（p59 动作 4）：
    轨迹：「报错」，抛 SyntaxError（位置取 tokens[i]，§7.2）
```

### 6.3　不变式

- `states.size() == symbols.size() + 1`（符号栈隐含栈底 `#`），每步成立，测试断言。
- 状态栈与语义栈同进退：移进各压 1；归约弹 r 压 1（ε 归约弹 0 压 1 个列表值）。
- 只有移进消耗输入；归约仅以 `tokens[i].kind` 查表，不消耗（课程 p59 归约定义）。
- 归约弹栈前断言语义栈深度 ≥ r，防表与动作不一致。
- 空程序（`[EOF]`）：经 4（ε）→ 2（Program）→ 1 → 0 接受，得空 `Program`——约定v1 边界用例。
- 正常路径中唯一可能的异常出口是 `SyntaxError`；`logic_error`/`invalid_argument` 只在表或调用违约时出现。

### 6.4　分析轨迹（复刻课程例题表 p62/p84；对应 p24「归约时输出产生式编号」）

`trace` 非空时每个动作追加一行。`int x;` 的完整轨迹（状态号以 B 的实际表为准，此处用示意编号）：

| 步骤 | 状态栈 | 符号栈 | 剩余输入 | 动作 |
|---|---|---|---|---|
| 0 | 0 | # | int x ; EOF | 预备 |
| 1 | 0 a | # int | x ; EOF | 移进 |
| 2 | 0 a b | # int x | ; EOF | 移进 |
| 3 | 0 a b c | # int x ; | EOF | 移进 |
| 4 | 0 … | # VarDecl | EOF | 归约 VarDecl→int IDENT ;(12) |
| 5 | 0 … | # Statement | EOF | 归约 Statement→VarDecl(5) |
| 6 | 0 … | # Statement StatementList | EOF | 归约 StatementList→ε(4) |
| 7 | 0 … | # StatementList | EOF | 归约 StatementList→Statement StatementList(3) |
| 8 | 0 … | # Program | EOF | 归约 Program→StatementList(2) |
| 9 | 0 … | # S | EOF | 归约 S→Program(1) |
| 10 | 0 k | # S | EOF | 接受 |

其中 a/b/c/k 为 B 表中的实际状态号（k 为含 `S'→S·` 的接受态）。轨迹同时是测试断言载体：T1 用它核对归约序列与接受，T12 整表核对 `int x;`。

## 7　错误报告

### 7.1　异常类型

```cpp
class SyntaxError : public std::runtime_error {
public:
    SyntaxError(std::size_t line, std::size_t column,
                std::string token_kind, std::string lexeme, std::string message);
    std::size_t line() const;        // 1 基
    std::size_t column() const;      // 1 基
    const std::string& token_kind() const;  // "EOF" 或原 kind
    const std::string& lexeme() const;      // EOF 时为空
};
```

### 7.2　消息格式（中文，与 A 的规则读取器风格一致）

- 非 EOF：`第{line}行第{column}列：语法错误：意外的符号 '{lexeme}'，期望 {期望集合}`
- EOF：`第{line}行第{column}列：语法错误：输入意外结束，期望 {期望集合}`
- 期望集合为空时省略「期望」子句。

**期望集合探测**：`ParseTable` 不提供按状态枚举合法终结符的接口，因此对 mini-C 全部 24 个已知终结符（6 关键字 + `IDENT` + `NUMBER` + 16 符号）逐个调用 `table.action(state, kind)`，返回非空者即为期望符号，按固定顺序列出。该列表硬编码于 parser 内，与文法文件耦合（若文法终结符变化需同步，在 §9 的耦合点中注明）。

约定v1 §5 的报错定位用例（全部进入测试）：

| 输入 | 预期报错 |
|---|---|
| `int a,b;` | `,` 处报错，期望含 `;`、`=` |
| `write(1 < 2 < 3);` | 第二个 `<` 处报错 |
| `int x = 1`（无分号） | EOF（第 1 行第 10 列）报错，期望含 `;` |

### 7.3　接口不一致（非用户错误）

- 合法归约后 `go_to` 缺失 → `std::logic_error`，消息含状态编号与左部名。
- `Accept` 时语义栈顶不是 Program 节点、未知产生式编号、语义值类型不符 → `std::logic_error`。
- `tokens` 为空、末位非 EOF、或中途出现 EOF → `std::invalid_argument`。
- 分析表的 0–37 号产生式与 §5 映射签名不符（编号被重排/调换/缺失）→ `std::logic_error`，消息含编号、期望与实际的产生式文本；0 号只校验右部（左部由 B 依起始符派生）。

## 8　DOT 可视化（write_dot）

```dot
digraph ast {
    node [shape=box fontname="monospace"]
    n0 [label="Program\n3 statements"]
    n1 [label="VarDecl\nname = x"]
    n2 [label="Binary\nop = -"]
    n3 [label="Integer\n10"]
    n4 [label="Integer\n3"]
    n5 [label="Write"]
    n6 [label="Identifier\nx"]
    n0 -> n1; n1 -> n2; n2 -> n3; n2 -> n4; n0 -> n5; n5 -> n6;
}
```

- 节点标签 = 种类名 + 关键字段（`name = x`、`op = -`、词素原文）；`Program`/`Block` 附语句数；无字段节点只写种类名。
- 节点编号按**先序遍历**分配，边按子节点约定顺序（表达式 left→right，语句源码顺序）输出 → 同一输入产出稳定、可 diff 的 DOT。
- 可空分支（无 else、无 init）**不画边**，树形状即体现缺省。
- 标签中的 `\` 和 `"` 转义（当前词法下标识符不含这些字符，防御性处理）。
- D 用 `dot -Tsvg ast.dot -o ast.svg` 渲染；本模块测试也会产出样例 dot 供建模素材使用。

## 9　文件布局与构建

```text
parser/
├── include/minic/parser/
│   ├── ast.hpp          # AstKind / AstNode / Ast
│   └── parser.hpp       # parse / write_dot / SyntaxError
├── src/
│   ├── parser.cpp       # 驱动 + 归约分派
│   ├── ast.cpp          # Ast/AstNode 基础实现（析构、root）
│   └── dot_writer.cpp   # write_dot
├── tests/
│   ├── token_builder.hpp        # 手写 Token 的辅助函数（测试期替代 A）
│   ├── ast_matcher.hpp          # 结构相等比较辅助
│   └── parser_tests.cpp         # 全部用例
├── SPEC.md              # 本文档
└── CMakeLists.txt       # 已有骨架：登记 parser_sources 即自动链接 lexer/parsergen
```

- 测试文法文本以**原始字符串字面量**内嵌于测试文件（与 [minic.grammar](../parsergen/grammar/minic.grammar) 同内容），避免路径依赖；若 B 改文法，此处同步（耦合点已列出）。
- 构建接入：在 [parser/CMakeLists.txt](CMakeLists.txt) 的 `parser_sources` 登记三个 cpp，`minic_parser` 自动链接 `minic_lexer`、`minic_parsergen`；测试可执行文件注册 `add_test`。
- 全量验证命令（macOS）：`cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug && cmake --build build && ctest --test-dir build --output-on-failure`。

## 10　测试计划

辅助：`token_builder` 按行列自动连续生成 Token（手写省去逐个算列号）；`ast_matcher` 递归比较 kind + 全字段 + 子树。

| # | 用例 | 断言 |
|---|---|---|
| T1 | 首条交接用例 `int x = 10 - 3;\nwrite(x);` | 归约序列 30→13→20（由 ParseStep 轨迹过滤「归约」行核对），末步「接受」；AST 结构逐字段等于约定v1 预期 |
| T2 | `write(1 + 2 * 3);` | `*` 是 `-` 的右孩子（优先级）；`/`、`-` 同理补左结合用例 `write(10 - 3 - 2 * 2);` → `(10-3)-(2*2)` |
| T3 | 空文件 / 仅空白 | 空 `Program`，接受 |
| T4 | 悬空 else `if (a) if (b) write(a); else write(b);` | 内层 If 带 else，外层 elseBranch 为空 |
| T5 | `if (a) write(a); else write(b);` | 常规 If-Else 两分支齐全 |
| T6 | while + 块 `while (x > 0) { x = x - 1; }` | While/Block/Assign 结构 |
| T7 | `int x; read(x);` | VarDecl 无 init；Read(name="x") |
| T8 | 报错四件套：`int a,b;` / `write(1 < 2 < 3);` / `int x = 1` / 缺右括号 `write(1 + 2;` | 各自的行列、词素、期望集合（§7.2 表） |
| T9 | 前导零与标识符 `int intx = 007;` | Integer.lexeme=="007"，Identifier/VarDecl name=="intx"（intx 是单个 IDENT） |
| T10 | 违约输入：空 Token 序列、末位非 EOF、中途提前出现 EOF | `std::invalid_argument`，中途 EOF 的消息含「提前出现 EOF」 |
| T11 | write_dot T1 的 AST | 写入 `std::filesystem::temp_directory_path()`（跨平台，不硬编码 `/tmp`）；关键行内容断言 + 如环境有 graphviz 则断言 `dot -Tsvg` 产物 |
| T12 | `int x;` 的分析轨迹（§6.4 示例表） | 步骤数 11、动作序列逐行等于预期（状态号除外）；每行满足 `states.size() == symbols.size() + 1` |
| T13 | 编号漂移守卫：文法内调换 12/13 号后建表 | `parse` 入口抛 `std::logic_error`，消息含「产生式 12」「期望」「实际」 |

演示五类语句（声明、赋值、分支、循环、输入输出）由 T1/T4/T5/T6/T7 合并覆盖。

## 11　决策记录（原 5 个问题的定案）

1. **AST 形式**：单结构体 + kind 枚举 + unique_ptr（弃 variant——字段名与约定v1 逐字对齐，D 遍历最简单）。
2. **StatementList 语义值**：语义栈三态 variant（Token/节点/列表），3 号前插，不建临时 Block。
3. **报错**：中文消息 + 期望集合探测（22 终结符试探法）；程序化字段（行列、kind、lexeme）随异常携带。
4. **DOT**：种类+字段标签，先序稳定编号，不画可空边；节点不带行列（保持约定v1 字段契约最小化）。
5. **产生式核对**：已对照 PDF 附录逐条验证一致（§2.3），无需 B 再确认。
6. **分析轨迹**：`parse` 增加默认为空的 `trace` 出参，约定v1 调用形式不变；格式复刻课程例题表（p62/p84），答辩演示与测试断言共用（§6.4）。

## 12　耦合点与风险清单

| 耦合点 | 对方 | 变化时影响 |
|---|---|---|
| `Token.kind` 终结符拼写 | A | 查表失配 → 全部表项 miss；测试样例同步 |
| 产生式 0–37 编号与左右部 | B | §5 映射表 + 测试内嵌文法同步 |
| `ParseTable` 接口签名 | B | parser.hpp/parser.cpp 调整 |
| 期望集合的 22 终结符清单 | A+B（文法） | 新增终结符需补入硬编码列表 |
| AstNode 字段名 | D | 双方同步（尽量不动） |

风险：A 的扫描器未完成 → 测试用手写 Token 过渡，接口已冻结，接入无改动；macOS 无 graphviz 时 T11 降级为内容断言（不阻塞）。
