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
    Class = 'Class',
    FuncDefList = 'FuncDefList',
    FuncDef = 'FuncDef',
    ParamList = 'ParamList',
    StatBlock = 'StatBlock',
    VarDecl = 'VarDecl',
    Type = 'Type',
    Id = 'Id',
    DimList = 'DimList',
    Dim = 'Dim',
    AssignStat = 'AssignStat',
    IfStat = 'IfStat',
    WhileStat = 'WhileStat',
    ReadStat = 'ReadStat',
    WriteStat = 'WriteStat',
    ReturnStat = 'ReturnStat',
    FuncCall = 'FuncCall',
    AddOp = 'AddOp',
    MultOp = 'MultOp',
    RelOp = 'RelOp',
    NotOp = 'NotOp',
    IntLit = 'IntLit',
    FloatLit = 'FloatLit',
    IndexList = 'IndexList',
    DotOp = 'DotOp',
    MemberDeclList = 'MemberDeclList',
    LocalVars = 'LocalVars',
    InheritList = 'InheritList',
    Visibility = 'Visibility',
    ArrayAccess = 'ArrayAccess',
    MemberFunc = 'MemberFunc',
    IntType = 'IntType',
    FloatType = 'FloatType',
    VoidType = 'VoidType',
    ClassType = 'ClassType',
    ArrayType = 'ArrayType',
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
