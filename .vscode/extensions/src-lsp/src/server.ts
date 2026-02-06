import {
    createConnection, TextDocuments, ProposedFeatures, InitializeParams,
    TextDocumentSyncKind, InitializeResult, SemanticTokensBuilder,
    SemanticTokensParams, Diagnostic, DiagnosticSeverity, Hover,
    HoverParams, DefinitionParams, Location
} from 'vscode-languageserver/node';
import { TextDocument } from 'vscode-languageserver-textdocument';
import { spawn } from 'child_process';
import * as path from 'path';
import * as fs from 'fs';
import * as os from 'os';

const connection = createConnection(ProposedFeatures.all);
const documents = new TextDocuments(TextDocument);

const tokenTypes = ['keyword', 'type', 'class', 'function', 'parameter', 'variable', 'number', 'operator', 'comment', 'string', 'regexp', 'property', 'method', 'punctuation'];
const tokenModifiers: string[] = [];

interface Token {
    type: string;
    lexeme: string;
    line: number;
    column: number;
    length: number;
}

interface LexerError {
    message: string;
    line: number;
    column: number;
    length: number;
}

interface SyntaxError {
    message: string;
    line?: number;
    column?: number;
    length?: number;
}

interface LexerOutput {
    tokens: Token[];
    lexingErrors: LexerError[];
    syntaxErrors?: SyntaxError[];
    derivation?: string[];
}

interface SymbolInfo {
    name: string;
    type: string;
    kind: 'variable' | 'parameter' | 'function' | 'class' | 'method' | 'property';
    line: number;
    column: number;
    length: number;
}

function findLexerBinary(): string | null {
    const possiblePaths = [
        path.join(__dirname, '../../../../../LSPDriver'),
        path.join(__dirname, '../../../../LSPDriver'),
        path.join(process.cwd(), 'LSPDriver')
    ];
    for (const p of possiblePaths) {
        if (fs.existsSync(p)) return p;
    }
    return null;
}

async function runLexer(filePath: string): Promise<LexerOutput | null> {
    const lexerPath = findLexerBinary();
    if (!lexerPath) {
        connection.console.error('LSPDriver binary not found. Run: make');
        return null;
    }
    connection.console.log(`Running lexer: ${lexerPath} ${filePath}`);
    return new Promise((resolve) => {
        const proc = spawn(lexerPath, [filePath]);
        let stdout = '';
        let stderr = '';
        proc.stdout.on('data', (data) => { stdout += data; });
        proc.stderr.on('data', (data) => { stderr += data; });
        proc.on('close', (code) => {
            connection.console.log(`Lexer exited with code: ${code}`);
            if (code !== 0) {
                connection.console.error(`Lexer error (code ${code}): ${stderr}`);
                resolve(null);
                return;
            }
            if (stderr) connection.console.warn(`Lexer stderr: ${stderr}`);
            connection.console.log(`Lexer stdout length: ${stdout.length}`);
            try {
                const result = JSON.parse(stdout);
                connection.console.log(`Parsed ${result.tokens?.length || 0} tokens, ${result.lexingErrors?.length || 0} lexing errors`);
                resolve(result);
            } catch (e) {
                connection.console.error(`JSON parse error: ${e}\nOutput was: ${stdout.substring(0, 200)}`);
                resolve(null);
            }
        });
        proc.on('error', (err) => {
            connection.console.error(`Failed to spawn lexer: ${err.message}`);
            resolve(null);
        });
    });
}

class SemanticAnalyzer {
    private tokens: Token[] = [];
    private symbols = new Map<string, SymbolInfo[]>();
    private classes = new Set<string>();
    private functions = new Set<string>();
    private parameters = new Set<string>();
    private currentClassMembers = new Map<string, Map<string, string>>();

    constructor(tokens: Token[]) {
        this.tokens = tokens;
        this.analyzeSymbols();
    }

