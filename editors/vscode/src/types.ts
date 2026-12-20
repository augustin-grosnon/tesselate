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


export interface LSPDriverOutput
{
    tokens: Token[];
    lexingErrors: LexerError[];
    syntaxErrors?: SyntaxError[];
    ast?: unknown;
    semanticErrors?: SemanticErrorRaw[];
    scopes?: ScopeRaw[];
    symbols?: SymbolRaw[];
    classes?: ClassRaw[];
    functions?: FunctionRaw[];
    imports?: ImportRaw[];
}

export interface ImportRaw
{
    module: string;
    line: number;
    column: number;
    length: number;
    file?: string;
}

export interface ScopeRaw
{
    id: number;
    name: string;
    kind: 'global' | 'class' | 'function' | 'block';
    startLine: number;
    endLine: number;
    parentId: number;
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
    visibility?: 'public' | 'private';
    file?: string;
}

export interface FunctionSignature
{
    name: string;
    returnType: string;
    parameters: ParameterInfo[];
    line: number;
    column: number;
    referenceCount?: number;
    visibility?: 'public' | 'private';
    file?: string;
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
    methodOverloads?: Map<string, FunctionSignature[]>;
    line: number;
    column: number;
    referenceCount?: number;
    file?: string;
}

export interface ScopeInfo
{
    name: string;
    type: 'global' | 'class' | 'function' | 'block';
    parent?: ScopeInfo;
    symbols: Map<string, SymbolInfo>;
}

export interface SemanticErrorRaw
{
    kind: string;
    severity: string;
    message: string;
    line: number;
    column: number;
    length: number;
}

export interface ParameterRaw
{
    name: string;
    type: string;
    line?: number;
    column?: number;
    dimensions?: number[];
}

export interface ReferenceRaw
{
    line: number;
    column: number;
    length: number;
    kind: 'read' | 'write' | 'call' | 'declaration';
}

export interface ClassMemberRaw
{
    name: string;
    type: string;
    visibility: string;
    line: number;
    column: number;
    length: number;
    isArray: boolean;
    dimensions: number[];
}

export interface ClassMethodRaw
{
    name: string;
    returnType: string;
    visibility: string;
    line: number;
    column: number;
    referenceCount: number;
    params: ParameterRaw[];
}

export interface ClassRaw
{
    name: string;
    line: number;
    column: number;
    referenceCount: number;
    inherits: string[];
    members: ClassMemberRaw[];
    methods: ClassMethodRaw[];
    file?: string;
}

export interface FunctionRaw
{
    name: string;
    returnType: string;
    line: number;
    column: number;
    visibility: string;
    referenceCount: number;
    params: ParameterRaw[];
    file?: string;
}

export interface SymbolRaw
{
    name: string;
    type: string;
    kind: string;
    visibility: string;
    line: number;
    column: number;
    length: number;
    scope: string;
    scopeId?: number;
    scopeKind?: 'global' | 'class' | 'function' | 'block';
    scopeStartLine?: number;
    scopeEndLine?: number;
    isArray?: boolean;
    dimensions?: number[];
    returnType?: string;
    params?: ParameterRaw[];
    classOwner?: string;
    references?: ReferenceRaw[];
    file?: string;
}
