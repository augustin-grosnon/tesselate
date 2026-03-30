export enum SemanticErrorKind
{
    UndeclaredVariable = 'UndeclaredVariable',
    UndeclaredFunction = 'UndeclaredFunction',
    UndeclaredClass = 'UndeclaredClass',
    DuplicateDeclaration = 'DuplicateDeclaration',

    TypeMismatch = 'TypeMismatch',
    InvalidOperandType = 'InvalidOperandType',
    InvalidReturnType = 'InvalidReturnType',
    InvalidAssignment = 'InvalidAssignment',

    InvalidArrayAccess = 'InvalidArrayAccess',
    ArrayDimensionMismatch = 'ArrayDimensionMismatch',
    NonArrayIndexed = 'NonArrayIndexed',

    ArgumentCountMismatch = 'ArgumentCountMismatch',
    ArgumentTypeMismatch = 'ArgumentTypeMismatch',
    InvalidFunctionCall = 'InvalidFunctionCall',
    InvalidMethodCall = 'InvalidMethodCall',

    UndefinedMember = 'UndefinedMember',
    InvalidMemberAccess = 'InvalidMemberAccess',
    PrivateMemberAccess = 'PrivateMemberAccess',
    OrphanMethodDefinition = 'OrphanMethodDefinition',
    UndefinedMethodDeclaration = 'UndefinedMethodDeclaration',
    SignatureMismatch = 'SignatureMismatch',
    CircularInheritance = 'CircularInheritance',
    ShadowedInheritedMember = 'ShadowedInheritedMember',
    ClassVariableShadowsMethod = 'ClassVariableShadowsMethod',
    LocalVariableShadowsFunction = 'LocalVariableShadowsFunction',
    OverloadedFunction = 'OverloadedFunction',
    OverriddenInheritedMethod = 'OverriddenInheritedMethod',
    InvalidArrayIndexType = 'InvalidArrayIndexType',
    ArrayIndexOutOfBounds = 'ArrayIndexOutOfBounds',

    UnreachableCode = 'UnreachableCode',
    MissingReturnStatement = 'MissingReturnStatement',

    InvalidOperation = 'InvalidOperation',
    ConstantModification = 'ConstantModification'
}

export enum SemanticErrorSeverity
{
    Error = 'error',
    Warning = 'warning',
    Info = 'info',
    Hint = 'hint'
}

export interface SemanticError
{
    kind: SemanticErrorKind;
    severity: SemanticErrorSeverity;
    message: string;
    line: number;
    column: number;
    length: number;
    relatedInfo?: SemanticRelatedInfo[];
}

export interface SemanticRelatedInfo
{
    message: string;
    line: number;
    column: number;
    length: number;
}

export class SemanticErrorBuilder
{
    private errors: SemanticError[] = [];

    addError(
        kind: SemanticErrorKind,
        message: string,
        line: number,
        column: number,
        length: number,
        severity: SemanticErrorSeverity = SemanticErrorSeverity.Error
    ): void
    {
        this.errors.push({
            kind,
            severity,
            message,
            line,
            column,
            length,
            relatedInfo: []
        });
    }

    getErrors(): SemanticError[]
    {
        return this.errors;
    }

    clear(): void
    {
        this.errors = [];
    }

    hasErrors(): boolean
    {
        return this.errors.some(e => e.severity === SemanticErrorSeverity.Error);
    }
}
