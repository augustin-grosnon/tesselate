import { CodeAction, CodeActionKind, CodeActionParams, Diagnostic } from 'vscode-languageserver/node';
import { TextDocument } from 'vscode-languageserver-textdocument';
import { SemanticAnalyzer } from '../semantic/semanticAnalyzer';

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
                                    start: { line: diagnostic.range.start.line, character: 0 },
                                    end: { line: diagnostic.range.start.line, character: 0 }
                                },
                                newText: `integer ${varName};\n`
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
            // TODO: implement, could use edit distance to suggest similar member names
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

            actions.push({
                title: 'Extract to variable',
                kind: CodeActionKind.RefactorExtract,
                edit:
                {
                    // TODO: implement, would need to analyze the selection and create appropriate variable
                }
            });
        }

        if (range.start.line !== range.end.line)
        {
            actions.push({
                title: 'Extract to method',
                kind: CodeActionKind.RefactorExtract,
                edit:
                {
                    // TODO: implement, would need to analyze the selection and create method
                }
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
