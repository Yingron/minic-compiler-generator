# 词法分析器生成器

负责人为 A（韩钰）。构建目标为 `minic_lexer`。

## 从规则到 Token

`minic::generate_lexer(rules)` 从规则文本构造可复用的扫描器。它用 Thompson 算法合并 NFA，再通过子集法构造 DFA 并按等价状态最小化。`scanner.scan(source)` 对每份源码执行最长匹配，返回带行列位置的 Token 序列。

[在线演示](https://yingron.github.io/minic-compiler-generator/)的“生成规则”窗口可以查看全部 26 条词法规则。切换输出关键字后，原文变为 `print`，Token 类别仍为 `write`。使用自定义规则文件时，请参见[命令行用法](../integration/README.md)。

| 文件 | 用途 |
| --- | --- |
| [rules/minic.lex](rules/minic.lex) | 26 条 mini-C 词法规则，包含关键字、标识符、整数、符号和空白。 |
| [include/minic/lexer/token.hpp](include/minic/lexer/token.hpp) | 定义公开的 `minic::Token` 类型。 |
| [include/minic/lexer/scanner.hpp](include/minic/lexer/scanner.hpp) | 声明生成扫描器和扫描源码的入口。 |
| [src/rule_reader.hpp](src/rule_reader.hpp)、[src/rule_reader.cpp](src/rule_reader.cpp) | 按文件顺序把文本读为规则列表，保留正则原文和规则行号。对分隔符、空字段和无效处理方式提供中文报错。 |
| [src/nfa.hpp](src/nfa.hpp)、[src/nfa.cpp](src/nfa.cpp) | 解析正则并合并规则 NFA。接受状态记录原规则下标，供子集法处理等长优先级。 |
| [src/dfa.hpp](src/dfa.hpp)、[src/dfa.cpp](src/dfa.cpp) | 对合并后的 NFA 执行子集法，再用等价状态法最小化 DFA。每个接受状态保留优先级最高的规则下标。 |
| [src/scanner.cpp](src/scanner.cpp) | 生成扫描器并执行最长匹配，维护行列，报告词法错误并追加 EOF。 |
| [tests/decl.mc](tests/decl.mc)、[tests/decl.expected.json](tests/decl.expected.json) | 扫描器验收样例及手工填写的预期 Token。 |

## 规则文件格式

每行用两个实际的 Tab 分隔三个字段，依次为 Token 类别、处理方式和正则表达式。处理方式为 `emit` 或 `skip`，分别表示输出 Token 或仅消耗匹配文本。规则读取器兼容 CRLF，跳过空行并保留正则中的空格与反斜杠。

扫描时按最长匹配选规则，等长时采用规则文件中靠前的规则。关键字规则排在 `IDENT` 前，因此 `int` 是关键字，`intx` 整体是一个标识符。正则中的 `\+`、`\*`、`\(` 和 `\)` 匹配对应的字面符号，`\t`、`\r` 和 `\n` 表示制表符、回车和换行。空白规则使用 `skip`，扫描时仍更新行列。

## 跨模块接口

- B 的文法终结符与 `Token.kind` 对齐。标识符用 `IDENT`，整数用 `NUMBER`，默认规则的关键字和符号用源码原文，结束标记用 `EOF`。
- C 使用 `kind` 查语法分析表，用 `lexeme` 读取原文，用 `line` 和 `column` 定位。行列从 1 开始，指向词素首字符。成功扫描后追加一个原文为空的 `EOF`，位置为读完整份源码后的光标。
- D 负责读取规则和源码文件，先把规则文本交给 `generate_lexer(rules)`，再调用 `scanner.scan(source)`。接口契约见[约定 v1](../约定v1.md)。

联调样例是 `int intx = 007;`，用于检查 `intx` 的最长匹配、整数原文的前导零，以及行列号。样例文件在分号后直接结束，因此预期 `EOF` 位于第 1 行第 16 列。

## 独立构建与测试

在 Windows PowerShell 中，从仓库根目录执行以下命令。也可随[整个项目](../README.md)一起构建和测试。

```powershell
cmake -S lexer -B build-lexer -G "Visual Studio 17 2022" -A x64
cmake --build build-lexer --config Release
cmake -E chdir build-lexer ctest -C Release --output-on-failure
```

### 规则读取验证（`minic_lexer`）

已用 MSVC 验证规则读取器能读出 26 条规则，保留空白规则的正则原文，并对无效处理方式给出带正确行号的中文提示。

### NFA 构造验证

NFA 支持字面字符、连接、字符类和范围、分组、选择、重复与转义。各规则的起点通过 ε 边连接到同一总起点，接受状态关联规则文件顺序。构造阶段会报告带规则行号的正则错误，并拒绝能匹配空串的规则。已用规则文件验证 26 条规则的匹配。

### DFA 验证

CTest 的 `minic_dfa` 用全部 26 条规则验证 DFA 匹配，覆盖关键字优先级、标识符、前导零整数、多字符运算符和空白。

最小化先按接受规则分组，再按各字符的目标组细分。测试成对遍历最小化前后的可达状态，核对任意输入对应的接受规则。

### 扫描器验证

CTest 的 `minic_scanner` 使用公开接口扫描 `decl.mc`，并与 `decl.expected.json` 比较。它也检查双字符运算符、最长匹配回退、UTF-8 列号、CRLF、非法词素和 EOF。
