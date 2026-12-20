import { Location, ReferenceParams } from 'vscode-languageserver/node';
import { pathToFileURL } from 'url';
import { TextDocument } from 'vscode-languageserver-textdocument';
import { Token } from '../types';
import { SemanticAnalyzer } from '../semantic/semanticAnalyzer';

export class ReferenceProvider
{
    constructor(
        private semanticAnalyzer: SemanticAnalyzer,
        private tokens: Token[]
    ) {}

    provideReferences(params: ReferenceParams, document: TextDocument): Location[]
    {
        const line = params.position.line;
        const character = params.position.character;
        const text = document.getText();
        const lines = text.split('\n');

        if (line >= lines.length) return [];

        const lineText = lines[line];
        const word = this.getWordAtPosition(lineText, character);

        if (!word) return [];

        const symbol = this.semanticAnalyzer.getSymbol(word, line + 1);
        if (!symbol) return [];

        const locations: Location[] = [];

        if (params.context.includeDeclaration)
        {
            locations.push({
                uri: symbol.file ? pathToFileURL(symbol.file).href : params.textDocument.uri,
                range:
                {
                    start: { line: symbol.line - 1, character: symbol.column - 1 },
                    end: { line: symbol.line - 1, character: symbol.column - 1 + symbol.length }
                }
            });
        }

        for (const ref of symbol.references)
        {
            locations.push({
                uri: params.textDocument.uri,
                range:
                {
                    start: { line: ref.line - 1, character: ref.column - 1 },
                    end: { line: ref.line - 1, character: ref.column - 1 + ref.length }
                }
            });
        }

        return locations;
    }

    private getWordAtPosition(line: string, character: number): string | null
    {
        const wordMatch = line.substring(0, character + 1).match(/[a-zA-Z_][a-zA-Z0-9_]*$/);
        return wordMatch ? wordMatch[0] : null;
    }
}
