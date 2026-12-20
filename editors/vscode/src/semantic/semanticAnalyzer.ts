import { ClassInfo, FunctionSignature, ParameterInfo, LSPDriverOutput, ClassRaw, FunctionRaw, ScopeRaw, SymbolRaw, ParameterRaw, SymbolInfo, ImportRaw } from '../types';
import { SymbolTable, Symbol, Scope } from './symbolTable';
import { SemanticErrorBuilder, SemanticError, SemanticErrorKind, SemanticErrorSeverity } from './semanticErrors';
import { Logger } from '../utils';

export class SemanticAnalyzer
{
    private symbolTable: SymbolTable;
    private errorBuilder: SemanticErrorBuilder;
    private logger?: Logger;

    constructor(private lspOutput: LSPDriverOutput, logger?: Logger)
    {
        this.symbolTable = new SymbolTable(logger);
        this.errorBuilder = new SemanticErrorBuilder();
        this.logger = logger;

        this.buildFromCppOutput(lspOutput);
        this.logger?.log(`[SemanticAnalyzer] Built from C++ output: ${this.errorBuilder.getErrors().length} errors`);
    }

    private buildFromCppOutput(output: LSPDriverOutput): void
    {
        for (const cls of output.classes ?? [])
        {
            this.registerClass(cls);
        }

        for (const func of output.functions ?? [])
        {
            this.registerFunction(func);
        }

        this.buildScopeTreeFromRaw(output.scopes ?? [], output.symbols ?? []);

        for (const err of output.semanticErrors ?? [])
        {
            const kind = (err.kind in SemanticErrorKind)
                ? SemanticErrorKind[err.kind as keyof typeof SemanticErrorKind]
                : SemanticErrorKind.InvalidOperation;

            const severity: SemanticErrorSeverity =
                err.severity === 'warning' ? SemanticErrorSeverity.Warning :
                err.severity === 'info'    ? SemanticErrorSeverity.Info :
                err.severity === 'hint'    ? SemanticErrorSeverity.Hint :
                SemanticErrorSeverity.Error;

            this.errorBuilder.addError(kind, err.message, err.line, err.column, err.length, severity);
        }
    }

    private registerClass(cls: ClassRaw): void
    {
        const methodOverloads = new Map<string, FunctionSignature[]>();
        for (const rawMethod of cls.methods)
        {
            const methodSig: FunctionSignature =
            {
                name: rawMethod.name,
                returnType: rawMethod.returnType,
                parameters: rawMethod.params.map((p): ParameterInfo => this.toParameterInfo(p)),
                line: rawMethod.line,
                column: rawMethod.column,
                referenceCount: rawMethod.referenceCount,
                visibility: rawMethod.visibility as 'public' | 'private',
                file: cls.file
            };

            if (!methodOverloads.has(rawMethod.name))
            {
                methodOverloads.set(rawMethod.name, []);
            }
            methodOverloads.get(rawMethod.name)?.push(methodSig);
        }

        const canonicalMethods = new Map<string, FunctionSignature>();
        for (const [methodName, overloads] of methodOverloads)
        {
            if (overloads.length > 0)
            {
                canonicalMethods.set(methodName, overloads[0]);
            }
        }

        const classInfo: ClassInfo =
        {
            name: cls.name,
            inherits: cls.inherits,
            members: new Map(cls.members.map(m =>
            [
                m.name,
                {
                    name: m.name,
                    type: m.type,
                    kind: 'property' as const,
                    line: m.line,
                    column: m.column,
                    length: m.length,
                    isArray: m.isArray,
                    dimensions: m.dimensions,
                    visibility: m.visibility as 'public' | 'private',
                    file: cls.file
                }
            ])),
            methods: canonicalMethods,
            methodOverloads,
            line: cls.line,
            column: cls.column,
            referenceCount: cls.referenceCount,
            file: cls.file
        };

        this.symbolTable.addClass(cls.name, classInfo);
    }

    private registerFunction(func: FunctionRaw): void
    {
        const sig: FunctionSignature =
        {
            name: func.name,
            returnType: func.returnType,
            parameters: func.params.map((p): ParameterInfo => this.toParameterInfo(p)),
            line: func.line,
            column: func.column,
            referenceCount: func.referenceCount,
            visibility: func.visibility as 'public' | 'private',
            file: func.file
        };

        this.symbolTable.addFunction(func.name, sig);
    }

    private toParameterInfo(param: ParameterRaw): ParameterInfo
    {
        return {
            name: param.name,
            type: param.type,
            dimensions: param.dimensions,
            line: param.line,
            column: param.column
        };
    }

    private mapScopeType(kind: string | undefined): Scope['type']
    {
        if (kind === 'global' || kind === 'class' || kind === 'function' || kind === 'block')
        {
            return kind;
        }
        return 'block';
    }

