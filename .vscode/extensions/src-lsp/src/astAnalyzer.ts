import { ASTNode, SymbolInfo, ClassInfo, FunctionSignature, ParameterInfo, ScopeInfo, ASTNodeType } from './types';
import { Logger } from './utils';

export class ASTAnalyzer
{
    private symbols = new Map<string, SymbolInfo[]>();
    private classes = new Map<string, ClassInfo>();
    private functions = new Map<string, FunctionSignature>();
    private scopes: ScopeInfo[] = [];
    private currentScope: ScopeInfo | null = null;
    private logger?: Logger;

    constructor(ast: ASTNode | null, logger?: Logger)
    {
        this.logger = logger;
        if (ast)
        {
            this.analyzeAST(ast);
        }
    }

    private analyzeAST(node: ASTNode)
    {
        this.currentScope =
        {
            name: 'global',
            type: 'global',
            symbols: new Map()
        };
        this.scopes.push(this.currentScope);
        this.logger?.log(`[ASTAnalyzer] Starting AST analysis with global scope`);

        this.visitNode(node);
    }

    private visitNode(node: ASTNode)
    {
        switch (node.type)
        {
            case ASTNodeType.Class:
                this.analyzeClass(node);
                return;
            case ASTNodeType.FuncDef:
            case ASTNodeType.MemberFunc:
                this.analyzeFunction(node);
                return;
            // case ASTNodeType.MemberFuncDecl:
            //     this.analyzeFunctionDeclaration(node);
            //     return;
            case ASTNodeType.VarDecl:
                this.analyzeVariable(node);
                return;
        }

        if (node.children)
        {
            for (const child of node.children)
            {
                this.visitNode(child);
            }
        }
    }

    private analyzeClass(node: ASTNode)
    {
        const className = this.findChildData(node, ASTNodeType.Id);
        if (!className) return;

        const classInfo: ClassInfo =
        {
            name: className,
            members: new Map(),
            methods: new Map(),
            line: node.line || 0,
            column: node.column || 0,
            inherits: this.extractInheritance(node)
        };

        const classScope: ScopeInfo =
        {
            name: className,
            type: 'class',
            parent: this.currentScope || undefined,
            symbols: new Map()
        };
        this.scopes.push(classScope);
        this.logger?.log(`[ASTAnalyzer] Entering class scope '${classScope.name}'`);
        const parentScope = this.currentScope;
        this.currentScope = classScope;

        if (node.children)
        {
            for (const child of node.children)
            {
                if (child.type === ASTNodeType.MemberDeclList)
                {
                    this.analyzeMemberDeclList(child, classInfo);
                }
                else if (child.type === ASTNodeType.VarDecl)
                {
                    const memberInfo = this.extractVarDecl(child);
                    if (memberInfo)
                    {
                        classInfo.members.set(memberInfo.name, memberInfo);
                        this.addSymbol(memberInfo);
                    }
                }
                // else if (child.type === ASTNodeType.FuncDef || child.type === ASTNodeType.MemberFuncDecl)
                else if (child.type === ASTNodeType.FuncDef || child.type === ASTNodeType.MemberFunc)
                {
                    const methodInfo = this.extractFuncDef(child);
                    if (methodInfo)
                    {
                        classInfo.methods.set(methodInfo.name, methodInfo);
                    }
                }
            }
        }

        this.classes.set(className, classInfo);
        this.currentScope = parentScope;
    }

