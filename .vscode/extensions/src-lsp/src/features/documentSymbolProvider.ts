import { DocumentSymbol, DocumentSymbolParams, SymbolKind } from 'vscode-languageserver/node';
import { ASTAnalyzer } from '../astAnalyzer';
import { ASTNode, ASTNodeType } from '../types';
import { Logger } from '../utils';

export class DocumentSymbolProvider
{
    constructor(
        private astAnalyzer: ASTAnalyzer,
        private ast: ASTNode | null,
        private logger?: Logger
    ) {}

    provideDocumentSymbols(params: DocumentSymbolParams): DocumentSymbol[]
    {
        if (!this.ast) return [];

        return this.extractSymbols(this.ast);
    }

    private extractSymbols(node: ASTNode): DocumentSymbol[]
    {
        const symbols: DocumentSymbol[] = [];

        switch (node.type)
        {
            case ASTNodeType.Prog:
                if (node.children)
                {
                    for (const child of node.children)
                    {
                        symbols.push(...this.extractSymbols(child));
                    }
                }
                break;

            case ASTNodeType.ClassList:
                if (node.children)
                {
                    for (const classNode of node.children)
                    {
                        const classSymbol = this.createClassSymbol(classNode);
                        if (classSymbol) symbols.push(classSymbol);
                    }
                }
                break;

            case ASTNodeType.FuncDefList:
                if (node.children)
                {
                    for (const funcNode of node.children)
                    {
                        const funcSymbol = this.createFunctionSymbol(funcNode);
                        if (funcSymbol) symbols.push(funcSymbol);
                    }
                }
                break;
        }

        return symbols;
    }

    private createClassSymbol(node: ASTNode): DocumentSymbol | null
    {
        if (node.type !== ASTNodeType.ClassDecl || !node.children) return null;

        const className = this.findChildData(node, ASTNodeType.Id);
        if (!className) return null;

        const classInfo = this.astAnalyzer.getClassInfo(className);

        const symbol: DocumentSymbol =
        {
            name: className,
            kind: SymbolKind.Class,
            range: this.getRange(node),
            selectionRange: this.getRange(node),
            children: []
        };

        if (classInfo)
        {
            for (const [name, member] of classInfo.members)
            {
                const startPos = this.safePosition(member.line, member.column);
                const endColumn = startPos.character + member.length;

                symbol.children?.push({
                    name: `${name}: ${member.type}`,
                    kind: SymbolKind.Property,
                    range:
                    {
                        start: startPos,
                        end: { line: startPos.line, character: endColumn }
                    },
                    selectionRange:
                    {
                        start: startPos,
                        end: { line: startPos.line, character: endColumn }
                    }
                });
            }

            for (const [name, method] of classInfo.methods)
            {
                const params = method.parameters.map(p => `${p.name}: ${p.type}`).join(', ');
                const startPos = this.safePosition(method.line, method.column);
                const endColumn = startPos.character + name.length;

                symbol.children?.push({
                    name: `${name}(${params}): ${method.returnType}`,
                    kind: SymbolKind.Method,
                    range:
                    {
                        start: startPos,
                        end: { line: startPos.line, character: endColumn }
                    },
                    selectionRange:
                    {
                        start: startPos,
                        end: { line: startPos.line, character: endColumn }
                    }
                });
            }
        }

        return symbol;
    }

    private createFunctionSymbol(node: ASTNode): DocumentSymbol | null
    {
        if (node.type !== ASTNodeType.FuncDef || !node.children) return null;

        const funcName = this.findChildData(node, ASTNodeType.Id);
        if (!funcName) return null;

        const funcInfo = this.astAnalyzer.getFunctionSignature(funcName);
        const params = funcInfo
            ? funcInfo.parameters.map(p => `${p.name}: ${p.type}`).join(', ')
            : '';

        const returnType = funcInfo ? funcInfo.returnType : 'void';

        return {
            name: `${funcName}(${params}): ${returnType}`,
            kind: SymbolKind.Function,
            range: this.getRange(node),
            selectionRange: this.getRange(node)
        };
    }

    private getRange(node: ASTNode)
    {
        const line = (node.line || 1) - 1;
        const column = (node.column || 1) - 1;
        const length = node.length || 1;

        return {
            start: { line: Math.max(0, line), character: Math.max(0, column) },
            end: { line: Math.max(0, line), character: Math.max(0, column + length) }
        };
    }

    private safePosition(line: number, column: number)
    {
        const safeLine = Math.max(0, (line || 1) - 1);
        const safeColumn = Math.max(0, (column || 1) - 1);
        return { line: safeLine, character: safeColumn };
    }

    private findChildData(node: ASTNode, type: ASTNodeType): string | null
    {
        if (!node.children) return null;
        const child = node.children.find(c => c.type === type);
        return child?.data || null;
    }
}
