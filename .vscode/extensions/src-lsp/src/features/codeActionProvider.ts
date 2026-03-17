import { CodeAction, CodeActionKind, CodeActionParams, Diagnostic, TextEdit } from 'vscode-languageserver/node';
import { TextDocument } from 'vscode-languageserver-textdocument';
import { SemanticAnalyzer } from '../semantic/semanticAnalyzer';

function getLine(doc: TextDocument, line: number): string
{
    if (line < 0) return '';
    return doc.getText({ start: { line, character: 0 }, end: { line, character: Number.MAX_SAFE_INTEGER } });
}

function findLocalInsertLine(doc: TextDocument, fromLine: number): number
{
    for (let i = fromLine - 1; i >= 0; i--)
    {
        const text = getLine(doc, i).trim();
        if (text === 'local') return i + 1;
    }

    let depth = 0;
    for (let i = fromLine - 1; i >= 0; i--)
    {
        const text = getLine(doc, i).trim();
        if (/\bend\b/.test(text)) { depth++; }
        else if (/\bdo\b/.test(text))
        {
            if (depth === 0) return i;
            depth--;
        }
    }
    return fromLine;
}

function findFunctionDefLine(doc: TextDocument, fromLine: number): number
{
    for (let i = fromLine - 1; i >= 0; i--)
    {
        const text = getLine(doc, i).trim();
        if (text === 'main') return i;
        if (text === 'local' && i > 0) return i - 1;
    }
    return 0;
}

function lineIndent(doc: TextDocument, line: number): string
{
    return getLine(doc, line).match(/^(\s*)/)?.[1] ?? '';
}

function levenshtein(a: string, b: string): number
{
    const m = a.length, n = b.length;
    const dp = Array.from({ length: m + 1 }, (_, i) =>
        Array.from({ length: n + 1 }, (_, j) => (i === 0 ? j : j === 0 ? i : 0))
    );
    for (let i = 1; i <= m; i++)
        for (let j = 1; j <= n; j++)
            dp[i][j] = a[i - 1] === b[j - 1]
                ? dp[i - 1][j - 1]
                : 1 + Math.min(dp[i - 1][j], dp[i][j - 1], dp[i - 1][j - 1]);
    return dp[m][n];
}

export class CodeActionProvider
{
    constructor(private semanticAnalyzer: SemanticAnalyzer) {}

    provideCodeActions(params: CodeActionParams, document: TextDocument): CodeAction[]
    {
        const actions: CodeAction[] = [];

        for (const diagnostic of params.context.diagnostics)
        {
            const quickFixes = this.getQuickFixes(diagnostic, document);
            actions.push(...quickFixes);
        }

        const refactorActions = this.getRefactoringActions(params, document);
        actions.push(...refactorActions);

        return actions;
    }

