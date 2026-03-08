import { Symbol, SymbolTable } from './symbolTable';
import { SemanticErrorBuilder, SemanticErrorKind } from './semanticErrors';
import { ASTNode, ASTNodeType } from '../types';
import { Logger } from '../utils';
import { resolvePosition } from '../astUtils';

export interface TypeInfo
{
    baseType: string;
    isArray: boolean;
    dimensions: number[];
    isFunction: boolean;
    returnType?: string;
    parameterTypes?: string[];
}

export class TypeChecker
{
    private symbolTable: SymbolTable;
    private errorBuilder: SemanticErrorBuilder;
    private builtInTypes = new Set(['integer', 'float', 'void']);
    private logger? : Logger;
    private currentClassContext: string | null = null;

    constructor(symbolTable: SymbolTable, errorBuilder: SemanticErrorBuilder, logger?: Logger)
    {
        this.symbolTable = symbolTable;
        this.errorBuilder = errorBuilder;
        this.logger = logger;
    }

    setCurrentClassContext(className: string | null): void
    {
        this.currentClassContext = className;
    }

    inferType(node: ASTNode): TypeInfo | null
    {
        switch (node.type)
        {
            case ASTNodeType.IntLit:
                return { baseType: 'integer', isArray: false, dimensions: [], isFunction: false };

            case ASTNodeType.FloatLit:
                return { baseType: 'float', isArray: false, dimensions: [], isFunction: false };

            case ASTNodeType.Id:
                return this.inferIdentifierType(node);

            case ASTNodeType.AddOp:
            case ASTNodeType.MultOp:
                return this.inferArithmeticType(node);

            case ASTNodeType.RelOp:
                return { baseType: 'integer', isArray: false, dimensions: [], isFunction: false };

            case ASTNodeType.NotOp:
                return { baseType: 'integer', isArray: false, dimensions: [], isFunction: false };

            case ASTNodeType.FuncCall:
                return this.inferFunctionCallType(node);

            case ASTNodeType.DotOp:
                return this.inferMemberAccessType(node);

            case ASTNodeType.IndexList:
                return this.inferArrayAccessType(node);

            default:
                return null;
        }
    }

    private inferIdentifierType(node: ASTNode): TypeInfo | null
    {
        if (!node.data) return null;

        this.logger?.log(`[TypeChecker] Looking up identifier '${node.data}', line: ${node.line}, col: ${node.column}`)
        const symbol = this.symbolTable.lookupSymbol(node.data, node.line);
        if (!symbol)
        {
            const pos = this.resolvePosition(node);
            this.logger?.log(`[TypeChecker] UNDECLARED: '${node.data}' not found! line=${node.line}, col=${node.column}`);
            this.logger?.log(`[TypeChecker] Adding undeclared variable error for '${node.data}' @ L${pos.line}:${pos.column}`);
            this.errorBuilder.undeclaredVariable(node.data, pos.line, pos.column);
            return null;
        }

        this.logger?.log(`[TypeChecker] Found '${node.data}' in scope: ${symbol.scope?.name}`);
        return {
            baseType: symbol.type,
            isArray: symbol.isArray,
            dimensions: symbol.dimensions || [],
            isFunction: symbol.kind === 'function' || symbol.kind === 'method',
            returnType: symbol.returnType,
            parameterTypes: symbol.parameters?.map(p => p.type)
        };
    }

    private inferArithmeticType(node: ASTNode): TypeInfo | null
    {
        if (!node.children || node.children.length < 2) return null;

        const leftType = this.inferType(node.children[0]);
        const rightType = this.inferType(node.children[1]);

        if (!leftType || !rightType) return null;

        if (!this.isNumericType(leftType.baseType) || !this.isNumericType(rightType.baseType))
        {
            const pos = this.resolvePosition(node);
            const operator = node.data || (node.type === ASTNodeType.AddOp ? '+' : '*');
            this.errorBuilder.invalidOperandType(
                operator,
                !this.isNumericType(leftType.baseType) ? leftType.baseType : rightType.baseType,
                pos.line,
                pos.column
            );
            return null;
        }

        const resultType = (leftType.baseType === 'float' || rightType.baseType === 'float')
            ? 'float'
            : 'integer';

        return {
            baseType: resultType,
            isArray: false,
            dimensions: [],
            isFunction: false
        };
    }

