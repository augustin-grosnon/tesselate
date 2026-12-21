"use strict";

const D = TESSELATE;
const $ = (selector) => document.querySelector(`[data-${selector}]`);
const make = (tag, props = {}, ...children) => {
  const node = Object.assign(document.createElement(tag), props);
  node.append(...children.filter((child) => child !== null && child !== undefined));
  return node;
};

const STAGES = [
  { id: "tokens", name: "Tokens", emit: "tokens", what: "Splits the source into tokens, each with its line and column." },
  { id: "ast", name: "Syntax tree", emit: "ast", what: "Parses the tokens into a tree. Each node keeps the position it starts at." },
  { id: "symbols", name: "Symbols", emit: "symbols", what: "Lists the classes, functions and variables that semantic analysis checked, each with the place it is declared." },
  { id: "mlir", name: "Tesselate MLIR", emit: "mlir", what: "Lowers the checked tree to MLIR, with func, arith and cf for code, llvm for memory and tsl for classes." },
  { id: "lowered", name: "LLVM dialect", emit: "llvm-mlir", what: "Replaces every tsl operation once the class hierarchy is known, then converts the other dialects." },
  { id: "llvm", name: "LLVM IR", emit: "llvm", leveled: true, what: "Translates to LLVM IR and runs the LLVM optimizer for the chosen level." },
  { id: "machine", name: "Machine code", emit: "obj", leveled: true, what: "Compiles to x86-64. Shown from the object file with llvm-objdump, relocations resolved to names." },
  { id: "output", name: "Output", emit: "exe", what: "Links with the C runtime and runs the program." },
];

const state = { example: 0, stage: 3, level: 0, line: 0, op: null };

const example = () => D.examples[state.example];
const fileName = (path) => path.split("/").pop();
const stageLines = (id = STAGES[state.stage].id) => {
  const stage = STAGES.find((entry) => entry.id === id);
  if (id === "output") {
    return null;
  }
  return example().stages[stage.leveled ? `${id}${state.level}` : id];
};
const opPattern = (name) => new RegExp(`\\b${name.replace(".", "\\.")}\\b`);
const matches = (entry) => {
  if (state.op) {
    return STAGES[state.stage].id === "mlir" && opPattern(state.op).test(entry.text);
  }
  return state.line > 0 && entry.lines.includes(state.line);
};

function linkCounts() {
  const counts = new Map();
  for (const entry of stageLines() || []) {
    for (const line of entry.lines) {
      counts.set(line, (counts.get(line) || 0) + 1);
    }
  }
  return counts;
}

function renderExamples() {
  const host = $("examples");
  host.replaceChildren(
    ...D.examples.map((entry, index) =>
      make("button", {
        type: "button",
        role: "tab",
        textContent: fileName(entry.path),
        title: entry.path,
        ariaSelected: String(index === state.example),
        onclick: () => {
          Object.assign(state, { example: index, line: 0, op: null });
          render();
        },
      }),
    ),
  );
}

function renderSource() {
  $("file").textContent = example().path;
  const counts = linkCounts();
  const near = new Set();
  if (state.op) {
    for (const entry of stageLines() || []) {
      if (matches(entry)) {
        entry.lines.forEach((line) => near.add(line));
      }
    }
  }
  const host = $("source");
  host.replaceChildren(
    ...example().source.map((text, index) => {
      const line = index + 1;
      const count = counts.get(line);
      const item = make(
        "li",
        {
          tabIndex: 0,
          className: [line === state.line ? "on" : "", near.has(line) ? "near" : ""].join(" ").trim(),
          title: count ? `${count} linked ${count === 1 ? "line" : "lines"} in ${STAGES[state.stage].name}` : "",
          onclick: () => selectLine(line === state.line ? 0 : line),
          onkeydown: (event) => {
            if (event.key === "Enter" || event.key === " ") {
              event.preventDefault();
              selectLine(line === state.line ? 0 : line);
            }
          },
        },
        make("span", { className: "k", textContent: count ? String(count) : "" }),
        make("span", { className: "n", textContent: String(line) }),
        make("span", { className: "t", textContent: text || " " }),
      );
      return item;
    }),
  );
}

function selectLine(line) {
  state.line = line;
  state.op = null;
  render();
  revealFirst();
}