    private getQuickFixes(diagnostic: Diagnostic, document: TextDocument): CodeAction[]
    {
        const actions: CodeAction[] = [];

        if (diagnostic.message.includes('Undeclared variable'))
        {
            const varName = this.extractQuotedName(diagnostic.message);
            if (varName)
            {
                const insertLine = findLocalInsertLine(document, diagnostic.range.start.line);
                const indent = lineIndent(document, insertLine) || '    ';
                actions.push({
                    title: `Declare variable '${varName}'`,
                    kind: CodeActionKind.QuickFix,
                    diagnostics: [diagnostic],
                    edit:
                    {
                        changes:
                        {
                            [document.uri]: [{
                                range:
                                {
                                    start: { line: insertLine, character: 0 },
                                    end: { line: insertLine, character: 0 }
                                },
                                newText: `${indent}integer ${varName};\n`
                            }]
                        }
                    }
                });
            }
        }

        if (diagnostic.message.includes('Type mismatch'))
        {
            const match = diagnostic.message.match(/expected '(\w+)', got '(\w+)'/);
            if (match)
            {
                const [, expectedType, actualType] = match;
                if (expectedType === 'float' && actualType === 'integer')
                {
                    actions.push({
                        title: `Convert to float`,
                        kind: CodeActionKind.QuickFix,
                        diagnostics: [diagnostic],
                    });
                }
            }
        }

        if (diagnostic.message.includes('has no member'))
        {
            const classMatch = diagnostic.message.match(/Class '([^']+)' has no member '([^']+)'/);
            if (classMatch)
            {
                const [, className, memberName] = classMatch;
                const classInfo = this.semanticAnalyzer.getClass(className);
                if (classInfo)
                {
                    const allMembers = [
                        ...classInfo.members.keys(),
                        ...(classInfo.methodOverloads ? classInfo.methodOverloads.keys() : classInfo.methods.keys())
                    ];
                    const suggestions = allMembers
                        .filter(m => levenshtein(m, memberName) <= 3)
                        .sort((a, b) => levenshtein(a, memberName) - levenshtein(b, memberName));

                    for (const suggestion of suggestions)
                    {
                        actions.push({
                            title: `Did you mean '${suggestion}'?`,
                            kind: CodeActionKind.QuickFix,
                            diagnostics: [diagnostic],
                            edit:
                            {
                                changes:
                                {
                                    [document.uri]: [{
                                        range: diagnostic.range,
                                        newText: suggestion
                                    }]
                                }
                            }
                        });
                    }
                }
            }
        }

        return actions;
    }

    private getRefactoringActions(params: CodeActionParams, document: TextDocument): CodeAction[]
    {
        const actions: CodeAction[] = [];
        const range = params.range;

        if (range.start.line === range.end.line &&
            range.start.character !== range.end.character)
        {
            const selectedText = document.getText(range);
            const stmtIndent = lineIndent(document, range.start.line);
            const varName = 'extracted';

            const declInsertLine = findLocalInsertLine(document, range.start.line);
            const declIndent = lineIndent(document, declInsertLine) || '    ';

            const edits: TextEdit[] = [
                {
                    range: {
                        start: { line: declInsertLine, character: 0 },
                        end: { line: declInsertLine, character: 0 }
                    },
                    newText: `${declIndent}integer ${varName};\n`
                },
                {
                    range: {
                        start: { line: range.start.line, character: 0 },
                        end: { line: range.start.line, character: 0 }
                    },
                    newText: `${stmtIndent}${varName} = ${selectedText};\n`
                },
                {
                    range,
                    newText: varName
                }
            ];

            actions.push({
                title: 'Extract to variable',
                kind: CodeActionKind.RefactorExtract,
                edit: { changes: { [document.uri]: edits } }
            });
        }

        if (range.start.line !== range.end.line)
        {
            const fullRange = {
                start: { line: range.start.line, character: 0 },
                end: { line: range.end.line + 1, character: 0 }
            };
            const selectedLines = document.getText(fullRange);
            const callIndent = lineIndent(document, range.start.line);

            const indentedBody = selectedLines
                .split('\n')
                .map(l => `    ${l}`)
                .join('\n');

            const methodName = 'extractedMethod';
            const methodStub = `${methodName}() : void\n  local\n  do\n${indentedBody}  end\n\n`;

            const funcDefLine = findFunctionDefLine(document, range.start.line);
            const edits: TextEdit[] = [
                {
                    range: {
                        start: { line: funcDefLine, character: 0 },
                        end: { line: funcDefLine, character: 0 }
                    },
                    newText: methodStub
                },
                {
                    range: fullRange,
                    newText: `${callIndent}${methodName}();\n`
                }
            ];

            actions.push({
                title: 'Extract to method',
                kind: CodeActionKind.RefactorExtract,
                edit: { changes: { [document.uri]: edits } }
            });
        }

        return actions;
    }

    private extractQuotedName(message: string): string | null
    {
        const match = message.match(/'([^']+)'/);
        return match ? match[1] : null;
    }
}