    private inferFunctionCallType(node: ASTNode): TypeInfo | null
    {
        if (!node.children || node.children.length === 0) return null;

        const dotOpChild = node.children.find(c => c.type === ASTNodeType.DotOp);
        if (dotOpChild)
        {
            const methodIdNode = node.children.find(c => c.type === ASTNodeType.Id);
            const receiverNode = dotOpChild.children?.[0];
            if (methodIdNode && receiverNode)
            {
                const syntheticDotOp: ASTNode = {
                    type: ASTNodeType.DotOp,
                    children: [
                        receiverNode,
                        methodIdNode,
                        { type: ASTNodeType.FuncCall, children: [], line: methodIdNode.line, column: methodIdNode.column }
                    ],
                    line: node.line,
                    column: node.column
                };
                return this.inferMemberAccessType(syntheticDotOp);
            }
        }

        const funcNameNode = node.children.find(c => c.type === ASTNodeType.Id);
        if (!funcNameNode || !funcNameNode.data) return null;
        const funcNamePos = this.resolvePosition(funcNameNode, node);

        let parameters: Array<{ name: string; type: string }> | undefined;
        let returnType: string;

        const scopeSymbol = this.symbolTable.lookupSymbol(funcNameNode.data, node.line);
        if (scopeSymbol && (scopeSymbol.kind === 'function' || scopeSymbol.kind === 'method'))
        {
            parameters = scopeSymbol.parameters;
            returnType = scopeSymbol.returnType || 'void';
        }
        else
        {
            const funcSig = this.symbolTable.getFunction(funcNameNode.data);
            if (!funcSig)
            {
                this.errorBuilder.undeclaredFunction(funcNameNode.data, funcNamePos.line, funcNamePos.column);
                return null;
            }
            parameters = funcSig.parameters;
            returnType = funcSig.returnType;
        }

        const argListNode = node.children.find(c => c.type === ASTNodeType.ParamList);
        const actualArgCount = argListNode?.children?.length || 0;
        const expectedArgCount = parameters?.length || 0;

        if (actualArgCount !== expectedArgCount)
        {
            this.errorBuilder.argumentCountMismatch(
                expectedArgCount,
                actualArgCount,
                funcNamePos.line,
                funcNamePos.column,
                funcNameNode.data.length
            );
        }
        else if (argListNode?.children && parameters)
        {
            for (let i = 0; i < actualArgCount; i++)
            {
                const argType = this.inferType(argListNode.children[i]);
                const expectedType = parameters[i].type;

                if (argType && !this.isTypeCompatible(expectedType, argType.baseType))
                {
                    const argNode = argListNode.children[i];
                    const argPos = this.resolvePosition(argNode, node);
                    this.errorBuilder.argumentTypeMismatch(
                        parameters[i].name,
                        expectedType,
                        argType.baseType,
                        argPos.line,
                        argPos.column,
                        argNode.length || 1
                    );
                }
            }
        }

        return {
            baseType: returnType,
            isArray: false,
            dimensions: [],
            isFunction: false
        };
    }

    private inferMemberAccessType(node: ASTNode): TypeInfo | null
    {
        if (!node.children || node.children.length < 2) return null;

        const objectNode = node.children[0];
        const memberNode = node.children[1];
        const methodCallNode = node.children.length > 2 && node.children[2].type === ASTNodeType.FuncCall
            ? node.children[2]
            : null;

        const objectType = this.inferType(objectNode);
        if (!objectType) return null;
        const nodePos = this.resolvePosition(node);

        const classInfo = this.symbolTable.getClass(objectType.baseType);
        if (!classInfo)
        {
            this.errorBuilder.addError(
                SemanticErrorKind.InvalidMemberAccess,
                `Type '${objectType.baseType}' has no members`,
                nodePos.line,
                nodePos.column,
                objectType.baseType.length
            );
            return null;
        }

        let memberName: string | undefined;
        let expressionCallNode: ASTNode | null = null;

        if (memberNode.type === ASTNodeType.Id)
        {
            memberName = memberNode.data;
        }
        else if (memberNode.type === ASTNodeType.FuncCall)
        {
            memberName = memberNode.children?.find(c => c.type === ASTNodeType.Id)?.data;
            expressionCallNode = memberNode;
        }

        if (!memberName) return null;

        const member =
            classInfo.members.get(memberName) ||
            classInfo.methods.get(memberName) ||
            classInfo.methods.get(`${objectType.baseType}::${memberName}`);

        if (!member)
        {
            const memberPos = this.resolvePosition(memberNode, node);
            this.errorBuilder.undefinedMember(
                memberName,
                objectType.baseType,
                memberPos.line,
                memberPos.column
            );
            return null;
        }

        const memberVisibility: 'public' | 'private' = member.visibility ?? 'public';
        if (memberVisibility === 'private' && this.currentClassContext !== objectType.baseType)
        {
            const memberPos = this.resolvePosition(memberNode, node);
            this.errorBuilder.privateMemberAccess(
                memberName,
                objectType.baseType,
                memberPos.line,
                memberPos.column
            );
        }

        if ('returnType' in member)
        {
            const effectiveCallNode = methodCallNode ?? expressionCallNode;
            if (effectiveCallNode)
            {
                const actualArgs = effectiveCallNode.children?.find(c => c.type === ASTNodeType.ParamList)?.children || [];
                const expectedArgs = member.parameters || [];

                if (actualArgs.length !== expectedArgs.length)
                {
                    const methodPos = this.resolvePosition(effectiveCallNode, memberNode);
                    this.errorBuilder.argumentCountMismatch(
                        expectedArgs.length,
                        actualArgs.length,
                        methodPos.line,
                        methodPos.column,
                        memberName.length
                    );
                }
                else
                {
                    for (let i = 0; i < actualArgs.length; i++)
                    {
                        const actualType = this.inferType(actualArgs[i]);
                        const expectedType = expectedArgs[i].type;
                        if (actualType && !this.isTypeCompatible(expectedType, actualType.baseType))
                        {
                            const argNode = actualArgs[i];
                            const argPos = this.resolvePosition(argNode, effectiveCallNode);
                            this.errorBuilder.argumentTypeMismatch(
                                expectedArgs[i].name,
                                expectedType,
                                actualType.baseType,
                                argPos.line,
                                argPos.column,
                                argNode.length || 1
                            );
                        }
                    }
                }
            }

            return {
                baseType: member.returnType,
                isArray: false,
                dimensions: [],
                isFunction: true,
                returnType: member.returnType,
                parameterTypes: member.parameters.map(p => p.type)
            };
        }
        else
        {
            return {
                baseType: member.type,
                isArray: false,
                dimensions: [],
                isFunction: false
            };
        }
    }

