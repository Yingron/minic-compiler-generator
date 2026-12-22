# 语法分析驱动与 AST

负责人为 C（庞乐鸣）。`minic_parser` 使用[词法分析器](../lexer/README.md)输出的 Token 和 [SLR 生成器](../parsergen/README.md)提供的分析表。驱动程序按 ACTION、GOTO 表移进和归约，在归约时构造抽象语法树，交给[中间代码生成器](../integration/README.md)。

## 从 Token 到语法树

以 [handoff.mc](../integration/examples/handoff.mc) 为例，`int x = 10 - 3;` 先构造减法节点，再把它作为变量声明的初值。随后 `write(x);` 生成输出节点。两条语句按源码顺序成为 `Program` 的子节点。

| 文件 | 接口和职责 |
| --- | --- |
| [parser.hpp](include/minic/parser/parser.hpp) | `minic::parse(tokens, table)` 返回 `Ast`。传入第三个参数 `&trace` 可记录每一步的状态栈、符号栈、剩余输入及动作。 |
| [parser.cpp](src/parser.cpp) | 检查输入和产生式签名，维护状态栈与语义栈，执行归约动作，报告语法错误。 |
| [ast.hpp](include/minic/parser/ast.hpp) | 定义节点类型和字段。AST 自行持有节点，可以在 Token 和分析表释放后继续使用。 |
| [dot_writer.cpp](src/dot_writer.cpp) | `minic::write_dot(ast, path)` 将节点和父子关系写入 Graphviz DOT 文件。 |

输入序列必须以唯一的 `EOF` 结尾。若 ACTION 表没有相应动作，驱动抛出 `minic::SyntaxError`，包含行列号、Token 类别和词素。归约动作按 mini-C 的产生式编号选择，修改语法结构时需要同步更新对应动作。节点约定和归约映射见 [SPEC.md](SPEC.md)。

## 查看 AST

打开[在线编译器](https://yingron.github.io/minic-compiler-generator/)，输入 `write(1 + 2 * 3);` 后编译。加法节点的右子树应为乘法。删去右括号后再次编译，查看分号处的错误定位。

也可用[命令行](../integration/README.md)导出 `ast.dot`。若已运行根目录的示例并安装 Graphviz，可执行以下命令。

```powershell
dot -Tsvg build/demo/ast.dot -o build/demo/ast.svg
```

## 测试

本模块依赖词法库和建表库。按[根目录说明](../README.md)构建 Release 后，从仓库根目录单独运行语法驱动测试。

```powershell
cmake -E chdir build ctest -C Release -R "^minic_parser$" --output-on-failure
```

[测试用例](tests/parser_tests.cpp)覆盖优先级、空程序、悬空 `else`、控制流、语法报错、提前出现的 `EOF`、产生式签名、分析轨迹和 DOT 输出。Graphviz 可用时还会检查渲染后的 SVG。