    private buildScopeTreeFromRaw(rawScopes: ScopeRaw[], rawSymbols: SymbolRaw[]): void
    {
        const globalScope = this.symbolTable.getGlobalScope();
        globalScope.startLine = 0;
        globalScope.endLine = 0;

        const scopeById = new Map<number, Scope>([[0, globalScope]]);
        const childrenByParent = new Map<number, ScopeRaw[]>();

        for (const rawScope of rawScopes)
        {
            if (rawScope.id === 0)
            {
                globalScope.name = rawScope.name;
                globalScope.type = this.mapScopeType(rawScope.kind);
                globalScope.startLine = rawScope.startLine;
                globalScope.endLine = rawScope.endLine;
                continue;
            }

            if (!childrenByParent.has(rawScope.parentId))
            {
                childrenByParent.set(rawScope.parentId, []);
            }
            childrenByParent.get(rawScope.parentId)?.push(rawScope);
        }

        const buildChildren = (parentId: number): void =>
        {
            const children = childrenByParent.get(parentId) ?? [];
            children.sort((a, b) => a.startLine - b.startLine || a.id - b.id);

            const parentScope = scopeById.get(parentId) ?? globalScope;
            this.symbolTable.setCurrentScope(parentScope);

            for (const rawScope of children)
            {
                const scope = this.symbolTable.enterScope(
                    rawScope.name,
                    this.mapScopeType(rawScope.kind),
                    rawScope.startLine
                );

                scope.endLine = rawScope.endLine;
                scopeById.set(rawScope.id, scope);
                buildChildren(rawScope.id);

                this.symbolTable.setCurrentScope(scope);
                this.symbolTable.exitScope(rawScope.endLine);
            }
        };

        buildChildren(0);

        for (const sym of rawSymbols)
        {
            const targetScope = (sym.scopeId !== undefined)
                ? scopeById.get(sym.scopeId)
                : undefined;

            const scope = targetScope ?? scopeById.get(0)!;

            const symbol: Symbol =
            {
                name: sym.name,
                type: sym.type,
                kind: sym.kind as Symbol['kind'],
                line: sym.line,
                column: sym.column,
                length: sym.length,
                scope,
                isArray: sym.isArray ?? false,
                dimensions: sym.dimensions,
                returnType: sym.returnType,
                parameters: sym.params?.map((p): ParameterInfo => this.toParameterInfo(p)),
                classParent: sym.classOwner,
                visibility: sym.visibility as 'public' | 'private',
                references: (sym.references ?? []).map(ref => ({
                    line: ref.line,
                    column: ref.column,
                    length: ref.length,
                    kind: ref.kind
                })),
                file: sym.file
            };

            this.symbolTable.addSymbol(symbol, scope);
            this.logger?.log(`[SemanticAnalyzer] Registered '${sym.name}' in scope '${scope.name}'`);
        }
    }

    getImports(): ImportRaw[]
    {
        return this.lspOutput.imports ?? [];
    }

    getSymbolTable(): SymbolTable
    {
        return this.symbolTable;
    }

    getErrors(): SemanticError[]
    {
        return this.errorBuilder.getErrors();
    }

    hasErrors(): boolean
    {
        return this.errorBuilder.hasErrors();
    }

    getSymbol(name: string, line?: number): Symbol | null
    {
        return this.symbolTable.lookupSymbol(name, line);
    }

    getClass(name: string): ClassInfo | undefined
    {
        return this.symbolTable.getClass(name);
    }

    getFunction(name: string): FunctionSignature | undefined
    {
        return this.symbolTable.getFunction(name);
    }

    getFunctions(name: string): FunctionSignature[]
    {
        return this.symbolTable.getFunctionsByName(name);
    }

    getClassMethods(className: string, methodName: string, visited = new Set<string>()): FunctionSignature[]
    {
        const classInfo = this.symbolTable.getClass(className);
        if (!classInfo || visited.has(className))
        {
            return [];
        }
        visited.add(className);

        const overloads = classInfo.methodOverloads?.get(methodName);
        if (overloads && overloads.length > 0)
        {
            return overloads;
        }

        const method = classInfo.methods.get(methodName);
        if (method)
        {
            return [method];
        }

        for (const parent of classInfo.inherits ?? [])
        {
            const inherited = this.getClassMethods(parent, methodName, visited);
            if (inherited.length > 0)
            {
                return inherited;
            }
        }
        return [];
    }

    getClassMember(className: string, memberName: string, visited = new Set<string>()): SymbolInfo | undefined
    {
        const classInfo = this.symbolTable.getClass(className);
        if (!classInfo || visited.has(className))
        {
            return undefined;
        }
        visited.add(className);

        const member = classInfo.members.get(memberName);
        if (member)
        {
            return member;
        }

        for (const parent of classInfo.inherits ?? [])
        {
            const inherited = this.getClassMember(parent, memberName, visited);
            if (inherited)
            {
                return inherited;
            }
        }
        return undefined;
    }

    getAllSymbols(): Symbol[]
    {
        return this.symbolTable.getAllSymbols();
    }

    getAllClasses(): Map<string, ClassInfo>
    {
        return this.symbolTable.getAllClasses();
    }

    getAllFunctions(): Map<string, FunctionSignature>
    {
        return this.symbolTable.getAllFunctions();
    }

    getScopeAtLine(line: number): Scope
    {
        return this.symbolTable.getScopeAtLine(line);
    }
}