    private inferArrayAccessType(node: ASTNode): TypeInfo | null
    {
        return null;
    }

    checkAssignment(leftType: TypeInfo, rightType: TypeInfo, line: number, column: number, length: number): boolean
    {
        if (!this.isTypeCompatible(leftType.baseType, rightType.baseType))
        {
            this.errorBuilder.typeMismatch(leftType.baseType, rightType.baseType, line, column, length);
            return false;
        }

        if (leftType.isArray !== rightType.isArray)
        {
            this.errorBuilder.addError(
                SemanticErrorKind.TypeMismatch,
                'Array type mismatch',
                line,
                column,
                length
            );
            return false;
        }

        if (leftType.isArray && rightType.isArray)
        {
            if (leftType.dimensions.length !== rightType.dimensions.length)
            {
                this.errorBuilder.arrayDimensionMismatch(
                    leftType.dimensions.length,
                    rightType.dimensions.length,
                    line,
                    column,
                    length
                );
                return false;
            }
        }

        return true;
    }

    checkReturnType(expectedType: string, actualType: TypeInfo | null, line: number, column: number): boolean
    {
        if (!actualType)
        {
            if (expectedType !== 'void')
            {
                this.errorBuilder.addError(
                    SemanticErrorKind.InvalidReturnType,
                    `Expected return type '${expectedType}', got 'void'`,
                    line,
                    column,
                    6
                );
                return false;
            }
            return true;
        }

        if (!this.isTypeCompatible(expectedType, actualType.baseType))
        {
            this.errorBuilder.addError(
                SemanticErrorKind.InvalidReturnType,
                `Expected return type '${expectedType}', got '${actualType.baseType}'`,
                line,
                column,
                6
            );
            return false;
        }

        return true;
    }

    checkArrayAccess(arrayType: TypeInfo, indexCount: number, line: number, column: number, length: number): TypeInfo | null
    {
        if (!arrayType.isArray)
        {
            this.errorBuilder.nonArrayIndexed(arrayType.baseType, line, column, length);
            return null;
        }

        if (indexCount > arrayType.dimensions.length)
        {
            this.errorBuilder.arrayDimensionMismatch(
                arrayType.dimensions.length,
                indexCount,
                line,
                column,
                length
            );
            return null;
        }

        if (indexCount === arrayType.dimensions.length)
        {
            return {
                baseType: arrayType.baseType,
                isArray: false,
                dimensions: [],
                isFunction: false
            };
        }
        else
        {
            return {
                baseType: arrayType.baseType,
                isArray: true,
                dimensions: arrayType.dimensions.slice(indexCount),
                isFunction: false
            };
        }
    }

    isTypeCompatible(expected: string, actual: string): boolean
    {
        if (expected === actual) return true;

        if (expected === 'float' && actual === 'integer') return true;

        return false;
    }

    isNumericType(type: string): boolean
    {
        return type === 'integer' || type === 'float';
    }

    isBuiltInType(type: string): boolean
    {
        return this.builtInTypes.has(type);
    }

    typeExists(type: string): boolean
    {
        return this.isBuiltInType(type) || this.symbolTable.getClass(type) !== undefined;
    }

    private resolvePosition(node: ASTNode | undefined, fallback?: ASTNode): { line: number; column: number }
    {
        return resolvePosition(node, fallback);
    }
}