function revealFirst() {
  const host = $("stage");
  const first = host.querySelector("li.on");
  if (first) {
    host.scrollTop = first.offsetTop - host.offsetTop - 40;
  }
  const source = $("source");
  const line = source.querySelector("li.on") || source.querySelector("li.near");
  if (line && (line.offsetTop - source.offsetTop < source.scrollTop || line.offsetTop - source.offsetTop > source.scrollTop + source.clientHeight - 30)) {
    source.scrollTop = line.offsetTop - source.offsetTop - 40;
  }
}

function renderStages() {
  $("stages").replaceChildren(
    ...STAGES.map((stage, index) => {
      const lines = stage.id === "output" ? null : example().stages[stage.leveled ? `${stage.id}${state.level}` : stage.id];
      const linked = lines && state.line ? lines.filter((entry) => entry.lines.includes(state.line)).length : null;
      const count = lines ? (linked !== null ? `${linked} of ${lines.length} lines` : `${lines.length} lines`) : example().output.split("\n").filter(Boolean).length + " lines";
      return make(
        "li",
        {},
        make(
          "button",
          {
            type: "button",
            role: "tab",
            ariaSelected: String(index === state.stage),
            onclick: () => goTo(index),
          },
          make("span", { className: "i", textContent: String(index + 1) }),
          make("span", { textContent: stage.name }),
          make("span", { className: "c", textContent: count }),
        ),
      );
    }),
  );
}

function goTo(index) {
  state.stage = Math.max(0, Math.min(STAGES.length - 1, index));
  if (STAGES[state.stage].id !== "mlir") {
    state.op = null;
  }
  render();
  revealFirst();
}

function renderStage() {
  const stage = STAGES[state.stage];
  const source = fileName(example().path);
  $("stage-what").textContent = stage.what;
  const level = stage.leveled ? ` -O${state.level}` : "";
  $("command").textContent =
    stage.id === "output" ? `tesselate -g ${source} && ./${source.replace(".tsl", "")}` : `tesselate -g${level} --emit=${stage.emit} ${source}`;
  for (const button of $("levels").querySelectorAll("button")) {
    button.disabled = !stage.leveled;
    button.ariaChecked = String(stage.leveled && Number(button.dataset.level) === state.level);
    button.title = stage.leveled ? "" : "The level changes only LLVM IR and machine code";
  }
  const host = $("stage");
  if (stage.id === "output") {
    const lines = example().output.replace(/\n$/, "").split("\n");
    lines.push("");
    lines.push(`exit code ${example().exit}`);
    host.replaceChildren(...lines.map((text, index) => make("li", {}, make("span", { className: "n", textContent: index < lines.length - 2 ? String(index + 1) : "" }), make("span", { className: "t", textContent: text || " " }))));
  } else {
    host.replaceChildren(
      ...stageLines().map((entry, index) => {
        const item = make(
          "li",
          { className: matches(entry) ? "on" : "" },
          make("span", { className: "n", textContent: String(index + 1) }),
          make("span", { className: "t", textContent: entry.text || " " }),
        );
        if (entry.lines.length) {
          item.dataset.lines = entry.lines.join(",");
          item.title = `From line ${entry.lines.join(", ")} of ${source}`;
          item.onclick = () => selectLine(entry.lines[0]);
        }
        return item;
      }),
    );
  }
  const lines = stageLines();
  const gone = lines && state.line > 0 && !lines.some((entry) => entry.lines.includes(state.line));
  $("gone").hidden = !gone;
  $("gone").textContent = gone ? `Nothing in this stage comes from line ${state.line}.` : "";
  $("step").textContent = `Stage ${state.stage + 1} of ${STAGES.length}`;
  $("back").disabled = state.stage === 0;
  $("next").disabled = state.stage === STAGES.length - 1;
}