    private analyzeFunction(node: ASTNode)
    {
        const funcInfo = this.extractFuncDef(node);
        if (!funcInfo) return;

        this.functions.set(funcInfo.name, funcInfo);

        const funcScope: ScopeInfo =
        {
            name: funcInfo.name,
            type: 'function',
            parent: this.currentScope || undefined,
            symbols: new Map()
        };
        this.scopes.push(funcScope);
        this.logger?.log(`[ASTAnalyzer] Entering function scope '${funcScope.name}'`);
        const parentScope = this.currentScope;
        this.currentScope = funcScope;

        for (const param of funcInfo.parameters)
        {
            const paramSymbol: SymbolInfo =
            {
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

        const statBlock = node.children?.find(c => c.type === ASTNodeType.StatBlock);
        if (statBlock && statBlock.children)
        {
            for (const child of statBlock.children)
            {
                this.visitNode(child);
            }
        }

        this.currentScope = parentScope;
    }

    private analyzeFunctionDeclaration(node: ASTNode)
    {
        const funcInfo = this.extractFuncDef(node);
        if (!funcInfo) return;
        this.functions.set(funcInfo.name, funcInfo);
    }

    private analyzeMemberDeclList(node: ASTNode, classInfo: ClassInfo)
    {
        if (!node.children) return;

        for (const child of node.children)
        {
            if (child.type === ASTNodeType.Visibility && child.children)
            {
                for (const member of child.children)
                {
                    if (member.type === ASTNodeType.VarDecl)
                    {
                        const memberInfo = this.extractVarDecl(member);
                        if (memberInfo)
                        {
                            classInfo.members.set(memberInfo.name, memberInfo);
                            this.addSymbol(memberInfo);
                        }
                    }
                    else if (member.type === ASTNodeType.FuncDef || member.type === ASTNodeType.MemberFunc)
                    {
                        const methodInfo = this.extractFuncDef(member);
                        if (methodInfo)
                        {
                            classInfo.methods.set(methodInfo.name, methodInfo);
                        }
                    }
                }
            }
        }
    }

    private analyzeVariable(node: ASTNode)
    {
        const varInfo = this.extractVarDecl(node);
        if (varInfo)
        {
            this.addSymbol(varInfo);
        }
    }

    private extractFuncDef(node: ASTNode): FunctionSignature | null
    {
        if (!node.children) return null;

        let name: string | undefined;
        let scopeName: string | undefined;
        let returnType = 'void';
        const parameters: ParameterInfo[] = [];

        for (const child of node.children)
        {
            if (child.type === ASTNodeType.Id)
            {
                if (!scopeName)
                {
                    scopeName = child.data;
                }
                else if (!name)
                {
                    name = child.data;
                }
            }
            else if (child.type === ASTNodeType.ParamList)
            {
                this.extractParameters(child, parameters);
            }
            else if (child.type === ASTNodeType.Type || child.type === ASTNodeType.IntType ||
                     child.type === ASTNodeType.FloatType || child.type === ASTNodeType.ClassType ||
                     child.type === ASTNodeType.VoidType)
            {
                returnType = this.extractType(child);
            }
        }

        if (name)
        {
            const fullName = scopeName ? `${scopeName}::${name}` : name;
            return {
                name: fullName,
                returnType,
                parameters,
                line: node.line || 0,
                column: node.column || 0
            };
        }
        else if (scopeName)
        {
            return {
                name: scopeName,
                returnType,
                parameters,
                line: node.line || 0,
                column: node.column || 0
            };
        }

        return null;
    }

    private extractParameters(paramListNode: ASTNode, parameters: ParameterInfo[])
    {
        if (!paramListNode.children) return;

        for (const paramNode of paramListNode.children)
        {
            if (paramNode.type === ASTNodeType.VarDecl)
            {
                const type = this.extractTypeFromVarDecl(paramNode);
                const paramIdNode = paramNode.children?.find(c => c.type === ASTNodeType.Id);
                const dimListNode = paramNode.children?.find(c => c.type === ASTNodeType.DimList);

                if (type && paramIdNode)
                {
                    parameters.push({
                        name: paramIdNode.data || '',
                        type: type,
                        dimensions: this.extractDimensions(dimListNode)
                    });
                }
            }
        }
    }

    private extractType(typeNode: ASTNode): string
    {
        if (typeNode.type === ASTNodeType.IntType) return 'integer';
        if (typeNode.type === ASTNodeType.FloatType) return 'float';
        if (typeNode.type === ASTNodeType.VoidType) return 'void';
        if (typeNode.type === ASTNodeType.ClassType)
        {
            const idNode = typeNode.children?.find(c => c.type === ASTNodeType.Id);
            return idNode?.data || typeNode.data || 'unknown';
        }
        return typeNode.data || 'unknown';
    }

    private extractTypeFromVarDecl(varDeclNode: ASTNode): string | null
    {
        if (!varDeclNode.children) return null;

        for (const child of varDeclNode.children)
        {
            if (child.type === ASTNodeType.Type || child.type === ASTNodeType.IntType ||
                child.type === ASTNodeType.FloatType || child.type === ASTNodeType.ClassType)
            {
                return this.extractType(child);
            }
        }

        return null;
    }

    private extractVarDecl(node: ASTNode): SymbolInfo | null
    {
        if (!node.children) return null;

        let typeStr: string | null = null;
        let idNode: ASTNode | undefined = undefined;

        for (const child of node.children)
        {
            if (child.type === ASTNodeType.Type || child.type === ASTNodeType.IntType ||
                child.type === ASTNodeType.FloatType || child.type === ASTNodeType.ClassType)
            {
                typeStr = this.extractType(child);
            }
            else if (child.type === ASTNodeType.Id && !idNode)
            {
                idNode = child;
            }
        }

        if (!typeStr || !idNode) return null;

        return {
            name: idNode.data || '',
            type: typeStr,
            kind: 'variable',
            line: node.line || 0,
            column: node.column || 0,
            length: (idNode.data || '').length,
            scope: this.currentScope?.name
        };
    }

    private extractInheritance(node: ASTNode): string[] | undefined
    {
        // TODO: Implement based on grammar
        return undefined;
    }

    private extractDimensions(dimListNode: ASTNode | undefined): number[] | undefined
    {
        if (!dimListNode || !dimListNode.children || dimListNode.children.length === 0)
        {
            return undefined;
        }

        const dims: number[] = [];
        for (const dimNode of dimListNode.children)
        {
            if (dimNode.type === ASTNodeType.Dim)
            {
                const dim = dimNode.data ? parseInt(dimNode.data, 10) : 0;
                dims.push(dim);
            }
        }
        return dims.length > 0 ? dims : undefined;
    }

    private findChildData(node: ASTNode, type: ASTNodeType): string | null
    {
        if (!node.children) return null;
        const child = node.children.find(c => c.type === type);
        return child?.data || null;
    }

    private addSymbol(symbol: SymbolInfo)
    {
        if (!this.symbols.has(symbol.name))
        {
            this.symbols.set(symbol.name, []);
        }
        this.symbols.get(symbol.name)?.push(symbol);

        if (this.currentScope)
        {
            this.currentScope.symbols.set(symbol.name, symbol);
        }
    }

    getSymbolInfo(name: string, line: number): SymbolInfo | null
    {
        const infos = this.symbols.get(name);
        this.logger?.log(`[ASTAnalyzer] getSymbolInfo: Looking up symbol '${name}' at line ${line}, found ${infos ? infos.length : 0} candidates`);
        for (const info of infos || [])
        {
            this.logger?.log(`[ASTAnalyzer] Candidate: '${info.name}' of type '${info.type}' at line ${info.line}, column ${info.column}, scope '${info.scope}'`);
        }
        if (!infos || infos.length === 0) return null;

        let bestMatch: SymbolInfo | null = null;
        for (const info of infos)
        {
            if (info.line <= line)
            {
                if (!bestMatch || info.line > bestMatch.line)
                {
                    bestMatch = info;
                }
            }
        }
        return bestMatch || infos[0];
    }

    getClassInfo(name: string): ClassInfo | undefined
    {
        return this.classes.get(name);
    }

    getFunctionSignature(name: string): FunctionSignature | undefined
    {
        return this.functions.get(name);
    }

    getAllClasses(): Map<string, ClassInfo>
    {
        return this.classes;
    }

    getAllFunctions(): Map<string, FunctionSignature>
    {
        return this.functions;
    }

    getAllSymbols(): Map<string, SymbolInfo[]>
    {
        return this.symbols;
    }
}
