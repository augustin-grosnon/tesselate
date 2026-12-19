# Tesselate for VS Code

Diagnostics, highlighting, hover, completion, go to definition, references and rename for `.tsl` files. The extension runs `tesselate-lsp` on each change.

## Install

```sh
./build.sh all
cd editors/vscode
npm install
npm run compile
ln -s "$(pwd)" ~/.vscode/extensions/tesselate
```

Reload VS Code, then open a `.tsl` file. Logs are in the Output panel, under Tesselate.
