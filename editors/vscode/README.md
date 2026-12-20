# Tesselate for VS Code

Runs `tesselate-lsp` for `.tsl` files.

## Install

```sh
./build.sh all
cd editors/vscode
npm install
npm run compile
ln -s "$(pwd)" ~/.vscode/extensions/tesselate
```

Reload VS Code, then open a `.tsl` file. The extension looks for `build/release/tesselate-lsp` in the workspace and in this repository, then on `PATH`. Set `tesselate.serverPath` to use another binary.
