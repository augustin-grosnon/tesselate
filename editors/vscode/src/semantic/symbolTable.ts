import { SymbolInfo, ClassInfo, FunctionSignature, ParameterInfo } from '../types';
import { Logger } from '../utils';

export interface Scope
{
    name: string;
    type: 'global' | 'class' | 'function' | 'block';
    parent: Scope | null;
    symbols: Map<string, Symbol>;
    children: Scope[];
    startLine?: number;
    endLine?: number;
}

export interface Symbol
{
    name: string;
    type: string;
    kind: 'variable' | 'parameter' | 'function' | 'class' | 'method' | 'property';
    line: number;
    column: number;
    length: number;
    scope: Scope;
    isArray: boolean;
    dimensions?: number[];
    returnType?: string;
    parameters?: ParameterInfo[];
    classParent?: string;
    visibility?: 'public' | 'private';
    isInherited?: boolean;
    references: Reference[];
    file?: string;
}

export interface Reference
{
    line: number;
    column: number;
    length: number;
    kind: 'read' | 'write' | 'call' | 'declaration';
}

export class SymbolTable
{
    private globalScope: Scope;
    private currentScope: Scope;
    private allScopes: Scope[];
    private symbolsByName: Map<string, Symbol[]>;
    private classes: Map<string, ClassInfo>;
    private functions: Map<string, FunctionSignature>;
    private functionsByName: Map<string, FunctionSignature[]>;
    private logger?: Logger;

    constructor(logger?: Logger)
    {
        this.globalScope =
        {
            name: 'global',
            type: 'global',
            parent: null,
            symbols: new Map(),
            children: []
        };
        this.currentScope = this.globalScope;
        this.allScopes = [this.globalScope];
        this.symbolsByName = new Map();
        this.classes = new Map();
        this.functions = new Map();
        this.functionsByName = new Map();
        this.logger = logger;
    }

    enterScope(name: string, type: Scope['type'], startLine?: number): Scope
    {
        const newScope: Scope =
        {
            name,
            type,
            parent: this.currentScope,
            symbols: new Map(),
            children: [],
            startLine,
            endLine: undefined
        };

        this.currentScope.children.push(newScope);
        this.currentScope = newScope;
        this.allScopes.push(newScope);

        return newScope;
    }

    exitScope(endLine?: number): Scope | null
    {
        if (this.currentScope.endLine === undefined)
        {
            this.currentScope.endLine = endLine;
        }

        const parent = this.currentScope.parent;
        if (parent)
        {
            this.currentScope = parent;
        }
        return parent;
    }

    addSymbol(symbol: Symbol, scope?: Scope): boolean
    {
        const targetScope = scope ?? this.currentScope;

        if (targetScope.symbols.has(symbol.name))
        {
            this.logger?.log(`[SymbolTable] Symbol '${symbol.name}' already exists in scope '${targetScope.name}'`);
            return false;
        }

        symbol.scope = targetScope;
        targetScope.symbols.set(symbol.name, symbol);

        if (!this.symbolsByName.has(symbol.name))
        {
            this.symbolsByName.set(symbol.name, []);
            this.logger?.log(`[SymbolTable] Adding new symbol '${symbol.name}' to symbol table`);
        }
        this.symbolsByName.get(symbol.name)?.push(symbol);
        this.logger?.log(`[SymbolTable] Added symbol '${symbol.name}' of type '${symbol.type}' to scope '${targetScope.name}'`);

        return true;
    }

    addReference(symbolName: string, line: number, column: number, length: number, kind: Reference['kind']): boolean
    {
        const symbol = this.lookupSymbol(symbolName, line);
        if (symbol)
        {
            symbol.references.push({ line, column, length, kind });
            this.logger?.log(`[SymbolTable] Added reference to symbol '${symbolName}' in scope '${symbol.scope.name}'`);
            return true;
        }
        return false;
    }

