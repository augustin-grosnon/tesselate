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
            diagnostics.push(...this.createSemanticDiagnostics(semanticErrors));
        }

        return diagnostics;
    }

    createSemanticDiagnostics(errors: SemanticError[]): Diagnostic[]
    {
        return errors.map(err =>
        {
            const severity = this.mapSemanticSeverity(err.severity);
            const diagnostic: Diagnostic =
            {
                severity,
                range:
                {
                    start: { line: err.line - 1, character: err.column - 1 },
                    end: { line: err.line - 1, character: err.column - 1 + err.length }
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
                        uri: '',
                        range:
                        {
                            start: { line: info.line - 1, character: info.column - 1 },
                            end: { line: info.line - 1, character: info.column - 1 + info.length }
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
