export interface Token
{
    type: string;
    lexeme: string;
    line: number;
    column: number;
    length: number;
}

export interface LexerError
{
    message: string;
    line: number;
    column: number;
    length: number;
}

export interface SyntaxError
{
    message: string;
    line?: number;
    column?: number;
    length?: number;
}

export interface ASTNode
{
    type: string;
    data?: string;
    children?: ASTNode[];
    line?: number;
    column?: number;
    length?: number;
    scope?: string;
}

export interface LSPDriverOutput
{
    tokens: Token[];
    lexingErrors: LexerError[];
    syntaxErrors?: SyntaxError[];
    ast?: ASTNode | null;
}

export interface SymbolInfo
{
    name: string;
    type: string;
    kind: 'variable' | 'parameter' | 'function' | 'class' | 'method' | 'property';
    line: number;
    column: number;
    length: number;
    scope?: string;
    parent?: string;
}

export interface FunctionSignature
{
    name: string;
    returnType: string;
    parameters: ParameterInfo[];
    line: number;
    column: number;
    referenceCount?: number;
}

export interface ParameterInfo
{
    name: string;
    type: string;
    dimensions?: number[];
    line?: number;
    column?: number;
}

export interface ClassInfo
{
    name: string;
    inherits?: string[];
    members: Map<string, SymbolInfo>;
    methods: Map<string, FunctionSignature>;
    line: number;
    column: number;
    referenceCount?: number;
}

export interface ScopeInfo
{
    name: string;
    type: 'global' | 'class' | 'function' | 'block';
    parent?: ScopeInfo;
    symbols: Map<string, SymbolInfo>;
}
