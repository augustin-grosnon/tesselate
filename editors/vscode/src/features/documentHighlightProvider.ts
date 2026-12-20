import { DocumentHighlight, DocumentHighlightKind, DocumentHighlightParams } from 'vscode-languageserver/node';
import { TextDocument } from 'vscode-languageserver-textdocument';
import { SemanticAnalyzer } from '../semantic/semanticAnalyzer';

export class DocumentHighlightProvider
{
    constructor(private semanticAnalyzer: SemanticAnalyzer) {}

    provideDocumentHighlights(params: DocumentHighlightParams, document: TextDocument): DocumentHighlight[]
    {
        const line = params.position.line + 1;
        const character = params.position.character;
        const text = document.getText();
        const lines = text.split('\n');

        if (line - 1 >= lines.length) return [];

        const lineText = lines[line - 1];
        const word = this.getWordAtPosition(lineText, character);

        if (!word) return [];

        const symbol = this.semanticAnalyzer.getSymbol(word, line);
        if (!symbol) return [];

        const highlights: DocumentHighlight[] = [];

        if (!symbol.file)
        {
            highlights.push({
            range:
            {
                start: { line: symbol.line - 1, character: symbol.column - 1 },
                end: { line: symbol.line - 1, character: symbol.column - 1 + symbol.length }
            },
            kind: DocumentHighlightKind.Write
            });
        }

        for (const ref of symbol.references)
        {
            const kind = ref.kind === 'write'
                ? DocumentHighlightKind.Write
                : DocumentHighlightKind.Read;

            highlights.push({
                range:
                {
                    start: { line: ref.line - 1, character: ref.column - 1 },
                    end: { line: ref.line - 1, character: ref.column - 1 + ref.length }
                },
                kind
            });
        }

        return highlights;
    }

    private getWordAtPosition(line: string, character: number): string | null
    {
        const wordMatch = line.substring(0, character + 1).match(/[a-zA-Z_][a-zA-Z0-9_]*$/);
        return wordMatch ? wordMatch[0] : null;
    }
}
