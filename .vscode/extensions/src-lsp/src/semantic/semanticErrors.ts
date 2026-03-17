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

    addErrorWithRelated(
        kind: SemanticErrorKind,
        message: string,
        line: number,
        column: number,
        length: number,
        relatedInfo: SemanticRelatedInfo[],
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
            relatedInfo
        });
    }

    undeclaredVariable(name: string, line: number, column: number): void
    {
        this.addError(
            SemanticErrorKind.UndeclaredVariable,
            `Undeclared variable '${name}'`,
            line,
            column,
            name.length
        );
    }

    undeclaredFunction(name: string, line: number, column: number): void
    {
        this.addError(
            SemanticErrorKind.UndeclaredFunction,
            `Undeclared function '${name}'`,
            line,
            column,
            name.length
        );
    }

    undeclaredClass(name: string, line: number, column: number): void
    {
        this.addError(
            SemanticErrorKind.UndeclaredClass,
            `Undeclared class '${name}'`,
            line,
            column,
            name.length
        );
    }

    duplicateDeclaration(name: string, line: number, column: number, originalLine: number): void
    {
        this.addErrorWithRelated(
            SemanticErrorKind.DuplicateDeclaration,
            `Duplicate declaration of '${name}'`,
            line,
            column,
            name.length,
            [{
                message: `'${name}' was first declared here`,
                line: originalLine,
                column: 0,
                length: name.length
            }]
        );
    }

    typeMismatch(expected: string, actual: string, line: number, column: number, length: number): void
    {
        this.addError(
            SemanticErrorKind.TypeMismatch,
            `Type mismatch: expected '${expected}', got '${actual}'`,
            line,
            column,
            length
        );
    }

    invalidOperandType(operator: string, type: string, line: number, column: number): void
    {
        this.addError(
            SemanticErrorKind.InvalidOperandType,
            `Invalid operand type '${type}' for operator '${operator}'`,
            line,
            column,
            operator.length
        );
    }

    argumentCountMismatch(expected: number, actual: number, line: number, column: number, length: number): void
    {
        this.addError(
            SemanticErrorKind.ArgumentCountMismatch,
            `Expected ${expected} argument(s), got ${actual}`,
            line,
            column,
            length
        );
    }

    argumentTypeMismatch(paramName: string, expected: string, actual: string, line: number, column: number, length: number): void
    {
        this.addError(
            SemanticErrorKind.ArgumentTypeMismatch,
            `Argument '${paramName}': expected type '${expected}', got '${actual}'`,
            line,
            column,
            length
        );
    }

    undefinedMember(member: string, className: string, line: number, column: number): void
    {
        this.addError(
            SemanticErrorKind.UndefinedMember,
            `Class '${className}' has no member '${member}'`,
            line,
            column,
            member.length
        );
    }

    privateMemberAccess(member: string, className: string, line: number, column: number): void
    {
        this.addError(
            SemanticErrorKind.PrivateMemberAccess,
            `'${member}' is private in class '${className}'`,
            line,
            column,
            member.length
        );
    }

    orphanMethodDefinition(method: string, className: string, line: number, column: number): void
    {
        this.addError(
            SemanticErrorKind.OrphanMethodDefinition,
            `'${method}' is not declared in class '${className}'`,
            line,
            column,
            method.length
        );
    }

    signatureMismatch(method: string, className: string, reason: string, line: number, column: number): void
    {
        this.addError(
            SemanticErrorKind.SignatureMismatch,
            `Definition of '${className}::${method}' does not match its declaration: ${reason}`,
            line,
            column,
            method.length
        );
    }

    invalidArrayAccess(line: number, column: number, length: number): void
    {
        this.addError(
            SemanticErrorKind.InvalidArrayAccess,
            `Invalid array access`,
            line,
            column,
            length
        );
    }

    arrayDimensionMismatch(expected: number, actual: number, line: number, column: number, length: number): void
    {
        this.addError(
            SemanticErrorKind.ArrayDimensionMismatch,
            `Array dimension mismatch: expected ${expected}, got ${actual}`,
            line,
            column,
            length
        );
    }

    nonArrayIndexed(type: string, line: number, column: number, length: number): void
    {
        this.addError(
            SemanticErrorKind.NonArrayIndexed,
            `Cannot index non-array type '${type}'`,
            line,
            column,
            length
        );
    }

    circularInheritance(className: string, line: number, column: number): void
    {
        this.addError(
            SemanticErrorKind.CircularInheritance,
            `Circular inheritance detected in class '${className}'`,
            line,
            column,
            className.length
        );
    }

    missingReturnStatement(funcName: string, line: number, column: number): void
    {
        this.addError(
            SemanticErrorKind.MissingReturnStatement,
            `Function '${funcName}' is missing a return statement`,
            line,
            column,
            funcName.length,
            SemanticErrorSeverity.Warning
        );
    }

    unreachableCode(line: number, column: number, length: number): void
    {
        this.addError(
            SemanticErrorKind.UnreachableCode,
            `Unreachable code detected`,
            line,
            column,
            length,
            SemanticErrorSeverity.Warning
        );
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

    getErrorCount(): number
    {
        return this.errors.filter(e => e.severity === SemanticErrorSeverity.Error).length;
    }

    getWarningCount(): number
    {
        return this.errors.filter(e => e.severity === SemanticErrorSeverity.Warning).length;
    }
}
