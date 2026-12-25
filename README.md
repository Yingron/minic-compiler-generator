# mini-C 编译器生成器

**[打开在线编译器](https://yingron.github.io/minic-compiler-generator/)** · [命令行用法](integration/README.md) · [浏览器版构建与发布](integration/web/README.md)

项目用 C++17 实现 mini-C 编译器生成器。它读取[词法规则](lexer/rules/minic.lex)和[语法规则](parsergen/grammar/minic.grammar)，生成扫描器和 SLR 分析表。输入 mini-C 源程序后，可以查看 Token、抽象语法树（AST）和三地址代码。

## 在浏览器中试用

打开在线编译器，或下载仓库并解压，保留完整的 `docs/` 目录，双击其中的 `index.html`。网页通过 WebAssembly 在浏览器中编译，源码留在本机。

1. 选择“循环与分支”，点击词法表中的 `==`，查看源码中对应的位置。
2. 在语法树上点击 `If`，沿高亮路径查看它所在的循环体。点击三地址代码第 4 行，查看条件不成立时跳转到的 `L2`。
3. 选择“语法错误”，在 `int x = 1` 末尾补上分号，按 `Ctrl + Enter` 重新编译。
4. 选择“输出语句”，按[规则修改示例](integration/web/README.md#修改输出语句的规则)将 `write(x + 2 * 4);` 改为 `print x + 2 * 4;`，分别观察词法规则和语法规则对编译结果的影响。

各面板的下载按钮可保存源码、Token、AST 的 DOT 文件和三地址代码。项目生成中间代码，不执行 mini-C 程序。

## 在本机编译

需要 CMake 3.16 或更高版本和支持 C++17 的编译器。以下命令适用于 Windows PowerShell 和 Visual Studio 2022，需安装“使用 C++ 的桌面开发”组件。所有命令均在仓库根目录执行。

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
cmake -E chdir build ctest -C Release --output-on-failure
```

默认包含 9 项测试，覆盖词法规则、DFA、扫描器、SLR 建表、语法分析、三地址代码和三组命令行测试。若只需编译程序，可在配置命令末尾加 `-DBUILD_TESTING=OFF` 并跳过测试命令。

### 运行示例

```powershell
.\build\integration\Release\minic.exe --lex lexer/rules/minic.lex --grammar parsergen/grammar/minic.grammar --source integration/examples/demo.mc --out build/demo
```

[默认示例](integration/examples/demo.mc) 包含变量声明、读写、循环、分支和赋值。成功后在 `build/demo/` 查看三个文件。

| 输出 | 示例结果 |
| --- | --- |
| `tokens.json` | 34 个 Token，含最后的 `EOF`，记录类别、词素和行列号 |
| `ast.dot` | 18 个节点的 AST，可用 Graphviz 导出 SVG |
| `ir.tac` | 12 行三地址代码，可对照[预期结果](integration/tests/demo.tac) |

重复运行请更换 `--out` 目录，编译器会拒绝覆盖以上任一同名结果。切换到 Debug 时，将构建命令、测试命令和程序路径中的 `Release` 一并替换为 `Debug`。在 Windows 中文路径下如遇 Ninja 与 MSVC 的临时文件错误，可使用上面的 Visual Studio 生成器和新的构建目录。

Linux 等单配置环境可使用以下命令。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake -E chdir build ctest --output-on-failure
./build/integration/minic --lex lexer/rules/minic.lex --grammar parsergen/grammar/minic.grammar --source integration/examples/demo.mc --out build/demo
```

## 模块与分工

| 成员 | 模块及构建目标 | 职责与输出 |
| --- | --- | --- |
| A · 韩钰 | [词法分析](lexer/README.md) · `minic_lexer` | 用 Thompson 算法、子集法和 DFA 最小化生成扫描器，输出带位置的 Token |
| B · 辛泓毅 | [语法分析表](parsergen/README.md) · `minic_parsergen` | 计算 FIRST、FOLLOW 和 LR(0) 项目集，生成 SLR 的 ACTION、GOTO 表及产生式信息 |
| C · 庞乐鸣 | [语法分析与 AST](parser/README.md) · `minic_parser` | 按表移进、归约，构造 AST，报告语法错误，导出 DOT |
| D · 龚滢蓉 | [中间代码与集成](integration/README.md) · `minic_ir`、`minic` | 遍历 AST 生成三地址代码，串联命令行、端到端测试和[网页演示](integration/web/README.md)，汇总交付材料 |

扫描器和分析表都由外部规则生成。AST 的归约动作依赖 mini-C 文法的 1–37 号产生式。第 20 号产生式默认使用 `write ( Expr ) ;`，也可改用 `write Expr ;`。其他编号或结构变更需要同步调整归约动作和文法校验。接口与节点约定见[模块接口约定](约定v1.md)和 [AST 规格](parser/SPEC.md)。

## 协作与提交

- 各成员从分支开展工作，日常模块 PR 以各自负责的目录为范围，代码、测试和模块说明一并更新。
- 跨模块问题用 Issue 记录最小输入、实际结果和预期结果，由相关模块负责人修复，下游成员参与评审。接口变动时关联各模块的 PR。
- A、B、C 维护各自的报告素材和测试结果，D 负责汇总到 `integration/deliverables/`。网页静态文件位于 `docs/`，发布时只使用该目录。
