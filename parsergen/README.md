# SLR 分析表生成器

负责人为 B（辛泓毅）。构建目标为 `minic_parsergen`。

## 文法文件

[minic.grammar](grammar/minic.grammar) 对应任务书附录的 1–37 号产生式。生成器保留这些编号，因为 C 按编号选择 AST 归约动作。0 号留给自动添加的增广产生式。

文法用 UTF-8 文本表示。`%start` 后写开始符，每条产生式各占一行，编号、左部、`->` 和右部符号用空白分隔。空行和以 `#` 开头的整行注释会跳过。下面是一个独立的小文法。

```text
%start S
1 S -> Prefix IDENT
2 Prefix -> %empty
```

所有出现在左部的符号都是非终结符，右部的其他符号都是终结符。mini-C 的终结符和 A 的 `Token.kind` 一致，例如 `IDENT`、`NUMBER`、`int` 和 `<=`。`%empty` 读入后是长度为零的右部。`EOF` 保留为输入结束符，由生成器用于查表。

## 分析表如何生成

生成器反复合并集合直到 FIRST 和 FOLLOW 稳定。FIRST 单独记录符号能否推出空串。计算 FOLLOW 时，先加入右侧后缀的 FIRST，该后缀可空时再传入左部的 FOLLOW。随后对增广开始项目取闭包，按符号扩展并合并相同的 LR(0) 项目集。

终结符上的转移写入 ACTION 的移进项，非终结符上的转移写入 GOTO。项目走到产生式末尾时，在左部的 FOLLOW 列写入归约项。增广产生式完成后在 `EOF` 列接受。

以本页小文法为例，开始状态含有完成项目 `Prefix → ·`。因为 `FOLLOW(Prefix) = {IDENT}`，`action(start_state(), "IDENT")` 返回 `Reduce{2}`。C 按空右部弹零项，再查 `go_to(start_state(), "Prefix")`。到达的状态含 `S → Prefix · IDENT`，接下来才能移进 `IDENT`。

### 如何判断悬空 `else`

计算 FOLLOW 时，若项目 `X → α Y · β` 的后缀 `β` 能以 `else` 开头，生成器就把这个项目记为 `FOLLOW(Y)` 中 `else` 的来源。来源由产生式编号和点的位置标识。沿可空后缀传递 FOLLOW 时，来源也一起传递并去重，直到终结符和来源都稳定。

当分析器既能按 `if` 短规则归约，又能沿对应长规则移进 `else` 时，生成器检查短规则左部的 FOLLOW 集。只有其中的 `else` 唯一来自当前状态下准备移进它的长规则项目时，才选择移进。

在 mini-C 中，17 号产生式对应的项目 `IfStmt → if ( Expr ) Statement · else Statement` 把 `else` 引入 `FOLLOW(Statement)`。通过 `Statement → IfStmt`，这个来源又传入 `FOLLOW(IfStmt)`。它是唯一来源，所以与 16 号规则冲突时选择移进，匹配最近的 `if`。

在 [Issue #9](https://github.com/Yingron/minic-compiler-generator/issues/9) 的文法中，`S → T · else end` 和 `T → if A · else A` 经不同路径为 `FOLLOW(T)` 提供了 `else`。读完 `if x` 后，`if x else end` 需要先归约，`if x else x else end` 需要移进。只看当前的 `else` 无法区分两者，生成器在建表时报告冲突，列出状态、候选动作和两个来源。其他未定义冲突也会使建表失败。[公共接口](include/minic/parsergen/parse_table.hpp) 的 `resolved_conflicts()` 只记录已处理的冲突。

## 与 C、D 的接口

`minic_parsergen` 库导出 `"minic/parsergen/parse_table.hpp"`。D 把文法文本传给 `minic::generate_table(grammar)`，再把返回的 `ParseTable` 交给 C。表拥有产生式及符号文本，D 可以释放传入的字符串。

| C 的操作 | 读取方式 |
| --- | --- |
| 开始分析 | 用 `table.start_state()` 初始化状态栈。 |
| 查 ACTION | `table.action(state, token.kind)` 返回 `std::optional<Action>`。空值表示该 Token 在当前状态不合法。 |
| 移进 | 从 `Shift::target_state` 取状态，压栈并消耗当前 Token。 |
| 归约 | 从 `Reduce::production_id` 取编号，再用 `table.production(id)` 读左右部并选 AST 动作。弹出右部对应项后，用新栈顶和左部查 `go_to(state, lhs)`。此时保留当前 Token。 |
| 接受 | `Accept` 表示到达文法规定的输入末尾。 |

合法归约后缺少 GOTO 表项，按分析表或接口不一致处理。向查询传入不存在的状态或产生式编号会抛出 `std::out_of_range`。B 按文法格式读取输入，读入错误会给出行号或缺失的声明。

[联调示例](../integration/examples/handoff.mc) 中的 `int x = 10 - 3; write(x);` 会依次触发减法、带初值声明和输出对应的 30、13、20 号归约，最后在 `EOF` 上接受。[语法驱动测试](../parser/tests/parser_tests.cpp) 检查这组归约和嵌套 `if` 的 `else` 归属。

`generate_table` 可以单独为上面的小文法建表。完整的 [mini-C 命令行程序](../integration/README.md) 还要构造 AST，因此会核对 mini-C 的产生式编号与左右部。调整文法行序时可保留原编号，新增语法结构时要同步实现[归约动作](../parser/src/parser.cpp)并核对[文法检查](../integration/cli/grammar_check.hpp)。

## 独立构建与验收

[根目录构建](../README.md)已包含本模块。在 Windows PowerShell 中也可从仓库根目录单独构建并运行 `minic_parsergen` 测试。

```powershell
cmake -S parsergen -B build-parsergen -G "Visual Studio 17 2022" -A x64
cmake --build build-parsergen --config Release
cmake -E chdir build-parsergen ctest -C Release --output-on-failure
```

测试使用公共查表接口，覆盖换文法后重新生成、空产生式与 FOLLOW 传播、运算符优先级、无效输入、冲突诊断和悬空 `else`。添加 `-V` 可查看嵌套 `if` 用例中记录的冲突状态及其移进目标。
