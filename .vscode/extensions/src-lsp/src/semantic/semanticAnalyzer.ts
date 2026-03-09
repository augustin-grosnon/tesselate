import { ClassInfo, FunctionSignature, ParameterInfo, LSPDriverOutput, ClassRaw, FunctionRaw, SymbolRaw } from '../types';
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

        this.buildScopeTree(output.symbols ?? []);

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
                    line: 0,
                    column: 0,
                    length: m.name.length,
                    visibility: m.visibility as 'public' | 'private'
                }
            ])),
            methods: new Map(cls.methods.map(m =>
            [
                m.name,
                {
                    name: m.name,
                    returnType: m.returnType,
                    parameters: m.params.map((p): ParameterInfo => ({ name: p.name, type: p.type })),
                    line: 0,
                    column: 0,
                    referenceCount: 0,
                    visibility: m.visibility as 'public' | 'private'
                }
            ])),
            line: cls.line,
            column: cls.column,
            referenceCount: 0
        };

        this.symbolTable.addClass(cls.name, classInfo);
    }

    private registerFunction(func: FunctionRaw): void
    {
        const sig: FunctionSignature =
        {
            name: func.name,
            returnType: func.returnType,
            parameters: func.params.map((p): ParameterInfo => ({ name: p.name, type: p.type })),
            line: func.line,
            column: func.column,
            referenceCount: 0
        };

        this.symbolTable.addFunction(func.name, sig);
    }

    private buildScopeTree(rawSymbols: SymbolRaw[]): void
    {
        const scopeNames = new Set(rawSymbols.map(s => s.scope));
        const scopeLineMap = new Map<string, { min: number; max: number }>();

        for (const sym of rawSymbols)
        {
            const existing = scopeLineMap.get(sym.scope);
            if (!existing)
            {
                scopeLineMap.set(sym.scope, { min: sym.line, max: sym.line });
            }
            else
            {
                existing.min = Math.min(existing.min, sym.line);
                existing.max = Math.max(existing.max, sym.line);
            }
        }

        const scopeObjects = new Map<string, Scope>();

        this.symbolTable.enterScope('global', 'global', 0);
        scopeObjects.set('global', this.symbolTable.getCurrentScope());

        for (const scopeName of scopeNames)
        {
            if (scopeName === 'global') { continue; }

            const lines = scopeLineMap.get(scopeName) ?? { min: 0, max: 0 };
            const scopeType = this.inferScopeType(scopeName);
            this.symbolTable.enterScope(scopeName, scopeType, lines.min);
            const scope = this.symbolTable.getCurrentScope();
            scope.endLine = lines.max;
            scopeObjects.set(scopeName, scope);
        }

        for (const sym of rawSymbols)
        {
            const targetScope = scopeObjects.get(sym.scope);
            if (!targetScope) { continue; }

            const symbol: Symbol =
            {
                name: sym.name,
                type: sym.type,
                kind: sym.kind as Symbol['kind'],
                line: sym.line,
                column: sym.column,
                length: sym.name.length,
                scope: targetScope,
                isArray: sym.type.includes('['),
                dimensions: [],
                visibility: sym.visibility as 'public' | 'private',
                references: []
            };

            targetScope.symbols.set(sym.name, symbol);
            this.logger?.log(`[SemanticAnalyzer] Registered '${sym.name}' in scope '${sym.scope}'`);
        }
    }

    private inferScopeType(scopeName: string): Scope['type']
    {
        if (scopeName.includes('::'))        { return 'function'; }
        if (this.symbolTable.getClass(scopeName)) { return 'class'; }
        if (this.symbolTable.getFunction(scopeName)) { return 'function'; }
        return 'block';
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
