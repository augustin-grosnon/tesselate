import { Diagnostic, DiagnosticSeverity, DiagnosticRelatedInformation } from 'vscode-languageserver/node';
import { LexerError, SyntaxError } from './types';
import { SemanticError, SemanticErrorSeverity } from './semantic/semanticErrors';

export class DiagnosticProvider
{
    createLexingDiagnostics(errors: LexerError[]): Diagnostic[]
    {
        return errors.map(err => ({
            severity: DiagnosticSeverity.Error,
            range:
            {
                start: { line: err.line - 1, character: err.column - 1 },
                end: { line: err.line - 1, character: err.column - 1 + err.length }
            },
            message: err.message,
            source: 'lspdriver'
        }));
    }

    createSyntaxDiagnostics(errors: SyntaxError[]): Diagnostic[]
    {
        const diagnostics: Diagnostic[] = [];

        for (const syntaxErr of errors)
        {
            if (syntaxErr.line !== undefined &&
                syntaxErr.column !== undefined &&
                syntaxErr.length !== undefined)
            {
                diagnostics.push({
                    severity: DiagnosticSeverity.Error,
                    range:
                    {
                        start: { line: syntaxErr.line - 1, character: syntaxErr.column - 1 },
                        end: { line: syntaxErr.line - 1, character: syntaxErr.column - 1 + syntaxErr.length }
                    },
                    message: syntaxErr.message,
                    source: 'parser'
                });
            }
            else
            {
                const lineMatch = syntaxErr.message.match(/line (\d+):/);
                if (lineMatch)
                {
                    const line = parseInt(lineMatch[1], 10);
                    const messageWithoutPrefix = syntaxErr.message
                        .replace(/^Syntax error at line \d+:\s*/, '');

                    diagnostics.push({
                        severity: DiagnosticSeverity.Error,
                        range:
                        {
                            start: { line: line - 1, character: 0 },
                            end: { line: line - 1, character: Number.MAX_VALUE }
                        },
                        message: messageWithoutPrefix,
                        source: 'parser'
                    });
                }
            }
        }

        return diagnostics;
    }

    createAllDiagnostics(
        uri: string,
        lexingErrors: LexerError[],
        syntaxErrors?: SyntaxError[],
        semanticErrors?: SemanticError[]
    ): Diagnostic[]
    {
        const diagnostics = this.createLexingDiagnostics(lexingErrors);

        if (syntaxErrors)
        {
            diagnostics.push(...this.createSyntaxDiagnostics(syntaxErrors));
        }

        if (semanticErrors)
        {
            diagnostics.push(...this.createSemanticDiagnostics(uri, semanticErrors));
        }

        return diagnostics;
    }

    createSemanticDiagnostics(uri: string, errors: SemanticError[]): Diagnostic[]
    {
        return errors.map(err =>
        {
            const severity = this.mapSemanticSeverity(err.severity);
            const startLine = Math.max(0, (err.line || 1) - 1);
            const startChar = Math.max(0, (err.column || 1) - 1);
            const safeLength = Math.max(1, err.length || 1);
            const diagnostic: Diagnostic =
            {
                severity,
                range:
                {
                    start: { line: startLine, character: startChar },
                    end: { line: startLine, character: startChar + safeLength }
                },
                message: err.message,
                source: 'semantic',
                code: err.kind
            };

            if (err.relatedInfo && err.relatedInfo.length > 0)
            {
                diagnostic.relatedInformation = err.relatedInfo.map(info => ({
                    location:
                    {
                        uri,
                        range:
                        {
                            start:
                            {
                                line: Math.max(0, (info.line || 1) - 1),
                                character: Math.max(0, (info.column || 1) - 1)
                            },
                            end:
                            {
                                line: Math.max(0, (info.line || 1) - 1),
                                character: Math.max(0, (info.column || 1) - 1) + Math.max(1, info.length || 1)
                            }
                        }
                    },
                    message: info.message
                }));
            }

            return diagnostic;
        });
    }

    private mapSemanticSeverity(severity: SemanticErrorSeverity): DiagnosticSeverity
    {
        switch (severity)
        {
            case SemanticErrorSeverity.Error:
                return DiagnosticSeverity.Error;
            case SemanticErrorSeverity.Warning:
                return DiagnosticSeverity.Warning;
            case SemanticErrorSeverity.Info:
                return DiagnosticSeverity.Information;
            case SemanticErrorSeverity.Hint:
                return DiagnosticSeverity.Hint;
        }
    }
}
