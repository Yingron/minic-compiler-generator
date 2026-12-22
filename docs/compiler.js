"use strict";

function lexerRules(alias) {
  return alias ? inputs.lex.replace("write\temit\twrite", "write\temit\tprint") : inputs.lex;
}

// The CLI refuses to overwrite output files. A new instance gives each run
// its own in-memory filesystem, including runs that stop at a syntax error.
async function compileSource(source, alias) {
  if (new TextEncoder().encode(source).length > 4096 || source.includes("\0")) {
    return { ok: false, error: "演示页仅接受不超过 4096 字节且不含空字符的源码。" };
  }
  const errors = [];
  const { FS, callMain } = await createMiniC({
    noInitialRun: true,
    print: () => {},
    printErr: (line) => errors.push(line),
  });

  FS.writeFile("minic.lex", lexerRules(alias));
  FS.writeFile("minic.grammar", inputs.grammar);
  FS.writeFile("demo.mc", source);
  const status = callMain([
    "--lex",
    "minic.lex",
    "--grammar",
    "minic.grammar",
    "--source",
    "demo.mc",
    "--out",
    "out",
  ]);

  function read(name) {
    const path = "out/" + name;
    return FS.analyzePath(path).exists ? FS.readFile(path, { encoding: "utf8" }) : null;
  }

  const raw = read("tokens.json");
  const dot = read("ast.dot");
  const tac = read("ir.tac");
  const ok = status === 0 && raw !== null && dot !== null && tac !== null;
  return {
    ok,
    raw,
    dot,
    tac,
    tokens: raw ? JSON.parse(raw) : null,
    error: ok ? "" : errors.join("\n").trim() || "编译器未生成完整的输出文件。",
  };
}
