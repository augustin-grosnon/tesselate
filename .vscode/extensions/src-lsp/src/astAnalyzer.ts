import { ASTNode, SymbolInfo, ClassInfo, FunctionSignature, ParameterInfo, ScopeInfo } from './types';

export class ASTAnalyzer {
    private symbols = new Map<string, SymbolInfo[]>();
    private classes = new Map<string, ClassInfo>();
    private functions = new Map<string, FunctionSignature>();
    private scopes: ScopeInfo[] = [];
    private currentScope: ScopeInfo | null = null;

    constructor(private ast: ASTNode | null) {
        if (ast) {
            this.analyzeAST(ast);
        }
    }

    private analyzeAST(node: ASTNode) {
        this.currentScope = {
            name: 'global',
            type: 'global',
            symbols: new Map()
        };
        this.scopes.push(this.currentScope);

        this.visitNode(node);
    }

    private visitNode(node: ASTNode) {
        switch (node.type) {
            case 'Class':
                this.analyzeClass(node);
                break;
            case 'FuncDef':
                this.analyzeFunction(node);
                break;
            case 'VarDecl':
                this.analyzeVariable(node);
                break;
        }

        if (node.children) {
            for (const child of node.children) {
                this.visitNode(child);
            }
        }
    }

    private analyzeClass(node: ASTNode) {
        const className = this.findChildData(node, 'Id');
        if (!className) return;

        const classInfo: ClassInfo = {
            name: className,
            members: new Map(),
            methods: new Map(),
            line: node.line || 0,
            column: node.column || 0,
            inherits: this.extractInheritance(node)
        };

        const classScope: ScopeInfo = {
            name: className,
            type: 'class',
            parent: this.currentScope || undefined,
            symbols: new Map()
        };
        this.scopes.push(classScope);
        const parentScope = this.currentScope;
        this.currentScope = classScope;

        if (node.children) {
            for (const child of node.children) {
                if (child.type === 'VarDecl') {
                    const memberInfo = this.extractVarDecl(child);
                    if (memberInfo) {
                        classInfo.members.set(memberInfo.name, memberInfo);
                        this.addSymbol(memberInfo);
                    }
                } else if (child.type === 'FuncDef') {
                    const methodInfo = this.extractFuncDef(child);
                    if (methodInfo) {
                        classInfo.methods.set(methodInfo.name, methodInfo);
                    }
                }
            }
        }

        this.classes.set(className, classInfo);
        this.currentScope = parentScope;
    }

    private analyzeFunction(node: ASTNode) {
        const funcInfo = this.extractFuncDef(node);
        if (!funcInfo) return;

        this.functions.set(funcInfo.name, funcInfo);

        const funcScope: ScopeInfo = {
            name: funcInfo.name,
            type: 'function',
            parent: this.currentScope || undefined,
            symbols: new Map()
        };
        this.scopes.push(funcScope);
        const parentScope = this.currentScope;
        this.currentScope = funcScope;

        for (const param of funcInfo.parameters) {
            const paramSymbol: SymbolInfo = {
                name: param.name,
                type: param.type,
                kind: 'parameter',
                line: node.line || 0,
                column: node.column || 0,
                length: param.name.length,
                scope: funcScope.name
            };
            this.addSymbol(paramSymbol);
        }

        const statBlock = node.children?.find(c => c.type === 'StatBlock');
        if (statBlock && statBlock.children) {
            for (const child of statBlock.children) {
                this.visitNode(child);
            }
        }

        this.currentScope = parentScope;
    }

    private analyzeVariable(node: ASTNode) {
        const varInfo = this.extractVarDecl(node);
        if (varInfo) {
            this.addSymbol(varInfo);
        }
    }

    private extractFuncDef(node: ASTNode): FunctionSignature | null {
        if (node.type !== 'FuncDef' || !node.children) return null;

        const returnTypeNode = node.children.find(c => c.type === 'Type');
        const returnType = returnTypeNode?.data || 'void';

        const idNode = node.children.find(c => c.type === 'Id');
        const name = idNode?.data;
        if (!name) return null;

        const paramListNode = node.children.find(c => c.type === 'ParamList');
        const parameters: ParameterInfo[] = [];

        if (paramListNode && paramListNode.children) {
            for (const paramNode of paramListNode.children) {
                if (paramNode.type === 'VarDecl') {
                    const typeNode = paramNode.children?.find(c => c.type === 'Type');
                    const paramIdNode = paramNode.children?.find(c => c.type === 'Id');
                    const dimListNode = paramNode.children?.find(c => c.type === 'DimList');

                    if (typeNode && paramIdNode) {
                        parameters.push({
                            name: paramIdNode.data || '',
                            type: typeNode.data || '',
                            dimensions: this.extractDimensions(dimListNode)
                        });
                    }
                }
            }
        }

        return {
            name,
            returnType,
            parameters,
            line: node.line || 0,
            column: node.column || 0
        };
    }

    private extractVarDecl(node: ASTNode): SymbolInfo | null {
        if (node.type !== 'VarDecl' || !node.children) return null;

        const typeNode = node.children.find(c => c.type === 'Type');
        const idNode = node.children.find(c => c.type === 'Id');

        if (!typeNode || !idNode) return null;

        return {
            name: idNode.data || '',
            type: typeNode.data || '',
            kind: 'variable',
            line: node.line || 0,
            column: node.column || 0,
            length: (idNode.data || '').length,
            scope: this.currentScope?.name
        };
    }

    private extractInheritance(node: ASTNode): string[] | undefined {
        // TODO: Implement based on grammar
        return undefined;
    }

    private extractDimensions(dimListNode: ASTNode | undefined): number[] | undefined {
        if (!dimListNode || !dimListNode.children || dimListNode.children.length === 0) {
            return undefined;
        }

        const dims: number[] = [];
        for (const dimNode of dimListNode.children) {
            if (dimNode.type === 'Dim') {
                const dim = dimNode.data ? parseInt(dimNode.data, 10) : 0;
                dims.push(dim);
            }
        }
        return dims.length > 0 ? dims : undefined;
    }

    private findChildData(node: ASTNode, type: string): string | null {
        if (!node.children) return null;
        const child = node.children.find(c => c.type === type);
        return child?.data || null;
    }

    private addSymbol(symbol: SymbolInfo) {
        if (!this.symbols.has(symbol.name)) {
            this.symbols.set(symbol.name, []);
        }
        this.symbols.get(symbol.name)!.push(symbol);

        if (this.currentScope) {
            this.currentScope.symbols.set(symbol.name, symbol);
        }
    }

    getSymbolInfo(name: string, line: number): SymbolInfo | null {
        const infos = this.symbols.get(name);
        if (!infos || infos.length === 0) return null;

        let bestMatch: SymbolInfo | null = null;
        for (const info of infos) {
            if (info.line <= line) {
                if (!bestMatch || info.line > bestMatch.line) {
                    bestMatch = info;
                }
            }
        }
        return bestMatch || infos[0];
    }

    getClassInfo(name: string): ClassInfo | undefined {
        return this.classes.get(name);
    }

    getFunctionSignature(name: string): FunctionSignature | undefined {
        return this.functions.get(name);
    }

    getAllClasses(): Map<string, ClassInfo> {
        return this.classes;
    }

    getAllFunctions(): Map<string, FunctionSignature> {
        return this.functions;
    }

    getAllSymbols(): Map<string, SymbolInfo[]> {
        return this.symbols;
    }
}