function renderOptimizer() {
  const counts = example().machineCounts;
  const names = Object.keys(counts["0"]);
  const total = (level) => Object.values(counts[level]).reduce((sum, value) => sum + value, 0);
  const folded = example().folded;
  const source = fileName(example().path);
  $("opt-answer").replaceChildren(
    `${source} compiles to `,
    make("b", { textContent: String(total("2")) }),
    ` x86-64 instructions at -O2, against ${total("0")} at -O0. `,
    folded.onlyConstants ? "LLVM computes every printed value while compiling, so main only passes constants to the print functions." : "",
  );
  const cell = (text, className = "") => make("td", { className, textContent: text });
  $("opt-functions").replaceChildren(
    ...names.map((name) => {
      const after = counts["2"][name] || 0;
      return make("tr", { className: after ? "" : "gone" }, cell(name, "fn"), cell(String(counts["0"][name]), "num"), cell(String(after), "num"));
    }),
  );
  $("opt-total").replaceChildren(make("tr", {}, cell("Total"), cell(String(total("0")), "num"), cell(String(total("2")), "num")));
  const kept = Object.keys(counts["2"]);
  $("opt-functions-note").textContent =
    kept.length < names.length ? `At -O2 only ${kept.join(", ")} is left. LLVM inlined the calls into it and removed the functions no longer used.` : "";
  $("opt-values").replaceChildren(
    ...folded.values.map((entry) => {
      const row = make(
        "tr",
        { tabIndex: 0, title: "Show this line in the LLVM IR at -O2" },
        cell(String(entry.line), "num"),
        cell((example().source[entry.line - 1] || "").trim(), "src"),
        cell(entry.value, "val"),
      );
      const show = () => {
        Object.assign(state, { stage: STAGES.findIndex((stage) => stage.id === "llvm"), level: 2, line: entry.line, op: null });
        render();
        document.getElementById("pipeline").scrollIntoView({ behavior: "smooth" });
        revealFirst();
      };
      row.onclick = show;
      row.onkeydown = (event) => event.key === "Enter" && show();
      return row;
    }),
  );
  const same = example().sameOutput ? "Both builds print the same output." : "The two builds print different output.";
  $("opt-note").textContent = `Instructions counted with llvm-objdump in the object files of the Machine code stage. ${same}`;
}

function renderOps() {
  const mlir = example().stages.mlir;
  $("ops-count").textContent = `Uses in ${fileName(example().path)}`;
  $("ops").replaceChildren(
    ...D.ops.map((op) => {
      const uses = mlir.filter((entry) => opPattern(op.name).test(entry.text)).length;
      const row = make(
        "tr",
        {
          className: uses ? "" : "none",
          tabIndex: 0,
          title: uses ? "Show its uses in the Tesselate MLIR stage" : "",
        },
        make("td", { textContent: op.name }),
        make("td", { textContent: op.summary }),
        make("td", { className: "num", textContent: String(uses) }),
      );
      const show = () => {
        if (!uses) {
          return;
        }
        Object.assign(state, { stage: 3, op: op.name, line: 0 });
        render();
        document.getElementById("pipeline").scrollIntoView({ behavior: "smooth" });
        revealFirst();
      };
      row.onclick = show;
      row.onkeydown = (event) => event.key === "Enter" && show();
      return row;
    }),
  );
}

function renderDispatch() {
  const shapes = D.examples.find((entry) => entry.id === "shapes");
  const mlir = shapes.stages.mlir.map((entry) => entry.text);
  const start = mlir.findIndex((text) => text.includes('@"describe(Shape)"'));
  const before = mlir.slice(start, mlir.indexOf("  }", start) + 1);
  const lowered = shapes.stages.lowered.map((entry) => entry.text);
  const first = lowered.findIndex((text) => text.includes('llvm.func internal @"dispatch.'));
  const after = lowered.slice(first, lowered.indexOf("  }", first) + 1);
  const lines = (host, list, mark) =>
    host.replaceChildren(
      ...list.map((text) =>
        make("li", { className: mark(text) ? "on" : "" }, make("span", { className: "n" }), make("span", { className: "t", textContent: text.replace(/^ {2}/, "") })),
      ),
    );
  lines($("dispatch-before"), before, (text) => text.includes("tsl.dispatch"));
  lines($("dispatch-after"), after, (text) => /llvm\.(load|switch)|^\s+\d+: \^/.test(text));
  const cases = after.filter((text) => /^\s+\d+: \^/.test(text)).map((text) => text.trim().split(":")[0]);
  const square = after.find((text) => text.includes("Square.area()") && text.includes("llvm.call"));
  $("dispatch-note").textContent =
    `Every object starts with the id of its class. The dispatcher loads it and switches on it. ` +
    `Here class id ${cases.join(", ")} calls ${square ? "Square.area()" : "the override"}, and any other id calls Shape.area(). ` +
    `Ids are given when tsl is lowered, so modules compiled apart agree on them.`;
}

