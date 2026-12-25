"use strict";
const examples = [
  { title: "循环与分支", source: inputs.demo },
  { title: "运算优先级", source: "int result = 10 - 3 - 2 * 2;\nwrite(result);\n" },
  {
    title: "悬空 else",
    source: "int a = 1;\nint b = 0;\nif (a)\n    if (b) write(1);\n    else write(2);\n",
  },
  { title: "词法错误", source: "int x = @;\nwrite(x);\n", fix: "把 @ 换成整数，例如 7。" },
  { title: "语法错误", source: "int x = 1", fix: "在数字 1 后补一个分号。" },
  { title: "输出语句", source: "int x = 3;\nwrite(x + 2 * 4);" },
];

const $ = (id) => document.getElementById(id),
  all = (q) => [...document.querySelectorAll(q)];
const esc = (x) =>
  String(x).replace(
    /[&<>"']/g,
    (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[c],
  );
const icon = (n) =>
  '<svg class="ico" aria-hidden="true" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"><use href="#' +
  n +
  '"/></svg>';
all("[data-ico]").forEach((e) => {
  if (e.tagName === "I") e.outerHTML = icon(e.dataset.ico);
  else e.insertAdjacentHTML("afterbegin", icon(e.dataset.ico));
});
const src = $("src"),
  svg = $("svg");
let sample = 0,
  keyword = "write",
  writeRhs = standardRhs,
  seq = 0,
  result = null,
  mark = null;
$("mode").innerHTML = "<i></i>" + "浏览器实时编译";
$("run").innerHTML = icon("play") + "编译 <kbd>Ctrl ↵</kbd>";

$("examples").innerHTML = examples
  .map(
    (e, i) =>
      '<button class="' + (e.fix ? "err" : "") + '" data-ex="' + i + '">' + esc(e.title) + "</button>",
  )
  .join("");
function exampleSource() {
  const code = examples[sample].source;
  return code.replace(/\bwrite\b/g, keyword);
}
function paint() {
  const lines = src.value.split("\n");
  $("numbers").textContent = lines.map((s, i) => i + 1).join("\n") + "\n\n";
  let rex = /[a-zA-Z_]\w*|\d+|==|!=|<=|>=|./gu;
  $("paint").innerHTML =
    lines
      .map((s, i) => {
        let j = 0,
          html = "";
        for (const m of s.matchAll(rex)) {
          const x = m[0],
            cl = /^(if|else|while|int)$/.test(x)
              ? "key"
              : (x === "read" || x === keyword)
                ? "fn"
                : /^\d/.test(x)
                  ? "num"
                  : /^[=<>!+*/-]/.test(x)
                    ? "op"
                    : "";
          let chunk = cl ? '<span class="' + cl + '">' + esc(x) + "</span>" : esc(x);
          if (mark && mark.line === i + 1 && mark.column === j + 1)
            chunk = '<mark class="' + (mark.bad ? "invalid" : "") + '">' + esc(x) + "</mark>";
          html += chunk;
          j += Array.from(x).length;
        }
        if (mark && mark.line === i + 1 && mark.column === j + 1)
          html += '<mark class="' + (mark.bad ? "invalid" : "") + '"> </mark>';
        return html;
      })
      .join("\n") + "\n";
  syncScroll();
}
function syncScroll() {
  $("paint").scrollTop = src.scrollTop;
  $("paint").scrollLeft = src.scrollLeft;
  $("numbers").scrollTop = src.scrollTop;
}
src.onscroll = syncScroll;
function locate(t, bad = false) {
  mark = { ...t, bad };
  paint();
  const lh = parseFloat(getComputedStyle(src).lineHeight),
    y = (t.line - 1) * lh;
  if (y + lh + 14 > src.scrollTop + src.clientHeight || y < src.scrollTop)
    src.scrollTop = Math.max(0, y - src.clientHeight / 3);
  const el = $("paint").querySelector("mark");
  if (el) {
    const x = el.offsetLeft;
    if (x < src.scrollLeft + 52 || x + el.offsetWidth > src.scrollLeft + src.clientWidth - 8)
      src.scrollLeft = Math.max(0, x - src.clientWidth / 2);
  }
  syncScroll();
}
function tokens(ts) {
  $("nTok").textContent = ts ? ts.length + " 个 Token" : "";
  $("tokens").scrollTop = 0;
  if (!ts) {
    $("tokens").innerHTML =
      '<div class="empty">' + (result ? "未生成 Token 序列" : "等待编译") + "</div>";
    return;
  }
  $("tokens").innerHTML =
    "<table><thead><tr><th>类别</th><th>词素</th><th>行</th><th>列</th></tr></thead><tbody>" +
    ts
      .map((t, i) => {
        const color =
          t.kind === "IDENT"
            ? "id"
            : t.kind === "NUMBER"
              ? "literal"
              : /^[a-z]/.test(t.kind)
                ? "kw"
                : "sym";
        return (
          '<tr tabindex="0" data-pos="' +
          i +
          '"><td>' +
          esc(t.kind) +
          '</td><td class="' +
          color +
          '">' +
          esc(t.lexeme || "∅") +
          "</td><td>" +
          t.line +
          "</td><td>" +
          t.column +
          "</td></tr>"
        );
      })
      .join("") +
    "</tbody></table>";
  all("tr[data-pos]").forEach((e) => {
    e.onclick = () => {
      all("tr.selected").forEach((r) => r.classList.remove("selected"));
      e.classList.add("selected");
      locate(ts[+e.dataset.pos]);
    };
    e.onkeydown = (a) => {
      if (a.key === "Enter") e.click();
    };
  });
}
function focusToken(i) {
  const row = document.querySelector('tr[data-pos="' + i + '"]');
  if (!row) return;
  row.click();
  const box = $("tokens");
  box.scrollTop +=
    row.getBoundingClientRect().top - box.getBoundingClientRect().top - box.clientHeight / 2;
}
src.onclick = () => {
  if (!result?.tokens || src.selectionStart !== src.selectionEnd) return;
  const prefix = src.value.slice(0, src.selectionStart).split("\n"),
    col = prefix[prefix.length - 1].length + 1;
  focusToken(
    result.tokens.findIndex(
      (t) =>
        t.line === prefix.length && t.column <= col && col < t.column + Math.max(1, t.lexeme.length),
    ),
  );
};
const meaning = {
  Program: "程序根节点，子节点按源码顺序排列",
  Read: "从输入中读取变量",
  Write: "输出表达式的值",
  VarDecl: "声明整型变量",
  Assign: "把右侧表达式赋给变量",
  Block: "按顺序执行块内语句",
  If: "依次为条件、成立分支和可选的否则分支",
  While: "左侧是循环条件，右侧是循环体",
  Integer: "整型常量，保留原始词素",
  Identifier: "引用变量",
  Binary: "二元运算，两个孩子依次为左右操作数",
};
let view, baseBox, drag;
function setView() {
  if (view) svg.setAttribute("viewBox", view.join(" "));
}
function fit() {
  if (!baseBox) return;
  view = baseBox.slice();
  setView();
}
function zoom(f) {
  if (!view) return;
  const k = (Math.max(0.12, Math.min(2, (view[2] * f) / baseBox[2])) * baseBox[2]) / view[2];
  view = [
    view[0] + (view[2] * (1 - k)) / 2,
    view[1] + (view[3] * (1 - k)) / 2,
    view[2] * k,
    view[3] * k,
  ];
  setView();
}
$("plusBtn").onclick = () => zoom(0.78);
$("minusBtn").onclick = () => zoom(1.28);
$("fitBtn").onclick = fit;
$("expand").onclick = () => {
  document.querySelector(".tree").classList.toggle("expanded");
  fit();
};
svg.onpointerdown = (e) => {
  if (!view || e.target.closest(".node")) return;
  drag = [e.clientX, e.clientY, view.slice()];
  svg.setPointerCapture(e.pointerId);
  svg.classList.add("drag");
};
svg.onpointermove = (e) => {
  if (!drag) return;
  const scale = svg.getScreenCTM().a;
  view[0] = drag[2][0] + (drag[0] - e.clientX) / scale;
  view[1] = drag[2][1] + (drag[1] - e.clientY) / scale;
  setView();
};
svg.onpointerup = svg.onpointercancel = () => {
  drag = null;
  svg.classList.remove("drag");
};
function draw(dot) {
  svg.replaceChildren();
  view = baseBox = drag = null;
  $("nTree").textContent = "";
  $("info").textContent = "";
  $("legend").hidden = !dot;
  if (!dot) return;
  const nodes = [],
    edges = [];
  for (const line of dot.split("\n")) {
    let m = line.match(/^\s*n(\d+) \[label="(.*)"\];/);
    if (m) {
      const [kind, val = ""] = m[2].split("\\n"),
        detail = val.replace(/^(name|op) = /, "");
      const type =
        { Program: "root", Binary: "binary", Integer: "integer", Identifier: "ident" }[kind] ||
        "statement";
      const text =
        type === "statement"
          ? kind + (detail && !detail.includes(" statements") ? " " + detail : "")
          : type === "root"
            ? kind
            : detail;
      const short = text.length > 16 ? text.slice(0, 14) + "…" : text;
      nodes[+m[1]] = {
        id: +m[1],
        kind,
        detail,
        type,
        short,
        w: Math.max(40, short.length * 9.8 + 25),
        kids: [],
      };
    } else if ((m = line.match(/n(\d+) -> n(\d+);/))) edges.push([+m[1], +m[2]]);
  }
  if (!nodes[0]) throw new Error("无法读取 ast.dot");
  for (const [a, b] of edges) {
    nodes[a].kids.push(nodes[b]);
    nodes[b].parent = nodes[a];
  }
  // Pack the contours of sibling subtrees without changing the child order in the DOT file.
  function place(n, d) {
    n.y = d * 76;
    n.x = 0;
    const left = [],
      right = [];
    for (const c of n.kids) {
      const [lo, hi] = place(c, d + 1);
      let dx = 0;
      for (let k = 0; k < lo.length && k < right.length; k++) dx = Math.max(dx, right[k] + 17 - lo[k]);
      c.x = dx;
      lo.forEach((v, k) => {
        left[k] = Math.min(left[k] ?? Infinity, v + dx);
        right[k] = Math.max(right[k] ?? -Infinity, hi[k] + dx);
      });
    }
    const middle = n.kids.length ? (n.kids[0].x + n.kids[n.kids.length - 1].x) / 2 : 0;
    n.kids.forEach((c) => (c.x -= middle));
    return [
      [-n.w / 2, ...left.map((a) => a - middle)],
      [n.w / 2, ...right.map((a) => a - middle)],
    ];
  }
  const [lo, hi] = place(nodes[0], 0);
  let left = Math.min(...lo),
    right = Math.max(...hi),
    wide = right - left;
  const xScale = wide < 380 ? Math.min(1.38, 390 / Math.max(wide, 1)) : 1;
  for (const n of nodes) n.x = (n.parent?.x || 0) + n.x * xScale;
  left = Math.min(...nodes.map((n) => n.x - n.w / 2));
  right = Math.max(...nodes.map((n) => n.x + n.w / 2));
  baseBox = [left - 20, -38, right - left + 40, 76 * lo.length];
  fit();
  const seg = edges
    .map(([a, b]) => {
      const m = nodes[a],
        n = nodes[b],
        y = m.y + 38;
      return (
        '<path class="edge" data-to="' +
        b +
        '" d="M' +
        m.x +
        " " +
        (m.y + 18) +
        " C " +
        m.x +
        " " +
        y +
        " " +
        n.x +
        " " +
        y +
        " " +
        n.x +
        " " +
        (n.y - 18) +
        '"/>'
      );
    })
    .join("");
  svg.innerHTML =
    seg +
    nodes
      .map(
        (n) =>
          '<g role="button" tabindex="0" class="node ' +
          n.type +
          '" data-n="' +
          n.id +
          '" transform="translate(' +
          n.x +
          " " +
          n.y +
          ')"><title>' +
          esc(n.kind + " " + n.detail) +
          '</title><rect x="' +
          -n.w / 2 +
          '" y="-18" width="' +
          n.w +
          '" height="36" rx="' +
          (n.type === "binary" ? 17 : 9) +
          '"/><text y="0">' +
          esc(n.short) +
          "</text></g>",
      )
      .join("");
  $("nTree").textContent = nodes.length + " 个节点";
  $("info").textContent = "点击节点查看含义，拖动空白处移动语法树";
  function highlight(n) {
    all("#svg .marked,#svg .hot").forEach((e) => e.classList.remove("marked", "hot"));
    $("info").textContent = n.kind + (n.detail ? "  " + n.detail : "") + "　" + meaning[n.kind];
    while (n) {
      svg.querySelector('[data-n="' + n.id + '"]').classList.add("marked");
      svg.querySelector('[data-to="' + n.id + '"]')?.classList.add("hot");
      n = n.parent;
    }
  }
  all("#svg .node").forEach((e) => {
    e.onclick = () => highlight(nodes[+e.dataset.n]);
    e.onkeydown = (a) => {
      if (a.key === "Enter") highlight(nodes[+e.dataset.n]);
    };
  });
}
function explain(h, t) {
  $("explain").innerHTML = "<h3>" + esc(h) + "</h3><p>" + esc(t) + "</p>";
}
function tac(code) {
  const box = $("tacList");
  box.scrollTop = 0;
  $("nTac").textContent = "";
  if (code == null) {
    box.innerHTML = '<div class="empty">' + (result ? "未生成三地址代码" : "等待编译") + "</div>";
    explain("生成条件", "词法和语法分析成功后，编译器遍历语法树生成三地址代码。");
    return;
  }
  const lines = code.trim() ? code.trim().split("\n") : [];
  $("nTac").textContent = lines.length + " 行";
  if (!lines.length) {
    box.innerHTML = '<div class="empty">当前程序无需生成指令</div>';
    explain("空指令序列", "空程序和无初值的变量声明不产生赋值指令。");
    return;
  }
  const targets = lines.map((l) => {
    const name = l.match(/\bgoto (L\d+)$/);
    return name ? lines.indexOf(name[1] + ":") : -1;
  });
  box.innerHTML = lines
    .map((l, i) => {
      const parts = l
        .split(" ")
        .map(
          (x) =>
            '<span class="' +
            (/^L\d+:?$/.test(x)
              ? "tag"
              : /^%/.test(x)
                ? "temp"
                : /^(read|write|ifz|goto)$/.test(x)
                  ? "instruction"
                  : /^\d+$/.test(x)
                    ? "literal"
                    : "") +
            '">' +
            esc(x) +
            "</span>",
        )
        .join(" ");
      return (
        '<button class="tacLine" data-i="' +
        i +
        '"><span class="idx">' +
        (i + 1) +
        '</span><span class="line">' +
        parts +
        "</span>" +
        (targets[i] === -1 ? "" : icon(targets[i] < i ? "up" : "jump")) +
        "</button>"
      );
    })
    .join("");
  const rows = all(".tacLine");
  function select(i) {
    rows.forEach((e, j) => {
      e.classList.toggle("active", j === i);
      e.classList.toggle("target", j === targets[i]);
    });
    const s = lines[i],
      words = s.split(" "),
      j = targets[i];
    if (j >= 0) {
      const label = lines[j].slice(0, -1);
      if (words[0] === "ifz")
        explain(
          "条件跳转",
          "如果 " +
            words[1] +
            " 为 0，就跳到第 " +
            (j + 1) +
            " 行的 " +
            label +
            "。否则继续执行下一行。",
        );
      else if (j < i)
        explain(
          "循环回边",
          "第 " +
            (i + 1) +
            " 行跳回第 " +
            (j + 1) +
            " 行的 " +
            label +
            "，用更新后的变量重新计算循环条件。",
        );
      else explain("无条件跳转", "跳到第 " + (j + 1) + " 行的 " + label + "，跳过另一条分支。");
    } else if (s.endsWith(":"))
      explain("跳转标签", s.slice(0, -1) + " 标记一处跳转目标，本身不修改变量。");
    else if (words[0] === "read")
      explain("输入指令", "程序执行到这里时，将输入值写入变量 " + words[1] + "。");
    else if (words[0] === "write") explain("输出指令", "程序执行到这里时，输出 " + words[1] + " 的值。");
    else if (words.length === 5)
      explain(
        "二元运算",
        "计算 " + words.slice(2).join(" ") + "，把结果存入临时变量 " + words[0] + "。",
      );
    else explain("赋值", "把 " + words[2] + " 的值写入 " + words[0] + "。");
  }
  rows.forEach((r, i) => (r.onclick = () => select(i)));
  select(
    Math.max(
      0,
      targets.findIndex((j, i) => j >= 0 && j < i),
    ),
  );
}

function state(s, k = "good") {
  $("state").dataset.kind = k;
  $("state").innerHTML = (k === "good" ? icon("ok") : '<i class="lamp"></i>') + esc(s);
}
function show(data, pending) {
  result = data;
  mark = null;
  paint();
  for (const b of all("[data-save]"))
    b.disabled = b.dataset.save !== "source" && data?.[b.dataset.save] == null;
  const success = !!data?.ok;
  all(".tree .tools button").forEach((b) => (b.disabled = !success));
  tokens(data?.tokens);
  tac(data?.tac);
  draw(data?.dot);
  const diag = $("diag");
  diag.hidden = success;
  if (success) {
    state("编译成功");
    if (keyword !== "write") focusToken(data.tokens.findIndex((t) => t.kind === "write" && t.lexeme === keyword));
    return;
  }
  if (!data) {
    state(pending, "wait");
    diag.innerHTML =
      '<div class="empty">' +
      esc(pending === "编译中" ? "正在浏览器中编译…" : "源码已更新，请点击编译或按 Ctrl + Enter") +
      "</div>";
    $("info").textContent = "";
    return;
  }
  const msg = data.error || "无可用的编译结果",
    lex = msg.startsWith("词法分析"),
    syntax = msg.startsWith("语法分析"),
    pos = msg.match(/第\s*(\d+)\s*行第\s*(\d+)\s*列/);
  const title = lex ? "词法错误" : syntax ? "语法错误" : "编译未完成";
  state(title, "bad");
  if (pos) locate({ line: +pos[1], column: +pos[2] }, true);
  const detail = pos ? "第 " + pos[1] + " 行，第 " + pos[2] + " 列" : "";
  const fix = (src.value === exampleSource() && examples[sample].fix) || "检查标出的位置和相邻词素。";
  diag.innerHTML =
    '<div style="min-width:0"><b>' +
    esc(title + "　" + detail) +
    "</b><p>" +
    esc(msg) +
    "</p>" +
    (pos
      ? "<pre>" +
        esc(src.value.split("\n")[pos[1] - 1] || "") +
        "\n" +
        esc(" ".repeat(Math.max(0, pos[2] - 1))) +
        "^</pre><p>" +
        esc(fix) +
        "</p>"
      : "") +
    "</div>";
  $("info").textContent = lex
    ? "扫描器遇到非法词素，分析停止。"
    : syntax
      ? "Token 已生成，语法分析未能构造完整的树。"
      : "请检查源码和浏览器提示。";
}
function resetEditor(code) {
  src.value = code;
  src.scrollTop = src.scrollLeft = 0;
  mark = null;
  paint();
}
async function run() {
  const id = ++seq;
  const code = src.value;
  show(null, "编译中");
  $("run").disabled = true;
  try {
    const data = await compileSource(code, keyword, writeRhs);
    if (id === seq) show(data);
  } catch (error) {
    console.error(error);
    if (id === seq)
      show({
        ok: false,
        error: "无法运行浏览器编译器。请确认浏览器支持 WebAssembly，并检查网页文件是否完整。",
      });
  } finally {
    if (id === seq) $("run").disabled = false;
  }
}
function updateRules() {
  const changed = keyword !== "write" || writeRhs !== standardRhs;
  $("rules").classList.toggle("on", changed);
  $("currentRules").textContent = "输出语句　" + writeRhs.replace("write", keyword);
  $("files").textContent = "minic.lex　+　minic.grammar" + (changed ? "　（已修改）" : "　（默认规则）");
  $("hintLine").textContent = "点击 Token 定位源代码，点击指令查看跳转";
}
function load(i) {
  sample = i;
  all("[data-ex]").forEach((b, j) => {
    b.classList.toggle("on", j === i);
    b.setAttribute("aria-pressed", i === j);
  });
  resetEditor(exampleSource());
  updateRules();
  run();
}
all("[data-ex]").forEach((b) => (b.onclick = () => load(+b.dataset.ex)));
src.oninput = () => {
  ++seq;
  $("run").disabled = false;
  show(null, "待编译");
};
src.onkeydown = (e) => {
  if (e.key === "Tab") {
    e.preventDefault();
    src.setRangeText("    ", src.selectionStart, src.selectionEnd, "end");
    src.oninput();
  }
};
$("restore").onclick = () => load(sample);
$("run").onclick = run;
const modal = $("modal"),
  body = $("modalContent");
function openModal(title, html) {
  $("modalTitle").textContent = title;
  body.innerHTML = html;
  modal.showModal();
}
$("close").onclick = () => modal.close();
modal.onclick = (e) => {
  if (e.target === modal) modal.close();
};
$("rules").onclick = () => {
  openModal("编辑生成规则", `
    <div class="row tabs">
      <button id="lexView">词法规则　minic.lex</button>
      <button id="grammarView">语法规则　minic.grammar</button>
      <div class="grow"></div>
      <button id="overview">查看全部规则</button>
    </div>
    <div id="lineEditor">
      <p id="ruleInfo"></p>
      <div class="ruleArea">
        <pre id="beforeRow"></pre>
        <div class="codeRow"><code id="prefix"></code><input aria-label="当前规则" spellcheck="false" autocomplete="off" id="ruleEdit"></div>
        <pre id="afterRow"></pre>
      </div>
      <div id="helpLine"></div>
      <div class="previewLine"><span>修改前</span><code id="current"></code></div>
      <div class="previewLine"><span>修改后</span><code id="future"></code></div>
    </div>
    <pre id="allRules" hidden></pre>
    <div class="row bottom">
      <button id="defaults" class="plain">恢复两项默认规则</button>
      <div class="grow"></div>
      <span id="msg" role="status"></span>
      <button id="applyRules" class="primary">应用并编译</button>
    </div>`);
  let grammar = false;
  const box = $("ruleEdit"), both = $("applyRules");
  let lexDraft = keyword, grammarDraft = writeRhs;
  const clean = () => box.value.trim().replace(/\s+/g," ");
  const render = () => {
    if (grammar) grammarDraft = clean(); else lexDraft = clean();
    const error = !/^[A-Za-z_][A-Za-z0-9_]{0,23}$/.test(lexDraft) ||
      ["read","int","while","if","else"].includes(lexDraft)
        ? "请填写一个未占用的输出关键字"
        : ![standardRhs,extendedRhs].includes(grammarDraft)
          ? "请核对第 20 条产生式" : "";
    $("future").textContent = grammar ? "20 WriteStmt -> " + grammarDraft : "write    emit    " + lexDraft;
    $("msg").textContent = error;
    both.disabled = !!error;
    $("allRules").textContent = grammar ? grammarRules(grammarDraft) : lexerRules(lexDraft);
  };
  function choose(isGrammar) {
    grammar = isGrammar;
    $("lexView").classList.toggle("on",!grammar);
    $("grammarView").classList.toggle("on",grammar);
    $("ruleInfo").textContent = grammar
      ? "第 20 条产生式决定输出语句的结构。应用修改后，编译器会重新生成 SLR 分析表。"
      : "第 6 条规则定义输出关键字。修改最后一列，扫描器将按新的拼写识别 write 类别。";
    const rows = (grammar ? inputs.grammar : inputs.lex).split("\n").filter(s => s.trim().length);
    const i = rows.findIndex(s=>s.startsWith(grammar?"20 WriteStmt":"write\t"));
    const fmt = s => grammar ? s : s.split("\t").map((v,j)=>j===0?v.padEnd(9):j===1?v.padEnd(8):v).join("");
    $("beforeRow").textContent = rows.slice(i-2,i).map(fmt).join("\n");
    $("afterRow").textContent = rows.slice(i+1,i+3).map(fmt).join("\n");
    $("prefix").textContent = grammar ? "20 WriteStmt -> " : "write    emit    ";
    box.value = grammar ? grammarDraft : lexDraft;
    $("current").textContent = grammar ? "20 WriteStmt -> "+writeRhs : "write    emit    "+keyword;
    $("helpLine").textContent = grammar
      ? "可用写法　write ( Expr ) ;　或　write Expr ;"
      : "可输入 write、print 等标识符。源程序保持不变。";
    render();
    $("allRules").scrollTop=0;
  }
  $("lexView").onclick=()=>choose(false);
  $("grammarView").onclick=()=>choose(true);
  $("overview").onclick=()=>{
    const open = $("allRules").hidden;
    $("allRules").hidden=!open;
    $("lineEditor").hidden=open;
    $("overview").textContent=open?"返回编辑":"查看全部规则";
  };
  box.oninput=render;
  box.onkeydown=e=>{if(e.key==="Enter"&&!both.disabled)both.click()};
  function apply(k, rhs) {
    keyword=k;
    writeRhs=rhs;
    modal.close();
    updateRules();
    run();
  }
  both.onclick=()=>apply(lexDraft,grammarDraft);
  $("defaults").onclick=()=>apply("write", standardRhs);
  choose(false);
};
$("full").onclick = async () => {
  try {
    if (document.fullscreenElement) await document.exitFullscreen();
    else await document.documentElement.requestFullscreen();
  } catch {
    $("hintLine").textContent = "请按 F11 切换浏览器全屏。";
  }
};
document.addEventListener("fullscreenchange", () => {
  $("full").querySelector("span").textContent = document.fullscreenElement ? "退出全屏" : "全屏";
});
document.addEventListener("keydown", (e) => {
  if (modal.open) return;
  if (e.key === "Escape") document.querySelector(".tree").classList.remove("expanded");
  if ((e.ctrlKey || e.metaKey) && e.key === "Enter") {
    e.preventDefault();
    if (!$("run").disabled) run();
  }
});
all("[data-save]").forEach(
  (e) =>
    (e.onclick = () => {
      const k = e.dataset.save,
        value = k === "source" ? src.value : result?.[k];
      if (value == null) return;
      const link = document.createElement("a");
      link.download = { source: "demo.mc", raw: "tokens.json", dot: "ast.dot", tac: "ir.tac" }[k];
      link.href = URL.createObjectURL(new Blob([value], { type: "text/plain;charset=utf-8" }));
      link.click();
      setTimeout(() => URL.revokeObjectURL(link.href), 1500);
    }),
);
load(0);
