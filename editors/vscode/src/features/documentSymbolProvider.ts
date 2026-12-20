import { DocumentSymbol, DocumentSymbolParams, SymbolKind } from 'vscode-languageserver/node';
import { SemanticAnalyzer } from '../semantic/semanticAnalyzer';
import { ClassInfo, FunctionSignature } from '../types';

export class DocumentSymbolProvider
{
    constructor(private semanticAnalyzer: SemanticAnalyzer) {}

    provideDocumentSymbols(_params: DocumentSymbolParams): DocumentSymbol[]
    {
        const symbols: DocumentSymbol[] = [];

        for (const [, cls] of this.semanticAnalyzer.getAllClasses())
        {
            if (cls.file) { continue; }
            symbols.push(this.createClassSymbol(cls));
        }

        for (const [, func] of this.semanticAnalyzer.getAllFunctions())
        {
            if (func.name.includes('.') || func.file) { continue; }
            symbols.push(this.createFunctionSymbol(func));
        }

        return symbols;
    }

    private createClassSymbol(cls: ClassInfo): DocumentSymbol
    {
        const startPos = this.safePosition(cls.line, cls.column);

        const symbol: DocumentSymbol =
        {
            name: cls.name,
            kind: SymbolKind.Class,
            range: { start: startPos, end: { line: startPos.line, character: startPos.character + cls.name.length } },
            selectionRange: { start: startPos, end: { line: startPos.line, character: startPos.character + cls.name.length } },
            children: []
        };

        for (const [name, member] of cls.members)
        {
            const memberPos = this.safePosition(member.line, member.column);
            const endChar = memberPos.character + member.length;

            symbol.children!.push({
                name: `${name}: ${member.type}`,
                kind: SymbolKind.Property,
                range: { start: memberPos, end: { line: memberPos.line, character: endChar } },
                selectionRange: { start: memberPos, end: { line: memberPos.line, character: endChar } }
            });
        }

        for (const overloads of cls.methodOverloads?.values() ?? [])
        {
            for (const method of overloads)
            {
                const params = method.parameters.map(p => `${p.name}: ${p.type}`).join(', ');
                const methodPos = this.safePosition(method.line, method.column);
                const endChar = methodPos.character + method.name.length;

                symbol.children!.push({
                    name: `${method.name}(${params}): ${method.returnType}`,
                    kind: SymbolKind.Method,
                    range: { start: methodPos, end: { line: methodPos.line, character: endChar } },
                    selectionRange: { start: methodPos, end: { line: methodPos.line, character: endChar } }
                });
            }
        }

        return symbol;
    }

    private createFunctionSymbol(func: FunctionSignature): DocumentSymbol
    {
        const params = func.parameters.map(p => `${p.name}: ${p.type}`).join(', ');
        const startPos = this.safePosition(func.line, func.column);

        return {
            name: `${func.name}(${params}): ${func.returnType}`,
            kind: SymbolKind.Function,
            range: { start: startPos, end: { line: startPos.line, character: startPos.character + func.name.length } },
            selectionRange: { start: startPos, end: { line: startPos.line, character: startPos.character + func.name.length } }
        };
    }

    private safePosition(line: number, column: number)
    {
        return {
            line: Math.max(0, (line || 1) - 1),
            character: Math.max(0, (column || 1) - 1)
        };
    }
}
