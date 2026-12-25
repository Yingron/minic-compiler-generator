# 三地址代码与项目集成

负责人为 D（龚滢蓉）。[命令行入口](cli/main.cpp) 读取规则和源程序，调用词法分析、SLR 建表、语法分析和中间代码生成模块。[浏览器版](web/README.md) 用 WebAssembly 运行同一个入口。

## 运行命令行程序

先按[根目录说明](../README.md)构建项目。下列命令从仓库根目录执行，适用于 Windows PowerShell 和 Visual Studio 的 Release 配置。

```powershell
.\build\integration\Release\minic.exe --help
.\build\integration\Release\minic.exe --lex lexer/rules/minic.lex --grammar parsergen/grammar/minic.grammar --source integration/examples/handoff.mc --out build/handoff
Get-Content build/handoff/ir.tac
```

[联调示例](examples/handoff.mc) 先声明 `int x = 10 - 3;`，接着是输出语句 `write(x);`。生成的三地址代码如下。

```text
%t1 = 10 - 3
x = %t1
write x
```

要观察循环回边和条件跳转，把 `--source` 改为 [integration/examples/demo.mc](examples/demo.mc)，并换用新的输出目录。完整结果见 [demo.tac](tests/demo.tac)。

## 参数与输出

| 参数 | 内容 |
| --- | --- |
| `--lex` | [词法规则](../lexer/rules/minic.lex)，用于生成扫描器 |
| `--grammar` | [编号文法](../parsergen/grammar/minic.grammar)，用于生成 SLR 分析表 |
| `--source` | 待分析的 mini-C 源文件 |
| `--out` | 结果目录。可自动创建，已有目录中不能包含本次要写的任一同名文件 |

四个选项各给一次。输入文本可使用 UTF-8 BOM。根据失败阶段，可以判断哪些结果已写入磁盘。

| 运行结果 | 退出码 | 本次产生的文件 |
| --- | --- | --- |
| 编译成功 | 0 | `tokens.json`、`ast.dot`、`ir.tac` |
| 词法错误 | 1 | 无 |
| 语法错误 | 1 | `tokens.json` |
| 参数缺失、重复或未知 | 2 | 无 |

规则读取、建表或文件读写失败也会返回 1。诊断写到标准错误，包含失败阶段、相关文件和具体原因。使用 `--help` 或 `-h` 查看用法会返回 0。

如果已安装 Graphviz，可把上面的 DOT 文件转换为 SVG。仅导出 DOT 或使用在线演示时无需安装 Graphviz。

```powershell
dot -Tsvg build/handoff/ast.dot -o build/handoff/ast.svg
```

## 生成过程

- [文法检查](cli/grammar_check.hpp) 核对 AST 归约所需的编号和结构。调整规则行序时需保留编号。
- [三地址代码生成器](ir/tac.cpp) 后序遍历表达式，用 `%t1` 等临时变量保存结果。局部声明遮蔽外层同名变量时使用 `%v1` 等独立名称。
- `ifz` 在条件为零时跳转。循环末尾的 `goto` 回到条件求值之前，下一次判断会使用更新后的变量值。当前阶段只生成指令，不运行它们。

## 测试与材料

```powershell
cmake -E chdir build ctest -C Release -L integration --output-on-failure
```

| 测试 | 核查内容 |
| --- | --- |
| [minic_tac](tests/tac_tests.cpp) | 表达式、作用域、控制流和指令生成 |
| [minic_cli_success](tests/success.cmake) | 两个示例、空程序、外部规则切换和输出文件 |
| [minic_cli_errors](tests/errors.cmake) | 参数、文件保护、词法与语法诊断、无效规则及文法不兼容 |
| [minic_cli_rules](tests/rules.cmake) | 替换输出关键字、切换第 20 号产生式、比较 AST 与三地址代码、拒绝不兼容的规则 |

`deliverables/` 预留给设计文档、答辩 PPT 和演示结果。网页发布文件单独存放在 [docs/](../docs/)。