function hoverBox(target, text) {
  const box = $("hover");
  const code = text.match(/```\w*\n([\s\S]*?)```/);
  const rest = text.replace(/```\w*\n[\s\S]*?```/, "").trim();
  box.replaceChildren(code ? make("pre", { textContent: code[1].trimEnd() }) : null, rest ? make("p", { textContent: rest }) : null);
  box.hidden = false;
  const place = target.getBoundingClientRect();
  const width = box.offsetWidth;
  box.style.left = `${Math.max(12, Math.min(window.scrollX + place.left, window.scrollX + document.documentElement.clientWidth - width - 12))}px`;
  box.style.top = `${window.scrollY + place.bottom + 6}px`;
}

function editorLines(source, editor, tokens) {
  const lenses = new Map(editor.lenses.map((lens) => [lens.line, lens.title]));
  const items = [];
  source.forEach((text, index) => {
    const line = index + 1;
    if (lenses.has(line)) {
      const indent = text.match(/^\s*/)[0];
      items.push(make("li", {}, make("span", { className: "n" }), make("span", { className: "t lens", textContent: indent + lenses.get(line) })));
    }
    const marks = [];
    for (const [key, hover] of Object.entries(editor.hovers)) {
      const [at, column] = key.split(":").map(Number);
      if (at === line) {
        marks.push({ column, length: hover.length, kind: "id", hover: hover.text });
      }
    }
    for (const hint of editor.hints.filter((entry) => entry.line === line)) {
      marks.push({ column: hint.column, length: 0, kind: "hint", label: hint.label });
    }
    const problems = editor.diagnostics.filter((entry) => entry.line === line);
    for (const problem of problems) {
      const named = marks.find((mark) => mark.kind === "id" && mark.column === problem.column);
      if (named) {
        named.kind = `id bad ${problem.severity}`;
        continue;
      }
      const token = tokens && tokens.find(([at, column]) => at === line && column === problem.column);
      const word = text.slice(problem.column - 1).match(/^\w+/);
      marks.push({ column: problem.column, length: token ? token[2] : word ? word[0].length : 1, kind: `bad ${problem.severity}` });
    }
    marks.sort((a, b) => a.column - b.column || a.length - b.length);
    const body = make("span", { className: "t" });
    let column = 1;
    for (const mark of marks) {
      if (mark.column < column) {
        continue;
      }
      body.append(text.slice(column - 1, mark.column - 1));
      if (mark.kind === "hint") {
        body.append(make("span", { className: "hint-label", textContent: mark.label }));
        column = mark.column;
        continue;
      }
      const span = make("span", { className: mark.kind, textContent: text.slice(mark.column - 1, mark.column - 1 + mark.length) });
      if (mark.hover) {
        span.tabIndex = 0;
        const show = () => {
          document.querySelectorAll(".editor .id.on").forEach((node) => node.classList.remove("on"));
          span.classList.add("on");
          hoverBox(span, mark.hover);
        };
        span.onmouseenter = show;
        span.onfocus = show;
        span.onmouseleave = span.onblur = () => {
          span.classList.remove("on");
          $("hover").hidden = true;
        };
      }
      body.append(span);
      column = mark.column + mark.length;
    }
    body.append(text.slice(column - 1) || (column === 1 ? " " : ""));
    items.push(make("li", {}, make("span", { className: "n", textContent: String(line) }), body));
    for (const problem of problems) {
      const pad = " ".repeat(Math.max(0, problem.column - 1));
      items.push(make("li", {}, make("span", { className: "n" }), make("span", { className: `t msg ${problem.severity}`, textContent: `${pad}${problem.message}` })));
    }
  });
  return items;
}

