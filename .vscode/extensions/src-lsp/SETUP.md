# SRC Language Server Extension - Setup Instructions

## Quick Start (Development Mode)

### Method 1: Debug in Extension Development Host (Recommended)

1. **Open the PROJECT ROOT in VS Code (not the extension subfolder):**
   ```bash
   cd /path/to/COMP442-Assignment3-AST
   code .
   ```

2. **Install dependencies (first time only):**
   ```bash
   cd .vscode/extensions/src-lsp
   npm install
   cd ../../..
   ```

3. **Launch Extension Development Host:**
   - From the project root, press `F5` in VS Code
   - OR click Run → Start Debugging
   - OR select "Launch SRC Extension" in the Debug panel
   - The extension will automatically compile before launching

4. **Test in the new window:**
   - A new VS Code window will open with the extension loaded
   - Open any `.src` file from Test/Src/
   - All features should now be available

### Method 2: Install Extension Locally

```bash
# From the extension folder
cd .vscode/extensions/src-lsp

# Create symbolic link to VS Code extensions folder
ln -s "$(pwd)" ~/.vscode/extensions/src-language-server

# Compile
npm run compile

# Reload VS Code
# Run: Developer: Reload Window (Ctrl+Shift+P)
```

### Method 3: Package and Install

```bash
# Install vsce (VS Code Extension Manager)
npm install -g @vscode/vsce

# Package the extension
cd .vscode/extensions/src-lsp
vsce package

# Install the .vsix file
code --install-extension src-language-server-0.0.1.vsix
```

## Verifying Installation

### Check Extension is Running

1. Open Output panel: `View → Output`
2. Select "SRC Language Server" from the dropdown
3. You should see initialization messages

### Test Features

Open a `.src` file and verify:

- **Syntax Highlighting**: Keywords, types, operators colored
- **Error Diagnostics**: Lexical, syntax, and semantic errors shown
- **Hover Info** (`Ctrl+Hover`): See type information
- **Go to Definition** (`F12`): Jump to declarations
- **Find References** (`Shift+F12`): Find all usages
- **Autocomplete** (`Ctrl+Space`): Suggestions for keywords, types, symbols
- **Signature Help** (`Ctrl+Shift+Space` or type `(`): Function parameter info
- **Rename Symbol** (`F2`): Rename variables/functions
- **Code Actions** (`Ctrl+.`): Quick fixes and refactorings
- **Document Highlights**: Highlight all occurrences under cursor
- **Document Symbols** (`Ctrl+Shift+O`): Outline view

## Development Workflow

### Watch Mode

For active development, use watch mode:

```bash
npm run watch
```

This will recompile automatically when you make changes. After changes:
1. Reload the Extension Development Host window (`Ctrl+R`)
2. Or restart debugging (`Ctrl+Shift+F5`)

### Debugging

1. **Server-side debugging:**
   - Set breakpoints in `server.ts` or provider files
   - Use "Attach to Server" configuration (must run "Launch Extension" first)

2. **Client-side debugging:**
   - Set breakpoints in `extension.ts`
   - Use "Launch Extension" configuration

### Logs

- Extension client logs: Output panel → "SRC Language Server"
- Server logs: Includes all analysis, errors, and feature calls

## Troubleshooting

### Extension Not Loading

1. **Check compilation:**
   ```bash
   npm run compile
   # Should complete without errors
   ```

2. **Verify files exist:**
   ```bash
   ls -la out/
   # Should have server.js, extension.js, features/, semantic/
   ```

3. **Force reload:**
   - Close all `.src` files
   - Run: Developer: Reload Window
   - Reopen `.src` file

### Features Not Working

1. **Check server is running:**
   - Output panel → "SRC Language Server"
   - Should see "initialized and ready!"

2. **Check for errors in Output:**
   - Look for red error messages
   - Common issues: LSPDriver binary not found

3. **Verify LSPDriver binary:**
   ```bash
   make LSPDriver
   # Should create LSPDriver executable
   ```

4. **Check file extension:**
   - File must have `.src` extension
   - VS Code should show "SRC" in status bar

### Semantic Errors Not Showing

1. **Open/Save the file:**
   - Semantic analysis runs on open and save
   - Try closing and reopening the file

2. **Check diagnostics:**
   - Output panel should show "Sending X diagnostics (Y semantic)"

3. **Test with known error:**
   ```src
   integer x;
   x = undeclaredVariable;  // Should show error
   ```

### Code Actions Not Appearing

1. **Trigger manually:**
   - Place cursor on error
   - Press `Ctrl+.` or click lightbulb icon

2. **Check cursor position:**
   - Must be on the error/warning squiggle

3. **Verify in logs:**
   - Output should show "Code action requested" when you trigger it

## Building from Scratch

If you need to completely rebuild:

```bash
cd .vscode/extensions/src-lsp

# Clean
rm -rf node_modules out

# Reinstall
npm install

# Compile
npm run compile

# Restart VS Code
```

## Production Build

Create a packaged extension:

```bash
# Install packaging tool
npm install -g @vscode/vsce

# Create package
vsce package

# Install extension
code --install-extension *.vsix
```

## Keyboard Shortcuts Summary

- `F12` - Go to Definition
- `Shift+F12` - Find All References
- `F2` - Rename Symbol
- `Ctrl+.` - Show Code Actions
- `Ctrl+Space` - Trigger Autocomplete
- `Ctrl+Shift+Space` - Signature Help
- `Ctrl+Shift+O` - Go to Symbol in File
- `Ctrl+Hover` - Show hover information

## Extension Architecture

```
.vscode/extensions/src-lsp/
├── src/
│   ├── extension.ts          # Extension client
│   ├── server.ts              # Language server
│   ├── semantic/              # Semantic analysis
│   │   ├── semanticAnalyzer.ts
│   │   ├── symbolTable.ts
│   │   ├── typeChecker.ts
│   │   └── semanticErrors.ts
│   └── features/              # LSP features
│       ├── hoverProvider.ts
│       ├── completionProvider.ts
│       ├── definitionProvider.ts
│       ├── referenceProvider.ts
│       ├── signatureHelpProvider.ts
│       ├── renameProvider.ts
│       ├── codeActionProvider.ts
│       └── documentHighlightProvider.ts
├── out/                       # Compiled JavaScript
├── package.json               # Extension manifest
└── .vscode/                   # Debug configuration
    ├── launch.json
    └── tasks.json
```

## Support

If features still don't work after following these steps:
1. Check the Output panel for errors
2. Verify LSPDriver binary exists and works
3. Try in a fresh VS Code window
4. Check that all dependencies are installed