    private analyzeSymbols() {
        for (let i = 0; i < this.tokens.length; i++) {
            const token = this.tokens[i];

            if (token.type === 'class' && i + 1 < this.tokens.length && this.tokens[i + 1].type === 'id') {
                const className = this.tokens[i + 1].lexeme;
                this.classes.add(className);
                this.addSymbol(className, 'class', 'class', this.tokens[i + 1]);

                let j = i + 2;
                while (j < this.tokens.length && this.tokens[j].lexeme !== '{') j++;
                if (j < this.tokens.length) {
                    j++;
                    const members = new Map<string, string>();
                    let braceDepth = 1;

                    while (j < this.tokens.length && braceDepth > 0) {
                        if (this.tokens[j].lexeme === '{') braceDepth++;
                        if (this.tokens[j].lexeme === '}') braceDepth--;

                        if (['integer', 'float', 'void'].includes(this.tokens[j].type)) {
                            const varType = this.tokens[j].lexeme;
                            if (j + 1 < this.tokens.length && this.tokens[j + 1].type === 'id') {
                                const nextToken = this.tokens[j + 1];
                                if (j + 2 < this.tokens.length && this.tokens[j + 2].lexeme === '(') {
                                    members.set(nextToken.lexeme, varType);
                                    this.addSymbol(nextToken.lexeme, varType, 'method', nextToken);

                                    let k = j + 3;
                                    while (k < this.tokens.length && this.tokens[k].lexeme !== ')') {
                                        if (['integer', 'float', 'void'].includes(this.tokens[k].type) || this.classes.has(this.tokens[k].lexeme)) {
                                            const paramType = this.tokens[k].lexeme;
                                            if (k + 1 < this.tokens.length && this.tokens[k + 1].type === 'id') {
                                                this.parameters.add(this.tokens[k + 1].lexeme);
                                                this.addSymbol(this.tokens[k + 1].lexeme, paramType, 'parameter', this.tokens[k + 1]);
                                                k++;
                                            }
                                        }
                                        k++;
                                    }
                                } else {
                                    members.set(nextToken.lexeme, varType);
                                    this.addSymbol(nextToken.lexeme, varType, 'property', nextToken);
                                }
                            }
                        }
                        j++;
                    }
                    this.currentClassMembers.set(className, members);
                }
            }

            if (['integer', 'float', 'void'].includes(token.type) && i + 1 < this.tokens.length) {
                const returnType = token.lexeme;
                const nextToken = this.tokens[i + 1];
                if (nextToken.type === 'id' && i + 2 < this.tokens.length && this.tokens[i + 2].lexeme === '(') {
                    this.functions.add(nextToken.lexeme);
                    this.addSymbol(nextToken.lexeme, returnType, 'function', nextToken);

                    let j = i + 3;
                    while (j < this.tokens.length && this.tokens[j].lexeme !== ')') {
                        if (['integer', 'float', 'void'].includes(this.tokens[j].type) || this.classes.has(this.tokens[j].lexeme)) {
                            const paramType = this.tokens[j].lexeme;
                            if (j + 1 < this.tokens.length && this.tokens[j + 1].type === 'id') {
                                this.parameters.add(this.tokens[j + 1].lexeme);
                                this.addSymbol(this.tokens[j + 1].lexeme, paramType, 'parameter', this.tokens[j + 1]);
                                j++;
                            }
                        }
                        j++;
                    }
                }
            }

            if (['integer', 'float', 'void'].includes(token.type) || this.classes.has(token.lexeme)) {
                const varType = token.lexeme;
                if (i + 1 < this.tokens.length && this.tokens[i + 1].type === 'id') {
                    const nextToken = this.tokens[i + 1];
                    if (!(i + 2 < this.tokens.length && this.tokens[i + 2].lexeme === '(')) {
                        this.addSymbol(nextToken.lexeme, varType, 'variable', nextToken);
                    }
                }
            }
        }
    }

    private addSymbol(name: string, type: string, kind: SymbolInfo['kind'], token: Token) {
        if (!this.symbols.has(name)) {
            this.symbols.set(name, []);
        }
        this.symbols.get(name)!.push({
            name,
            type,
            kind,
            line: token.line,
            column: token.column,
            length: token.length
        });
    }

    getSymbolInfo(name: string, line: number): SymbolInfo | null {
        const infos = this.symbols.get(name);
        if (!infos || infos.length === 0) return null;

        let bestMatch: SymbolInfo | null = null;
        for (const info of infos) {
            if (info.line <= line) {
                if (!bestMatch || info.line > bestMatch.line) {
                    bestMatch = info;
                }
            }
        }
        return bestMatch || infos[0];
    }

