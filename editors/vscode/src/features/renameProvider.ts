import { RenameParams, WorkspaceEdit, TextEdit } from 'vscode-languageserver/node';
import { TextDocument } from 'vscode-languageserver-textdocument';
import { SemanticAnalyzer } from '../semantic/semanticAnalyzer';
import { Symbol } from '../semantic/symbolTable';

export class RenameProvider
{
    constructor(private semanticAnalyzer: SemanticAnalyzer) {}

    provideRename(params: RenameParams, document: TextDocument): WorkspaceEdit | null
    {
        const line = params.position.line + 1;
        const character = params.position.character;
        const text = document.getText();
        const lines = text.split('\n');

        if (line - 1 >= lines.length) return null;

        const lineText = lines[line - 1];
        const word = this.getWordAtPosition(lineText, character);

        if (!word) return null;

        const symbol = this.semanticAnalyzer.getSymbol(word, line);
        if (!symbol || symbol.file) return null;

        const edits: TextEdit[] = [];

        edits.push({
            range:
            {
                start: { line: symbol.line - 1, character: symbol.column - 1 },
                end: { line: symbol.line - 1, character: symbol.column - 1 + symbol.length }
            },
            newText: params.newName
        });

        for (const ref of symbol.references)
        {
            edits.push({
                range:
                {
                    start: { line: ref.line - 1, character: ref.column - 1 },
                    end: { line: ref.line - 1, character: ref.column - 1 + ref.length }
                },
                newText: params.newName
            });
        }

        return {
            changes:
            {
                [params.textDocument.uri]: edits
            }
        };
    }

    prepareRename(line: number, character: number, document: TextDocument): { range: any; placeholder: string } | null
    {
        const text = document.getText();
        const lines = text.split('\n');

        if (line >= lines.length) return null;

        const lineText = lines[line];
        const word = this.getWordAtPosition(lineText, character);

        if (!word) return null;

        const symbol = this.semanticAnalyzer.getSymbol(word, line + 1);
        if (!symbol || symbol.file) return null;

        const wordStart = lineText.substring(0, character + 1).lastIndexOf(word);

        return {
            range:
            {
                start: { line, character: wordStart },
                end: { line, character: wordStart + word.length }
            },
            placeholder: word
        };
    }

    private getWordAtPosition(line: string, character: number): string | null
    {
        const wordMatch = line.substring(0, character + 1).match(/[a-zA-Z_][a-zA-Z0-9_]*$/);
        return wordMatch ? wordMatch[0] : null;
    }
}