function renderEditor() {
  const current = example();
  $("editor-file").textContent = current.path;
  $("editor").replaceChildren(...editorLines(current.source, current.editor));
  const invalid = D.invalid;
  $("invalid-file").textContent = invalid.path;
  const start = invalid.source.findIndex((text) => !text.startsWith("//") && text.trim());
  const shown = invalid.source.slice(start);
  const shift = (list) => list.map((entry) => ({ ...entry, line: entry.line - start }));
  $("invalid").replaceChildren(
    ...editorLines(shown, { lenses: [], hints: [], hovers: {}, diagnostics: shift(invalid.editor.diagnostics) }, invalid.tokens.map(([line, column, length]) => [line - start, column, length])).map((item) => {
      const number = item.querySelector(".n");
      if (number.textContent) {
        number.textContent = String(Number(number.textContent) + start);
      }
      return item;
    }),
  );
  $("terminal").textContent = `$ tesselate ${fileName(invalid.path)}\n${invalid.compiler.join("\n")}\n$ echo $?\n${invalid.exit}`;
  const server = invalid.editor.diagnostics.map((entry) => `${entry.line}:${entry.column}: ${entry.severity}: ${entry.message}`);
  const compiler = invalid.compiler.map((text) => text.replace(/^[^:]+:/, ""));
  const same = server.length === compiler.length && server.every((text, index) => text === compiler[index]);
  $("editor-answer").replaceChildren(
    "The server reuses the compiler's front end. ",
    same ? `On ${fileName(invalid.path)} it reports the same ` : `On ${fileName(invalid.path)} it reports `,
    make("b", { textContent: String(server.length) }),
    same ? " errors as the compiler, at the same places." : ` errors, the compiler ${compiler.length}.`,
  );
}

const FEATURES = [
  ["Read", {
    textDocumentSync: "Diagnostics while typing",
    hoverProvider: "Types and signatures on hover",
    signatureHelpProvider: "Signature help",
    documentHighlightProvider: "Highlight uses",
    semanticTokensProvider: "Semantic highlighting",
    codeLensProvider: "Reference counts",
    inlayHintProvider: "Parameter names",
    foldingRangeProvider: "Folding",
    documentSymbolProvider: "Outline",
  }],
  ["Navigate", {
    definitionProvider: "Go to definition",
    typeDefinitionProvider: "Go to type",
    implementationProvider: "Go to implementations",
    referencesProvider: "Find references",
    workspaceSymbolProvider: "Workspace symbols",
    callHierarchyProvider: "Call hierarchy",
    typeHierarchyProvider: "Type hierarchy",
  }],
  ["Edit", {
    completionProvider: "Completion after a dot",
    renameProvider: "Rename",
    codeActionProvider: "Quick fixes and extract",
  }],
];

function renderFeatures() {
  const known = new Set(FEATURES.flatMap(([, names]) => Object.keys(names)));
  const groups = FEATURES.map(([title, names]) => [title, D.capabilities.filter((key) => key in names).map((key) => names[key])]);
  const other = D.capabilities.filter((key) => !known.has(key));
  if (other.length) {
    groups.push(["Other", other]);
  }
  $("features").replaceChildren(
    ...groups.map(([title, items]) => make("div", {}, make("h4", { textContent: title }), make("ul", {}, ...items.map((text) => make("li", { textContent: text }))))),
  );
}

function renderTests() {
  const t = D.tests;
  const item = (figure, text) => make("li", {}, make("b", { textContent: figure }), text);
  $("tests").replaceChildren(
    item(String(t.valid + t.validModules), ` programs are compiled, run and compared with their expected output. ${t.validModules} of them are split into modules.`),
    item(String(t.invalid + t.invalidModules), " invalid programs check each error and warning with its line and column."),
    item(`${t.serverPassed} of ${t.serverTotal}`, ` language server checks pass, from ${t.serverCases} scripted sessions.`),
    item(String(t.dialectChecks), " FileCheck checks cover the tsl verifiers and the lowering."),
  );
}

function render() {
  renderExamples();
  renderStages();
  renderStage();
  renderSource();
  renderOptimizer();
  renderOps();
  renderEditor();
}

$("back").onclick = () => goTo(state.stage - 1);
$("next").onclick = () => goTo(state.stage + 1);
for (const button of $("levels").querySelectorAll("button")) {
  button.onclick = () => {
    state.level = Number(button.dataset.level);
    render();
    revealFirst();
  };
}
document.addEventListener("keydown", (event) => {
  if (event.target.closest("input, textarea")) {
    return;
  }
  if (event.key === "ArrowRight" && event.target.closest("#pipeline")) {
    goTo(state.stage + 1);
  } else if (event.key === "ArrowLeft" && event.target.closest("#pipeline")) {
    goTo(state.stage - 1);
  }
});

renderDispatch();
renderFeatures();
renderTests();
$("made").textContent = `Every figure and listing on this page comes from docs/generate.py, run on commit ${D.made.commit} with LLVM ${D.made.llvm} on ${D.made.target} on ${D.made.date}.`;
state.line = example().source.findIndex((text) => text.includes("shape.area()")) + 1;
render();
revealFirst();