    getSemanticTokenType(token: Token, prevToken: Token | null, nextToken: Token | null): number | null {
        if (['invalidchar', 'invalidnum', 'invalidid'].includes(token.type)) {
            return 10;
        }

        if (['inlinecmt', 'blockcmt', 'unterminatedblockcomment'].includes(token.type)) return 8;

        if (['intnum', 'floatnum'].includes(token.type)) return 6;

        if (['if', 'then', 'else', 'while', 'do', 'end', 'return', 'public', 'private', 'local', 'inherits', 'and', 'or', 'not', 'read', 'write', 'main'].includes(token.type)) return 0;

        if (['integer', 'float', 'void'].includes(token.type)) return 1;

        if (token.type === 'class') return 0;

        if (['plus', 'minus', 'mult', 'div', 'eq', 'noteq', 'lt', 'gt', 'leq', 'geq', 'assign'].includes(token.type)) return 7;

        if (['semi', 'comma'].includes(token.type)) return 13;

        if (token.type === 'id') {
            if (prevToken && prevToken.lexeme === '.') {
                return 12;
            }

            if (nextToken && nextToken.lexeme === '(') {
                return 3;
            }

            const symbolInfo = this.getSymbolInfo(token.lexeme, token.line);
            if (symbolInfo) {
                switch (symbolInfo.kind) {
                    case 'class': return 2;
                    case 'function': return 3;
                    case 'method': return 12;
                    case 'property': return 11;
                    case 'parameter': return 4;
                    case 'variable': return 5;
                }
            }

            if (this.parameters.has(token.lexeme)) return 4;

            if (this.classes.has(token.lexeme)) return 2;
            if (this.functions.has(token.lexeme)) return 3;

            return 5;
        }

        return null;
    }

    buildSemanticTokens(): SemanticTokensBuilder {
        const builder = new SemanticTokensBuilder();

        for (let i = 0; i < this.tokens.length; i++) {
            const token = this.tokens[i];
            const prevToken = i > 0 ? this.tokens[i - 1] : null;
            const nextToken = i < this.tokens.length - 1 ? this.tokens[i + 1] : null;

            const column = token.column - 1;
            const line = token.line - 1;
            const semanticType = this.getSemanticTokenType(token, prevToken, nextToken);

            if (semanticType !== null) {
                if ((token.type === 'blockcmt' || token.type === 'unterminatedblockcomment') && token.lexeme.includes('\n')) {
                    const lines = token.lexeme.split('\n');
                    let currentLine = line;
                    let currentColumn = column;

                    for (let lineIdx = 0; lineIdx < lines.length; lineIdx++) {
                        const lineContent = lines[lineIdx];
                        const lineLength = lineContent.length;

                        if (lineLength > 0) {
                            builder.push(currentLine, currentColumn, lineLength, semanticType, 0);
                        }

                        currentLine++;
                        currentColumn = 0;
                    }
                } else {
                    builder.push(line, column, token.length, semanticType, 0);
                }
            }
        }

        return builder;
    }
}

const documentAnalyzers = new Map<string, SemanticAnalyzer>();

connection.onInitialize((params: InitializeParams) => {
    connection.console.log('SRC Language Server initializing...');
    const lexerPath = findLexerBinary();
    if (lexerPath) {
        connection.console.log(`Found LSPDriver at: ${lexerPath}`);
    } else {
        connection.console.error('LSPDriver binary not found! Run: make');
    }

    const result: InitializeResult = {
        capabilities: {
            textDocumentSync: TextDocumentSyncKind.Incremental,
            semanticTokensProvider: {
                legend: { tokenTypes, tokenModifiers },
                full: true
            },
            hoverProvider: true,
            definitionProvider: true
        }
    };
    return result;
});

documents.onDidChangeContent(change => {
    connection.console.log(`Document changed: ${change.document.uri}`);
    documentAnalyzers.delete(change.document.uri);
});

