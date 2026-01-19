# SRC Language Server

Simple LSP for semantic highlighting of .src files.

## Setup

```bash
make

cd .vscode/extensions/src-lsp
npm install
npm run compile
cd ../../..
```

## Install

```bash
ln -sf "$(pwd)/.vscode/extensions/src-lsp" ~/.vscode/extensions/src-lsp
```

Then reload VS Code (Ctrl+Shift+P -> "Developer: Reload Window").

## View Logs

Open "Output" panel (Ctrl+Shift+U) and select "SRC Language Server" from the dropdown to see debug logs.
