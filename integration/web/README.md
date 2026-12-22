# mini-C 浏览器版

## 使用和发布

[网页入口](../../docs/index.html)和运行所需的静态资源都在 `docs/`。下载完整目录后可以直接打开 `index.html`。浏览器需要支持 WebAssembly。

在仓库的 **Settings → Pages → Build and deployment** 中选择 **Deploy from a branch**，选择包含网页的分支和 **/docs**，再点击 **Save**。如果已经合并到 `main`，可以改选 `main`。站内资源使用相对路径，支持 GitHub Pages 的项目子目录。详见 [GitHub Pages 发布源设置](https://docs.github.com/en/pages/getting-started-with-github-pages/configuring-a-publishing-source-for-your-github-pages-site)。

## 代码和生成文件

- `docs/index.html`、`style.css` 和 `app.js` 负责编辑区、示例、Token 定位、语法树和三地址代码展示。
- `docs/compiler.js` 创建独立的内存文件系统，把源码、词法规则和文法交给原有的 `integration/cli/main.cpp`。每次编译只读取本次生成的 `tokens.json`、`ast.dot` 和 `ir.tac`。语法错误时仍可查看已生成的 Token。
- `docs/engine/minic.js` 内嵌 WebAssembly 模块，`docs/engine/inputs.js` 来自 `lexer/rules/minic.lex`、`parsergen/grammar/minic.grammar` 和 `integration/examples/demo.mc`。这两个文件由脚本生成。

## 更新编译器

仅修改界面时直接编辑 `docs/` 下的源文件。修改 C++ 编译器、词法规则、文法或主示例后，在已激活 [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html) 的环境中从仓库根目录运行以下命令。本次构建使用 Emscripten 4.0.15 和 Python 3。

```sh
python integration/web/build.py
```

检查 `docs/engine/` 的两个文件并随源码一同提交。GitHub Pages 直接提供这些文件，发布时无需安装编译工具。

## 快速检查

1. 打开“循环与分支”，确认有 34 个 Token（含 EOF）、18 个语法树节点和 12 行三地址代码。点击第 4 行时应标出第 12 行的 `L2`。
2. 在“生成规则”中切换到 `print` 并同步替换源码，检查词素变为 `print`，类别仍为 `write`。
3. 选择“语法错误”，确认错误指向第 1 行第 10 列。补上分号并重新编译，检查语法树恢复显示。
