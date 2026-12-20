import { CompletionItem, CompletionItemKind, CompletionParams, TextDocumentPositionParams } from 'vscode-languageserver/node';
import { TextDocument } from 'vscode-languageserver-textdocument';
import { SemanticAnalyzer } from '../semantic/semanticAnalyzer';

export class CompletionProvider
{
    constructor(private semanticAnalyzer: SemanticAnalyzer) {}

    provideCompletion(params: CompletionParams, document: TextDocument): CompletionItem[]
    {
        const completions: CompletionItem[] = [];

        completions.push(...this.getKeywordCompletions());

        completions.push(...this.getTypeCompletions());

        completions.push(...this.getSymbolCompletions(params, document));

        return completions;
    }

    private getKeywordCompletions(): CompletionItem[]
    {
        const keywords =
        [
            'if', 'else', 'while', 'return', 'class', 'pub', 'fn', 'let', 'read', 'print', 'import'
        ];

        return keywords.map(keyword => ({
            label: keyword,
            kind: CompletionItemKind.Keyword,
            detail: 'keyword'
        }));
    }

    private getTypeCompletions(): CompletionItem[]
    {
        const types = ['int', 'float'];

        const typeCompletions: CompletionItem[] = types.map((type): CompletionItem => ({
            label: type,
            kind: CompletionItemKind.Keyword,
            detail: 'type'
        }));

        const classes = this.semanticAnalyzer.getAllClasses();
        for (const [name, classInfo] of classes)
        {
            typeCompletions.push({
                label: name,
                kind: CompletionItemKind.Class,
                detail: 'class',
                documentation: this.getClassDocumentation(classInfo)
            });
        }

        return typeCompletions;
    }

    private getSymbolCompletions(params: TextDocumentPositionParams, document: TextDocument): CompletionItem[]
    {
        const completions: CompletionItem[] = [];

        const symbols = this.semanticAnalyzer.getAllSymbols();
        for (const symbol of symbols)
        {
            let kind: CompletionItemKind;
            switch (symbol.kind)
            {
                case 'variable':
                    kind = CompletionItemKind.Variable;
                    break;
                case 'parameter':
                    kind = CompletionItemKind.Variable;
                    break;
                case 'function':
                    kind = CompletionItemKind.Function;
                    break;
                case 'method':
                    kind = CompletionItemKind.Method;
                    break;
                case 'property':
                    kind = CompletionItemKind.Property;
                    break;
                case 'class':
                    kind = CompletionItemKind.Class;
                    break;
                default:
                    kind = CompletionItemKind.Text;
            }

            completions.push({
                label: symbol.name,
                kind,
                detail: symbol.type,
                documentation: symbol.scope ? `Scope: ${symbol.scope.name}` : undefined
            });
        }

        const functions = this.semanticAnalyzer.getAllFunctions();
        for (const [, funcInfo] of functions)
        {
            const paramsList = funcInfo.parameters.map(p => `${p.name}: ${p.type}`).join(', ');

            completions.push({
                label: funcInfo.name,
                kind: CompletionItemKind.Function,
                detail: `fn ${funcInfo.name}(${paramsList})${funcInfo.returnType === 'void' ? '' : ` -> ${funcInfo.returnType}`}`,
                insertText: `${funcInfo.name}($0)`,
                insertTextFormat: 2
            });
        }

        return completions;
    }

    private getClassDocumentation(classInfo: any): string
    {
        let doc = `class ${classInfo.name}`;

        if (classInfo.inherits && classInfo.inherits.length > 0)
        {
            doc += ` : ${classInfo.inherits.join(', ')}`;
        }

        return doc;
    }
}
