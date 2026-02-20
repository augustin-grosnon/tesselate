import { SymbolInfo, ClassInfo, FunctionSignature, ParameterInfo } from '../types';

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

    constructor()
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

    addSymbol(symbol: Symbol): boolean
    {
        if (this.currentScope.symbols.has(symbol.name))
        {
            return false;
        }

        symbol.scope = this.currentScope;
        this.currentScope.symbols.set(symbol.name, symbol);

        if (!this.symbolsByName.has(symbol.name))
        {
            this.symbolsByName.set(symbol.name, []);
        }
        this.symbolsByName.get(symbol.name)!.push(symbol);

        return true;
    }

    addReference(symbolName: string, line: number, column: number, length: number, kind: Reference['kind']): boolean
    {
        const symbol = this.lookupSymbol(symbolName, line);
        if (symbol)
        {
            symbol.references.push({ line, column, length, kind });
            return true;
        }
        return false;
    }

    lookupSymbol(name: string, line?: number): Symbol | null
    {
        let searchScope: Scope | null = line !== undefined ? this.getScopeAtLine(line) : this.currentScope;

        while (searchScope)
        {
            const symbol = searchScope.symbols.get(name);
            if (symbol)
            {
                return symbol;
            }
            searchScope = searchScope.parent;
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
                    if (scope.startLine > (bestScope.startLine || 0))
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
        this.functions.set(name, signature);
    }

    getFunction(name: string): FunctionSignature | undefined
    {
        return this.functions.get(name);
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
    }
}