    lookupSymbol(name: string, line?: number): Symbol | null
    {
        const searchFromScope = (startScope: Scope | null): Symbol | null =>
        {
            let scope = startScope;
            while (scope)
            {
                const symbol = scope.symbols.get(name);
                if (symbol)
                {
                    return symbol;
                }
                scope = scope.parent;
            }
            return null;
        };

        const lineBasedScope = line !== undefined ? this.getScopeAtLine(line) : this.currentScope;
        const lineBasedResult = searchFromScope(lineBasedScope);
        if (lineBasedResult)
        {
            return lineBasedResult;
        }

        return null;
    }

    lookupSymbolInScope(name: string, scope: Scope): Symbol | null
    {
        return scope.symbols.get(name) || null;
    }

    getAllSymbolsWithName(name: string): Symbol[]
    {
        return this.symbolsByName.get(name) || [];
    }

    getScopeAtLine(line: number): Scope
    {
        let bestScope = this.globalScope;

        for (const scope of this.allScopes)
        {
            if (scope.startLine !== undefined && scope.startLine <= line)
            {
                if (scope.endLine === undefined || scope.endLine >= line)
                {
                    if (scope.startLine > (bestScope.startLine !== undefined ? bestScope.startLine : -1))
                    {
                        bestScope = scope;
                    }
                }
            }
        }

        return bestScope;
    }

    addClass(name: string, info: ClassInfo): void
    {
        this.logger?.log(`[SymbolTable] Adding class '${name}' to symbol table`);
        this.classes.set(name, info);
    }

    getClass(name: string): ClassInfo | undefined
    {
        return this.classes.get(name);
    }

    getAllClasses(): Map<string, ClassInfo>
    {
        return this.classes;
    }

    addFunction(name: string, signature: FunctionSignature): void
    {
        this.logger?.log(`[SymbolTable] Adding function '${name}' to symbol table`);
        const key = this.buildFunctionKey(signature);
        this.functions.set(key, signature);

        if (!this.functionsByName.has(name))
        {
            this.functionsByName.set(name, []);
        }
        this.functionsByName.get(name)?.push(signature);
    }

    getFunction(name: string): FunctionSignature | undefined
    {
        const exact = this.functions.get(name);
        if (exact)
        {
            return exact;
        }

        return this.functionsByName.get(name)?.[0];
    }

    getFunctionsByName(name: string): FunctionSignature[]
    {
        return this.functionsByName.get(name) ?? [];
    }

    getAllFunctions(): Map<string, FunctionSignature>
    {
        return this.functions;
    }

    getSymbolsInScope(scope: Scope): Map<string, Symbol>
    {
        return scope.symbols;
    }

    getAllSymbols(): Symbol[]
    {
        const symbols: Symbol[] = [];
        for (const symbolList of this.symbolsByName.values())
        {
            symbols.push(...symbolList);
        }
        return symbols;
    }

    getGlobalScope(): Scope
    {
        return this.globalScope;
    }

    getCurrentScope(): Scope
    {
        return this.currentScope;
    }

    setCurrentScope(scope: Scope): void
    {
        this.currentScope = scope;
    }

    getAllScopes(): Scope[]
    {
        return this.allScopes;
    }

    reset(): void
    {
        this.globalScope =
        {
            name: 'global',
            type: 'global',
            parent: null,
            symbols: new Map(),
            children: []
        };
        this.currentScope = this.globalScope;
        this.allScopes = [this.globalScope];
        this.symbolsByName.clear();
        this.classes.clear();
        this.functions.clear();
        this.functionsByName.clear();
    }

    private buildFunctionKey(signature: FunctionSignature): string
    {
        const params = signature.parameters
            .map(param =>
            {
                const dims = param.dimensions && param.dimensions.length > 0
                    ? `[${param.dimensions.join('][')}]`
                    : '';
                return `${param.type}${dims}`;
            })
            .join(',');

        return `${signature.name}(${params}):${signature.returnType}@${signature.file ?? ''}:${signature.line}:${signature.column}`;
    }
}
