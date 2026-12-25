# mini-C 浏览器版

**[打开在线编译器](https://yingron.github.io/minic-compiler-generator/)** · [命令行版本](../README.md)

使用支持 WebAssembly 的浏览器。离线时下载仓库并解压，保留完整的 [docs/](../../docs/) 目录，直接打开其中的 `index.html`。两种方式都在浏览器内运行 C++ 编译器，无需启动服务器。

## 操作与验证

1. “循环与分支”包含 34 个 Token（含 EOF）、18 个 AST 节点和 12 行三地址代码。点击第 4 行应标出第 12 行的 `L2`。
2. 选择“词法错误”，检查第 1 行第 9 列的 `@`。把它改为 `7` 后重新编译。
3. 选择“语法错误”，检查 EOF 定位到第 1 行第 10 列。补上分号后按 `Ctrl + Enter` 重新编译。
4. 可分别下载源程序、Token JSON、AST DOT 和三地址代码。切换示例会重置编辑区，请先保存需要保留的修改。

### 修改输出语句的规则

1. 选择“输出语句”，保留第一行 `int x = 3;`，把第二行的 `write` 改成 `print`。点击“编译”，此时 `print` 被识别为 `IDENT`，语法分析在左括号处报错。
2. 打开“编辑规则”中的“词法规则”，将第 6 条规则的最后一列改为 `print`，点击“应用并编译”。现在第二行可以通过编译，词素为 `print`，类别为 `write`。
3. 把第二行改成 `print x + 2 * 4;` 并编译。第 2 行第 7 列提示需要左括号。
4. 打开“编辑规则”中的“语法规则”，将第 20 号产生式的右部从 `write ( Expr ) ;` 改为 `write Expr ;`，点击“应用并编译”。文法使用 Token 类别 `write`。同一段源码现在通过编译，生成的 AST 和三地址代码与最初的示例一致。

```text
x = 3
%t1 = 2 * 4
%t2 = x + %t1
write %t2
```

应用规则或点击“恢复两项默认规则”都会保留当前源码并重新编译。恢复后重新选择“循环与分支”即可继续演示。刷新页面会重置规则和源码。

网页仅开放输出关键字和上述两种产生式右部。关键字限 1–24 个字符，以英文字母或下划线开头，后续可含数字，不能占用其他保留字。点击“查看全部规则”可查看完整文件。网页接受最多 4096 字节的 UTF-8 源码，不接受空字符。要指定其他规则文件，请使用[命令行版本](../README.md)。

## GitHub Pages

仓库的发布源为 **Settings → Pages → Deploy from a branch → main → /docs**。GitHub Pages 将所选目录作为站点根目录。仓库中的 [docs/index.html](../../docs/index.html) 对应 [项目首页](https://yingron.github.io/minic-compiler-generator/)，公开网址无需追加 `/docs/`。

如果首页显示仓库说明，先查看 [Actions 部署记录](https://github.com/Yingron/minic-compiler-generator/actions) 中最新的 `pages build and deployment` 是否完成，并核对发布分支和目录。再用无痕窗口打开[入口文件](https://yingron.github.io/minic-compiler-generator/index.html)，对比首页。若入口正常，可在首页按 `Ctrl + F5` 强制刷新。详见 [GitHub Pages 发布源说明](https://docs.github.com/en/pages/getting-started-with-github-pages/configuring-a-publishing-source-for-your-github-pages-site)。

## 更新网页和编译器

| 文件 | 用途 |
| --- | --- |
| [index.html](../../docs/index.html)、[style.css](../../docs/style.css)、[app.js](../../docs/app.js) | 布局、示例、源码定位、语法树绘制和三地址代码跳转 |
| [compiler.js](../../docs/compiler.js) | 每次编译创建独立的内存文件系统，调用 [CLI 入口](../cli/main.cpp)，读取本次的三个输出文件 |
| `docs/engine/minic.js` | 包含 WebAssembly 的编译器，由构建脚本生成 |
| `docs/engine/inputs.js` | 由[词法规则](../../lexer/rules/minic.lex)、[文法](../../parsergen/grammar/minic.grammar)和[主示例](../examples/demo.mc)生成 |

只改界面时，编辑 `docs/` 下的对应源文件即可。修改 C++ 编译器、规则、文法或主示例后，在已激活 [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html) 的环境中从仓库根目录运行[构建脚本](build.py)。仓库中的浏览器版本使用 Emscripten 4.0.15 和 Python 3 构建。

```sh
python integration/web/build.py
```

检查 `docs/engine/` 下两个生成文件的变化，并将更新后的文件随源码提交。Pages 直接发布静态文件，修改 C++ 代码后需要自行重新构建浏览器版本。
