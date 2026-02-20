import { Location, DefinitionParams } from 'vscode-languageserver/node';
import { TextDocument } from 'vscode-languageserver-textdocument';
import { SemanticAnalyzer } from '../semantic/semanticAnalyzer';

export class DefinitionProvider
{
    constructor(private semanticAnalyzer: SemanticAnalyzer) {}

    provideDefinition(params: DefinitionParams, document: TextDocument): Location | null
    {
        const line = params.position.line;
        const character = params.position.character;
        const text = document.getText();
        const lines = text.split('\n');

        if (line >= lines.length) return null;

        const lineText = lines[line];
        const word = this.getWordAtPosition(lineText, character);

        if (!word) return null;

        const symbolInfo = this.semanticAnalyzer.getSymbol(word, line + 1);
        if (symbolInfo)
        {
            return {
                uri: params.textDocument.uri,
                range:
                {
                    start: { line: symbolInfo.line - 1, character: symbolInfo.column - 1 },
                    end: { line: symbolInfo.line - 1, character: symbolInfo.column - 1 + symbolInfo.length }
                }
            };
        }

        const classInfo = this.semanticAnalyzer.getClass(word);
        if (classInfo)
        {
            return {
                uri: params.textDocument.uri,
                range:
                {
                    start: { line: classInfo.line - 1, character: classInfo.column - 1 },
                    end: { line: classInfo.line - 1, character: classInfo.column - 1 + word.length }
                }
            };
        }

        const funcInfo = this.semanticAnalyzer.getFunction(word);
        if (funcInfo)
        {
            return {
                uri: params.textDocument.uri,
                range:
                {
                    start: { line: funcInfo.line - 1, character: funcInfo.column - 1 },
                    end: { line: funcInfo.line - 1, character: funcInfo.column - 1 + word.length }
                }
            };
        }

        return null;
    }

    private getWordAtPosition(line: string, character: number): string | null
    {
        const wordMatch = line.substring(0, character + 1).match(/[a-zA-Z_][a-zA-Z0-9_]*$/);
        return wordMatch ? wordMatch[0] : null;
    }
}