connection.languages.semanticTokens.on(async (params: SemanticTokensParams) => {
    connection.console.log(`Semantic tokens requested for: ${params.textDocument.uri}`);
    const document = documents.get(params.textDocument.uri);
    if (!document) {
        connection.console.error('Document not found');
        return { data: [] };
    }

    const tmpFile = path.join(os.tmpdir(), `lexer-${Date.now()}.src`);
    connection.console.log(`Writing temp file: ${tmpFile}`);

    try {
        fs.writeFileSync(tmpFile, document.getText());
    } catch (e) {
        connection.console.error(`Failed to write temp file: ${e}`);
        return { data: [] };
    }

    const lexerOutput = await runLexer(tmpFile);

    try {
        fs.unlinkSync(tmpFile);
    } catch (e) {
        connection.console.warn(`Failed to delete temp file: ${e}`);
    }

    if (!lexerOutput) {
        connection.console.error('No lexer output received');
        return { data: [] };
    }

    connection.console.log(`Processing ${lexerOutput.tokens.length} tokens`);

    const diagnostics: Diagnostic[] = lexerOutput.lexingErrors.map(err => ({
        severity: DiagnosticSeverity.Error,
        range: {
            start: { line: err.line - 1, character: err.column - 1 },
            end: { line: err.line - 1, character: err.column - 1 + err.length }
        },
        message: err.message,
        source: 'lexer'
    }));

    if (lexerOutput.syntaxErrors && lexerOutput.syntaxErrors.length > 0) {
        connection.console.log(`Processing ${lexerOutput.syntaxErrors.length} syntax errors`);
        for (const syntaxErr of lexerOutput.syntaxErrors) {
            if (syntaxErr.line !== undefined && syntaxErr.column !== undefined && syntaxErr.length !== undefined) {
                diagnostics.push({
                    severity: DiagnosticSeverity.Error,
                    range: {
                        start: { line: syntaxErr.line - 1, character: syntaxErr.column - 1 },
                        end: { line: syntaxErr.line - 1, character: syntaxErr.column - 1 + syntaxErr.length }
                    },
                    message: syntaxErr.message,
                    source: 'parser'
                });
            } else {
                const lineMatch = syntaxErr.message.match(/line (\d+):/);
                if (lineMatch) {
                    const line = parseInt(lineMatch[1], 10);
                    const messageWithoutPrefix = syntaxErr.message.replace(/^Syntax error at line \d+:\s*/, '');
                    diagnostics.push({
                        severity: DiagnosticSeverity.Error,
                        range: {
                            start: { line: line - 1, character: 0 },
                            end: { line: line - 1, character: Number.MAX_VALUE }
                        },
                        message: messageWithoutPrefix,
                        source: 'parser'
                    });
                }
            }
        }
    }

    if (diagnostics.length > 0) {
        connection.console.log(`Sending ${diagnostics.length} diagnostics`);
    }
    connection.sendDiagnostics({ uri: params.textDocument.uri, diagnostics });

    const analyzer = new SemanticAnalyzer(lexerOutput.tokens);
    documentAnalyzers.set(params.textDocument.uri, analyzer);

    const builder = analyzer.buildSemanticTokens();
    const result = builder.build();

    connection.console.log(`Built semantic tokens with ${result.data.length} values`);
    return result;
});

connection.onHover((params: HoverParams): Hover | null => {
    const document = documents.get(params.textDocument.uri);
    const analyzer = documentAnalyzers.get(params.textDocument.uri);

    if (!document || !analyzer) return null;

    const line = params.position.line;
    const character = params.position.character;
    const text = document.getText();
    const lines = text.split('\n');

    if (line >= lines.length) return null;

    const lineText = lines[line];
    const wordMatch = lineText.substring(0, character + 1).match(/[a-zA-Z_][a-zA-Z0-9_]*$/);

    if (!wordMatch) return null;

    const word = wordMatch[0];
    const symbolInfo = analyzer.getSymbolInfo(word, line + 1);

    if (!symbolInfo) return null;

    let hoverText = '';
    switch (symbolInfo.kind) {
        case 'variable':
            hoverText = `(variable) ${symbolInfo.name}: ${symbolInfo.type}`;
            break;
        case 'parameter':
            hoverText = `(parameter) ${symbolInfo.name}: ${symbolInfo.type}`;
            break;
        case 'function':
            hoverText = `(function) ${symbolInfo.name}(): ${symbolInfo.type}`;
            break;
        case 'method':
            hoverText = `(method) ${symbolInfo.name}(): ${symbolInfo.type}`;
            break;
        case 'property':
            hoverText = `(property) ${symbolInfo.name}: ${symbolInfo.type}`;
            break;
        case 'class':
            hoverText = `(class) ${symbolInfo.name}`;
            break;
    }

    return {
        contents: {
            kind: 'markdown',
            value: `\`\`\`src\n${hoverText}\n\`\`\``
        }
    };
});

connection.onDefinition((params: DefinitionParams): Location | null => {
    const document = documents.get(params.textDocument.uri);
    const analyzer = documentAnalyzers.get(params.textDocument.uri);

    if (!document || !analyzer) return null;

    const line = params.position.line;
    const character = params.position.character;
    const text = document.getText();
    const lines = text.split('\n');

    if (line >= lines.length) return null;

    const lineText = lines[line];
    const wordMatch = lineText.substring(0, character + 1).match(/[a-zA-Z_][a-zA-Z0-9_]*$/);

    if (!wordMatch) return null;

    const word = wordMatch[0];
    const symbolInfo = analyzer.getSymbolInfo(word, line + 1);

    if (!symbolInfo) return null;

    return {
        uri: params.textDocument.uri,
        range: {
            start: { line: symbolInfo.line - 1, character: symbolInfo.column - 1 },
            end: { line: symbolInfo.line - 1, character: symbolInfo.column - 1 + symbolInfo.length }
        }
    };
});

documents.listen(connection);

connection.onInitialized(() => {
    connection.console.log('SRC Language Server initialized and ready!');
});

connection.listen();

// TODO: massively update based on new architecture
