import {
    createConnection,
    TextDocuments,
    ProposedFeatures,
    InitializeParams,
    TextDocumentSyncKind,
    InitializeResult,
    SemanticTokensBuilder,
    SemanticTokensParams,
    Diagnostic,
    DiagnosticSeverity
} from 'vscode-languageserver/node';

import { TextDocument } from 'vscode-languageserver-textdocument';
import { spawn } from 'child_process';
import * as path from 'path';
import * as fs from 'fs';
import * as os from 'os';

const connection = createConnection(ProposedFeatures.all);
const documents = new TextDocuments(TextDocument);

const tokenTypes = [
    'keyword',
    'type',
    'class',
    'function',
    'parameter',
    'variable',
    'number',
    'operator',
    'comment',
    'string',
    'regexp'
];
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

interface LexerOutput {
    tokens: Token[];
    errors: LexerError[];
}

function findLexerBinary(): string | null {
    const possiblePaths = [
        path.join(__dirname, '../../../../../LexerJSON'),
        path.join(__dirname, '../../../../LexerJSON'),
        path.join(process.cwd(), 'LexerJSON')
    ];

    for (const p of possiblePaths) {
        if (fs.existsSync(p)) {
            return p;
        }
    }
    return null;
}

async function runLexer(filePath: string): Promise<LexerOutput | null> {
    const lexerPath = findLexerBinary();
    if (!lexerPath) {
        connection.console.error('LexerJSON binary not found. Run: make');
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

            if (stderr) {
                connection.console.warn(`Lexer stderr: ${stderr}`);
            }

            connection.console.log(`Lexer stdout length: ${stdout.length}`);

            try {
                const result = JSON.parse(stdout);
                connection.console.log(`Parsed ${result.tokens?.length || 0} tokens, ${result.errors?.length || 0} errors`);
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

connection.onInitialize((params: InitializeParams) => {
    connection.console.log('SRC Language Server initializing...');

    const lexerPath = findLexerBinary();
    if (lexerPath) {
        connection.console.log(`Found LexerJSON at: ${lexerPath}`);
    } else {
        connection.console.error('LexerJSON binary not found! Run: make');
    }

    const result: InitializeResult = {
        capabilities: {
            textDocumentSync: TextDocumentSyncKind.Incremental,
            semanticTokensProvider: {
                legend: {
                    tokenTypes: tokenTypes,
                    tokenModifiers: tokenModifiers
                },
                full: true
            }
        }
    };
    return result;
});

documents.onDidChangeContent(change => {
    connection.console.log(`Document changed: ${change.document.uri}`);
});

class DocumentAnalyzer {
    private classes = new Set<string>();
    private tokens: Token[] = [];
    private parameters = new Map<string, boolean>();

    constructor(tokens: Token[]) {
        this.tokens = tokens;
    }

    private getSemanticTokenType(tokenType: string, lexeme: string): number | null {
        if (['invalidchar', 'invalidnum', 'invalidid', 'unterminatedblockcomment'].includes(tokenType)) {
            return 10;
        }

        if (tokenType === 'inlinecmt' || tokenType === 'blockcmt') {
            return 8;
        }

        if (tokenType === 'intnum' || tokenType === 'floatnum') {
            return 6;
        }

        if (['if', 'then', 'else', 'while', 'do', 'end', 'return'].includes(tokenType)) {
            return 0;
        }

        if (['public', 'private', 'local', 'inherits', 'and', 'or', 'not', 'read', 'write', 'main'].includes(tokenType)) {
            return 0;
        }

        if (['integer', 'float', 'void'].includes(tokenType)) {
            return 1;
        }

        if (tokenType === 'class') {
            return 0;
        }

        if (['plus', 'minus', 'mult', 'div', 'eq', 'noteq', 'lt', 'gt', 'leq', 'geq', 'assign'].includes(tokenType)) {
            return 7;
        }

        if (tokenType === 'id') {
            if (this.parameters.has(lexeme)) {
                return 4;
            }
            if (this.classes.has(lexeme)) {
                return 2;
            }
            return 5;
        }

        return null;
    }

    analyze(): SemanticTokensBuilder {
        const builder = new SemanticTokensBuilder();

        for (let i = 0; i < this.tokens.length; i++) {
            const token = this.tokens[i];

            if (token.type === 'class' && i + 1 < this.tokens.length) {
                const nextToken = this.tokens[i + 1];
                if (nextToken.type === 'id') {
                    this.classes.add(nextToken.lexeme);
                }
            }

            if (token.lexeme === '(') {
                let j = i + 1;
                let parenDepth = 1;

                while (j < this.tokens.length && parenDepth > 0) {
                    if (this.tokens[j].lexeme === '(') parenDepth++;
                    if (this.tokens[j].lexeme === ')') parenDepth--;

                    if (parenDepth > 0) {
                        const isType = ['integer', 'float', 'void'].includes(this.tokens[j].type) || this.classes.has(this.tokens[j].lexeme);

                        if (isType && j + 1 < this.tokens.length && this.tokens[j + 1].type === 'id') {
                            this.parameters.set(this.tokens[j + 1].lexeme, true);
                            j++;
                        }
                    }
                    j++;
                }
            }
        }

        for (const token of this.tokens) {
            const column = token.column - 1;
            const line = token.line - 1;

            const semanticType = this.getSemanticTokenType(token.type, token.lexeme);

            if (semanticType !== null) {
                builder.push(line, column, token.length, semanticType, 0);
            }
        }

        return builder;
    }
}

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

    const diagnostics: Diagnostic[] = lexerOutput.errors.map(err => ({
        severity: DiagnosticSeverity.Error,
        range: {
            start: { line: err.line - 1, character: err.column - 1 },
            end: { line: err.line - 1, character: err.column - 1 + err.length }
        },
        message: err.message,
        source: 'lexer'
    }));

    if (diagnostics.length > 0) {
        connection.console.log(`Sending ${diagnostics.length} diagnostics`);
    }
    connection.sendDiagnostics({ uri: params.textDocument.uri, diagnostics });

    const analyzer = new DocumentAnalyzer(lexerOutput.tokens);
    const builder = analyzer.analyze();
    const result = builder.build();

    connection.console.log(`Built semantic tokens with ${result.data.length} values`);
    return result;
});

documents.listen(connection);

connection.onInitialized(() => {
    connection.console.log('SRC Language Server initialized and ready!');
});

connection.listen();
