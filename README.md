# mini-C 编译器生成器

本仓库用于编译原理期末项目。给定词法规则和上下文无关文法，项目分别生成词法分析器和 SLR 分析表。分析 mini-C 源程序时，词法分析器输出 Token 序列，语法分析驱动程序根据分析表构造抽象语法树（AST），最后由中间代码模块遍历 AST 生成三地址代码。

## 可视化演示

下载仓库后，直接用浏览器打开 [docs/index.html](docs/index.html)。可切换五个示例，修改源码后按 `Ctrl + Enter` 重新编译。点击 Token 可以定位源码，点击语法树节点可以查看父节点路径，点击跳转指令可以查看目标位置。

浏览器通过 WebAssembly 运行项目中的 C++ 编译器，源码留在本机。网页展示生成的三地址代码，不执行 mini-C 程序。发布到 GitHub Pages 时选择包含网页的分支和 `/docs` 目录。详见[网页发布与重新构建](integration/web/README.md)。

## 统一构建与测试

项目要求 CMake 3.16 或更高版本及支持 C++17 的编译器。以下命令已在 Windows、CMake 4.3.2 和 Visual Studio 2022 下验证。安装“使用 C++ 的桌面开发”组件后，在仓库根目录打开 PowerShell 并执行以下命令。

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
cmake -E chdir build ctest -C Debug --output-on-failure
```

构建 Release 时将后两行的 `Debug` 同时改为 `Release`。只构建库和程序时，在配置命令末尾加 `-DBUILD_TESTING=OFF`。使用单配置生成器时，配置命令改为 `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug`。

在 Windows 中文路径下，如果 Ninja 和 MSVC 在编译器自检时报告 D8050 或临时文件链接错误，请换用上面的 Visual Studio 生成器，并指定新的构建目录。

| 目标 | 当前构建内容 | 后续接入 |
| --- | --- | --- |
| `minic_lexer` | 词法规则读取器及其测试，扫描入口仍只有声明 | 在 [lexer/CMakeLists.txt](lexer/CMakeLists.txt) 的库目标中追加自动机和扫描源码。 |
| `minic_parsergen` | SLR 分析表生成器及其测试 | 由 [parsergen/CMakeLists.txt](parsergen/CMakeLists.txt) 维护。 |
| `minic_parser` | 暂无源码，配置时跳过 | 在 [parser/CMakeLists.txt](parser/CMakeLists.txt) 的 `parser_sources` 中登记实现文件，自动链接前两个库。 |
| `minic` | 暂无命令行入口，配置时跳过 | 在 [integration/CMakeLists.txt](integration/CMakeLists.txt) 的 `minic_sources` 中登记含 `main` 的入口和 IR 源码，自动链接三个库。 |

模块源码路径相对于各自的目录。新增实现后重新配置即可，根目录无需重复登记。
词法分析和语法分析部分也可独立构建。把上述命令中的 `-S .` 换成 `-S lexer` 或 `-S parsergen`，并将三条命令的构建目录统一换成 `build-lexer-only` 或 `build-parsergen-only`。

## 成员分工与提交范围

| 成员 | 唯一提交目录 | 负责工作 | 交付给谁 |
| --- | --- | --- | --- |
| A · 韩钰 | [lexer/](lexer/) | 从正则规则构造 NFA，经子集法和 DFA 最小化生成词法分析器；扫描源程序，报告词法错误 | 向 C 提供带源码位置的 Token 序列 |
| B · 星虹熠 | [parsergen/](parsergen/) | 维护 mini-C 文法，计算 FIRST/FOLLOW 集与 LR(0) 项目集，生成 SLR 的 ACTION/GOTO 表并处理冲突 | 向 C 提供带编号的产生式和分析表 |
| C · 庞乐鸣 | [parser/](parser/) | 执行移进和归约，在归约时构造 AST，报告语法错误并输出 AST 可视化结果 | 向 D 提供 AST 及节点字段说明 |
| D · 龚滢蓉 | [integration/](integration/) | 遍历 AST 生成三地址代码，串联各模块，维护端到端测试、答辩示例并汇总材料 | 向全组提供运行入口、演示输出和提交材料 |

## 目录结构

| 模块 | 子目录及职责 |
| --- | --- |
| `lexer/` | `rules/` 存放 mini-C 词法规则；`src/` 存放自动机构造、生成器和扫描实现；`tests/` 存放词法用例与预期 Token。 |
| `parsergen/` | `grammar/` 存放文法及产生式编号；`src/` 存放项目集、分析表生成和冲突处理实现；`tests/` 存放小文法及预期表项。 |
| `parser/` | `src/` 存放移进归约、语法报错、AST 构造和可视化实现；`tests/` 存放驱动测试及预期 AST、错误位置。 |
| `integration/` | `ir/` 存放三地址代码生成实现；`cli/` 存放全流程入口；`examples/` 存放演示源程序；`tests/` 存放端到端用例；`deliverables/` 汇总设计文档、答辩 PPT 和演示输出。 |

每个模块的 README 由该模块负责人维护，记录输入、输出、运行方法和验收示例。根目录 README 提供全组导航。全流程运行说明见 [集成模块](integration/README.md)。

## 模块如何对接

1. **Token（A → C）**：每个 Token 包含类别 `kind`、原文 `lexeme`、行号 `line` 和列号 `column`。A 与 B 对齐终结符名称和输入结束标记，C 使用同一套名称查 ACTION 表。
2. **分析表（B → C）**：B 提供开始状态、产生式编号及左右部、ACTION 和 GOTO。C 遇到归约动作时按编号选择产生式。对悬空 `else`，B 在相应冲突处选择移进，使其匹配最近的未配对 `if`。
3. **AST（C → D）**：C 维护节点种类、字段和子节点顺序。C、D 先用 `int x = 1; write(x);` 核对声明、初始化和输出节点，再扩展到条件分支和循环。

## 如何提交

- 每人从分支开展工作。日常开发的一个 PR 只涉及负责人名下的一个顶层目录，代码、测试和模块文档随模块一起提交。
- 跨模块问题用 Issue 记录最小输入、实际结果与预期结果。由对应目录的负责人修复，下游成员参与评审。接口发生变化时，各负责人分别提交自己目录中的改动，并在 PR 中相互关联。
- A、B、C 在各自模块内维护报告素材及测试结果，由 D 汇总到 `integration/deliverables/`。演示程序应覆盖声明、赋值、条件分支、循环和输入输出，保存 Token、AST 图和三地址代码。
