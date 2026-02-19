import { DocumentSymbol, DocumentSymbolParams, SymbolKind } from 'vscode-languageserver/node';
import { ASTAnalyzer } from '../astAnalyzer';
import { ASTNode } from '../types';

export class DocumentSymbolProvider {
    constructor(
        private astAnalyzer: ASTAnalyzer,
        private ast: ASTNode | null
    ) {}

    provideDocumentSymbols(params: DocumentSymbolParams): DocumentSymbol[] {
        if (!this.ast) return [];

        return this.extractSymbols(this.ast);
    }

    private extractSymbols(node: ASTNode): DocumentSymbol[] {
        const symbols: DocumentSymbol[] = [];

        switch (node.type) {
            case 'Prog':
                if (node.children) {
                    for (const child of node.children) {
                        symbols.push(...this.extractSymbols(child));
                    }
                }
                break;

            case 'ClassList':
                if (node.children) {
                    for (const classNode of node.children) {
                        const classSymbol = this.createClassSymbol(classNode);
                        if (classSymbol) symbols.push(classSymbol);
                    }
                }
                break;

            case 'FuncDefList':
                if (node.children) {
                    for (const funcNode of node.children) {
                        const funcSymbol = this.createFunctionSymbol(funcNode);
                        if (funcSymbol) symbols.push(funcSymbol);
                    }
                }
                break;
        }

        return symbols;
    }

    private createClassSymbol(node: ASTNode): DocumentSymbol | null {
        if (node.type !== 'Class' || !node.children) return null;

        const className = this.findChildData(node, 'Id');
        if (!className) return null;

        const classInfo = this.astAnalyzer.getClassInfo(className);

        const symbol: DocumentSymbol = {
            name: className,
            kind: SymbolKind.Class,
            range: this.getRange(node),
            selectionRange: this.getRange(node),
            children: []
        };

        if (classInfo) {
            for (const [name, member] of classInfo.members) {
                symbol.children!.push({
                    name: `${name}: ${member.type}`,
                    kind: SymbolKind.Property,
                    range: {
                        start: { line: member.line - 1, character: member.column - 1 },
                        end: { line: member.line - 1, character: member.column - 1 + member.length }
                    },
                    selectionRange: {
                        start: { line: member.line - 1, character: member.column - 1 },
                        end: { line: member.line - 1, character: member.column - 1 + member.length }
                    }
                });
            }

            for (const [name, method] of classInfo.methods) {
                const params = method.parameters.map(p => `${p.name}: ${p.type}`).join(', ');
                symbol.children!.push({
                    name: `${name}(${params}): ${method.returnType}`,
                    kind: SymbolKind.Method,
                    range: {
                        start: { line: method.line - 1, character: method.column - 1 },
                        end: { line: method.line - 1, character: method.column - 1 + name.length }
                    },
                    selectionRange: {
                        start: { line: method.line - 1, character: method.column - 1 },
                        end: { line: method.line - 1, character: method.column - 1 + name.length }
                    }
                });
            }
        }

        return symbol;
    }

    private createFunctionSymbol(node: ASTNode): DocumentSymbol | null {
        if (node.type !== 'FuncDef' || !node.children) return null;

        const funcName = this.findChildData(node, 'Id');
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

    private getRange(node: ASTNode) {
        const line = (node.line || 1) - 1;
        const column = (node.column || 1) - 1;
        const length = node.length || 1;

        return {
            start: { line, character: column },
            end: { line, character: column + length }
        };
    }

    private findChildData(node: ASTNode, type: string): string | null {
        if (!node.children) return null;
        const child = node.children.find(c => c.type === type);
        return child?.data || null;
    }
}
