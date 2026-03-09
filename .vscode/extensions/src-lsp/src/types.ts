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

export enum ASTNodeType
{
    Prog = 'Prog',
    ClassList = 'ClassList',
    ClassDecl = 'ClassDecl',
    FuncDefList = 'FuncDefList',
    FuncDef = 'FuncDef',
    FuncDecl = 'FuncDecl',
    ScopeSpec = 'ScopeSpec',
    FParamList = 'FParamList',
    FParam = 'FParam',
    AParams = 'AParams',
    StatBlock = 'StatBlock',
    VarDecl = 'VarDecl',
    Type = 'Type',
    Id = 'Id',
    DimList = 'DimList',
    Dim = 'Dim',
    AssignStat = 'AssignStat',
    IfStat = 'IfStat',
    WhileStat = 'WhileStat',
    GetStat = 'GetStat',
    PutStat = 'PutStat',
    ReturnStat = 'ReturnStat',
    FCall = 'FCall',
    AddOp = 'AddOp',
    MultOp = 'MultOp',
    RelExpr = 'RelExpr',
    RelOp = 'RelOp',
    Not = 'Not',
    Sign = 'Sign',
    IntLit = 'IntLit',
    FloatLit = 'FloatLit',
    IndexList = 'IndexList',
    Dot = 'Dot',
    MembList = 'MembList',
    MembDecl = 'MembDecl',
    InherList = 'InherList',
    DataMember = 'DataMember',
    Unknown = 'Unknown',
}

export interface ASTNode
{
    type: ASTNodeType;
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
    semanticErrors?: SemanticErrorRaw[];
    symbols?: SymbolRaw[];
    classes?: ClassRaw[];
    functions?: FunctionRaw[];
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
}

export interface ClassMemberRaw
{
    name: string;
    type: string;
    visibility: string;
}

export interface ClassMethodRaw
{
    name: string;
    returnType: string;
    visibility: string;
    params: ParameterRaw[];
}

export interface ClassRaw
{
    name: string;
    line: number;
    column: number;
    inherits: string[];
    members: ClassMemberRaw[];
    methods: ClassMethodRaw[];
}

export interface FunctionRaw
{
    name: string;
    returnType: string;
    line: number;
    column: number;
    params: ParameterRaw[];
}

export interface SymbolRaw
{
    name: string;
    type: string;
    kind: string;
    visibility: string;
    line: number;
    column: number;
    scope: string;
}
