# Assignment 2 - Syntactic Analyzer

The assignment specification can be found in [Documents/Subject.pdf](Documents/Subject.pdf).

The grammar files are available in [Documents/Grammar](Documents/Grammar).

The test files are in [Test/Src](Test/Src) and pre-generated outputs are available in [Test/Output/Lexer](Test/Output/Lexer) and [Test/Output/Parser](Test/Output/Parser).
A test case generator named `generate_test_cases.py` is also available, which will put generated test cases in [Test/Src/Performance](Test/Src/Performance).

A `parserdriver` binary is available, and can be built using `make` on linux and mac. An additional `LSPDriver` binary is also built for use with the VS Code extension.

A LSP-based Visual Studio Code extension is available at [.vscode/extensions/src-lsp](.vscode/extensions/src-lsp) where the `README.md` file give more details on how to set it up. It works most of the time but some issues can arise as it was added mostly for my own usage.
