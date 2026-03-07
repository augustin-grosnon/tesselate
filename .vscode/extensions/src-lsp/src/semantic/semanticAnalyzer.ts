import { ASTNode, ASTNodeType, ClassInfo, FunctionSignature, ParameterInfo } from '../types';
import { SymbolTable, Symbol, Scope } from './symbolTable';
import { TypeChecker, TypeInfo } from './typeChecker';
import { SemanticErrorBuilder, SemanticError, SemanticErrorKind } from './semanticErrors';
import { Logger } from '../utils';

export class SemanticAnalyzer
{
    private symbolTable: SymbolTable;
    private typeChecker: TypeChecker;
    private errorBuilder: SemanticErrorBuilder;
    private currentClass: string | null = null;
    private currentFunction: string | null = null;
    private hasReturnStatement = false;
    private validatedClassDeclarations = new Set<string>();
    private logger?: Logger;

    constructor(private ast: ASTNode | null, logger?: Logger)
    {
        this.symbolTable = new SymbolTable(logger);
        this.errorBuilder = new SemanticErrorBuilder();
        this.typeChecker = new TypeChecker(this.symbolTable, this.errorBuilder, logger);
        this.logger = logger;

        if (ast)
        {
            this.logger?.log('[SemanticAnalyzer] AST provided, starting analysis...');
            this.analyze();
            this.logger?.log(`[SemanticAnalyzer] Analysis complete: ${this.errorBuilder.getErrors().length} errors`);
        }
        else
        {
            this.logger?.log('[SemanticAnalyzer] No AST provided, skipping analysis');
        }
    }

    private analyze(): void
    {
        if (!this.ast) return;
        this.visitNode(this.ast);
        this.checkPostConditions();
    }

    private visitNode(node: ASTNode): void
    {
        switch (node.type)
        {
            case ASTNodeType.Prog:
                this.visitProgram(node);
                break;
            case ASTNodeType.Class:
                this.visitClass(node);
                break;
            // TODO: add FuncDefList after class def, currently using auto child exploration but it should be explicit
            case ASTNodeType.FuncDef:
                this.visitFunctionDef(node);
                break;
            case ASTNodeType.MemberFunc:
                if (node.children?.some(c => c.type === ASTNodeType.StatBlock))
                {
                    this.visitFunctionDef(node);
                }
                else
                {
                    this.visitMemberFuncDecl(node);
                }
                break;
            case ASTNodeType.VarDecl:
                this.visitVarDecl(node);
                break;
            case ASTNodeType.AssignStat:
                this.visitAssignment(node);
                break;
            case ASTNodeType.IfStat:
                this.visitIfStatement(node);
                break;
            case ASTNodeType.WhileStat:
                this.visitWhileStatement(node);
                break;
            case ASTNodeType.ReturnStat:
                this.visitReturnStatement(node);
                break;
            case ASTNodeType.ReadStat:
            case ASTNodeType.WriteStat:
                this.visitIOStatement(node);
                break;
            case ASTNodeType.FuncCall:
                this.visitFunctionCall(node);
                break;
            case ASTNodeType.DotOp:
                this.visitMemberAccess(node);
                break;
            case ASTNodeType.Id:
                this.typeChecker.inferType(node);
                if (node.data)
                {
                    const idPos = this.resolvePosition(node);
                    this.symbolTable.addReference(
                        node.data,
                        idPos.line,
                        idPos.column,
                        node.data.length,
                        'read'
                    );
                }
                break;
            case ASTNodeType.StatBlock:
                this.visitStatBlock(node);
                break;
            case ASTNodeType.LocalVars:
                this.visitLocalVars(node);
                break;
            default:
                this.typeChecker.inferType(node);
                if (node.children)
                {
                    for (const child of node.children)
                    {
                        this.visitNode(child);
                    }
                }
        }
    }

    private visitMemberFuncDecl(node: ASTNode): void
    {
        const signature = this.extractFunctionSignature(node);
        if (signature && this.currentClass)
        {
            this.validateFunctionSignatureTypes(signature, node);
            const classInfo = this.symbolTable.getClass(this.currentClass);
            if (classInfo)
            {
                classInfo.methods.set(signature.name, signature);
            }
        }
    }

    private visitStatBlock(node: ASTNode): void
    {
        if (!node.children) return;

        let foundReturn = false;
        for (const child of node.children)
        {
            if (foundReturn && child.type !== ASTNodeType.LocalVars)
            {
                const childPos = this.resolvePosition(child);
                this.errorBuilder.addError(
                    'dead-code' as any,
                    'Unreachable code after return statement',
                    childPos.line,
                    childPos.column,
                    1,
                    'warning' as any
                );
            }
            this.visitNode(child);
            if (child.type === ASTNodeType.ReturnStat)
            {
                foundReturn = true;
            }
        }
    }

    private visitLocalVars(node: ASTNode) : void
    {
        if (!node.children) return;

        for (const child of node.children)
        {
            if (child.type === ASTNodeType.VarDecl)
            {
                this.visitVarDecl(child);
            }
            else
            {
                this.visitNode(child);
            }
        }
    }

    private visitProgram(node: ASTNode): void
    {
        if (!node.children) return;

        this.validatedClassDeclarations.clear();

        for (const child of node.children)
        {
            if (child.type === ASTNodeType.ClassList && child.children)
            {
                for (const classNode of child.children)
                {
                    if (classNode.type === ASTNodeType.Class)
                    {
                        this.preRegisterClass(classNode);
                    }
                }
            }
        }

        for (const child of node.children)
        {
            this.visitNode(child);
        }
    }

    private preRegisterClass(node: ASTNode): void
    {
        const className = this.findChildData(node, ASTNodeType.Id);
        if (!className) return;

        const classInfo: ClassInfo =
        {
            name: className,
            inherits: this.extractInheritance(node),
            members: new Map(),
            methods: new Map(),
            line: this.resolvePosition(node).line,
            column: this.resolvePosition(node).column,
            referenceCount: 0
        };

        this.symbolTable.addClass(className, classInfo);
    }

    private visitClass(node: ASTNode): void
    {
        const className = this.findChildData(node, ASTNodeType.Id);
        if (!className) return;

        this.currentClass = className;
        const classInfo = this.symbolTable.getClass(className);
        if (!classInfo) return;

        const inherits = this.extractInheritance(node);
        classInfo.inherits = inherits;
        const classPos = this.resolvePosition(node);
        for (const parent of inherits)
        {
            this.incrementClassReference(parent);
            const parentClass = this.symbolTable.getClass(parent);
            const parentDeclaredBefore = this.validatedClassDeclarations.has(parent) ||
                ((parentClass?.line || Number.MAX_SAFE_INTEGER) < classPos.line);

            if (!parentClass || !parentDeclaredBefore)
            {
                this.errorBuilder.addError(
                    SemanticErrorKind.UndeclaredClass,
                    `Class '${parent}' must be declared before '${className}' in inheritance`,
                    classPos.line,
                    classPos.column,
                    parent.length
                );
            }
        }

        this.symbolTable.enterScope(className, 'class', node.line);

        const memberDeclList = node.children?.find(c => c.type === ASTNodeType.MemberDeclList);
        if (memberDeclList?.children)
        {
            for (const visibilityNode of memberDeclList.children)
            {
                if (!visibilityNode.children) continue;

                const visibility: 'public' | 'private' = visibilityNode.data === 'private' ? 'private' : 'public';

                for (const memberNode of visibilityNode.children)
                {
                    if (memberNode.type === ASTNodeType.VarDecl)
                    {
                        const memberSymbol = this.processVarDecl(memberNode, 'property');
                        if (memberSymbol)
                        {
                            classInfo.members.set(memberSymbol.name,
                            {
                                name: memberSymbol.name,
                                type: memberSymbol.type,
                                kind: 'property',
                                line: memberSymbol.line,
                                column: memberSymbol.column,
                                length: memberSymbol.length,
                                visibility,
                            });
                        }
                    }
                    else if (memberNode.type === ASTNodeType.FuncDef || memberNode.type === ASTNodeType.MemberFunc)
                    {
                        const methodSignature = this.extractFunctionSignature(memberNode);
                        if (methodSignature)
                        {
                            methodSignature.referenceCount = methodSignature.referenceCount || 0;
                            methodSignature.visibility = visibility;
                            classInfo.methods.set(methodSignature.name, methodSignature);
                            const hasBody = memberNode.children?.some(c => c.type === ASTNodeType.StatBlock);
                            if (hasBody)
                            {
                                this.visitFunctionDef(memberNode);
                            }
                        }
                    }
                }
            }
        }

        this.symbolTable.exitScope();
        this.validatedClassDeclarations.add(className);
        this.currentClass = null;
    }

    private visitFunctionDef(node: ASTNode): void
    {
        const signature = this.extractFunctionSignature(node);
        if (!signature) return;

        this.validateFunctionSignatureTypes(signature, node);

        const funcName = signature.name;

        if (!this.currentClass && funcName.includes('::'))
        {
            const definingClass = funcName.split('::')[0];
            const shortName = funcName.split('::')[1];
            const ownerClassInfo = this.symbolTable.getClass(definingClass);
            if (ownerClassInfo)
            {
                const declared = ownerClassInfo.methods.get(shortName) ?? ownerClassInfo.methods.get(funcName);
                if (!declared)
                {
                    this.errorBuilder.orphanMethodDefinition(shortName, definingClass, signature.line, signature.column);
                }
                else
                {
                    if (declared.returnType !== signature.returnType)
                    {
                        this.errorBuilder.signatureMismatch(
                            shortName, definingClass,
                            `return type declared as '${declared.returnType}', definition has '${signature.returnType}'`,
                            signature.line, signature.column
                        );
                    }

                    if (declared.parameters.length !== signature.parameters.length)
                    {
                        this.errorBuilder.signatureMismatch(
                            shortName, definingClass,
                            `declared with ${declared.parameters.length} parameter(s), definition has ${signature.parameters.length}`,
                            signature.line, signature.column
                        );
                    }
                    else
                    {
                        for (let i = 0; i < declared.parameters.length; i++)
                        {
                            if (declared.parameters[i].type !== signature.parameters[i].type)
                            {
                                this.errorBuilder.signatureMismatch(
                                    shortName, definingClass,
                                    `parameter ${i + 1}: declared as '${declared.parameters[i].type}', definition has '${signature.parameters[i].type}'`,
                                    signature.line, signature.column
                                );
                            }
                        }
                    }
                }
            }
        }

        this.currentFunction = funcName;
        this.hasReturnStatement = false;

        this.symbolTable.addFunction(funcName, signature);

        this.symbolTable.enterScope(funcName, 'function', node.line);

        for (const param of signature.parameters)
        {
            const paramSymbol: Symbol =
            {
                name: param.name,
                type: param.type,
                kind: 'parameter',
                line: param.line || signature.line,
                column: param.column || signature.column,
                length: param.name.length,
                scope: this.symbolTable.getCurrentScope(),
                isArray: (param.dimensions?.length || 0) > 0,
                dimensions: param.dimensions,
                references: []
            };
            this.symbolTable.addSymbol(paramSymbol);
            this.logger?.log(`[SemanticAnalyzer] Added parameter '${param.name}' of type '${param.type}' to function '${funcName}'`);
        }

        const ownerClassName = this.resolveMethodOwnerClass(funcName);
        if (ownerClassName)
        {
            if (!this.symbolTable.getClass(ownerClassName))
            {
                this.errorBuilder.undeclaredClass(ownerClassName, signature.line, signature.column);
            }
            this.addClassMembersToCurrentScope(ownerClassName);
        }

        this.typeChecker.setCurrentClassContext(ownerClassName);

        const funcBody = node.children?.find(c => c.type === ASTNodeType.StatBlock);
        if (funcBody)
        {
            this.visitFunctionBody(funcBody);
        }

        if (signature.returnType !== 'void' && !this.hasReturnStatement)
        {
            this.errorBuilder.missingReturnStatement(funcName, signature.line, signature.column);
        }

        this.typeChecker.setCurrentClassContext(null);
        this.symbolTable.exitScope();
        this.currentFunction = null;
    }

    private resolveMethodOwnerClass(funcName: string): string | null
    {
        if (this.currentClass)
        {
            return this.currentClass;
        }

        const separatorIndex = funcName.indexOf('::');
        if (separatorIndex > 0)
        {
            return funcName.substring(0, separatorIndex);
        }

        return null;
    }

    private addClassMembersToCurrentScope(className: string): void
    {
        const classInfo = this.symbolTable.getClass(className);
        if (!classInfo)
        {
            this.logger?.warn(`[SemanticAnalyzer] Method owner class '${className}' not found while entering method scope`);
            return;
        }

        const currentScope = this.symbolTable.getCurrentScope();

        for (const member of classInfo.members.values())
        {
            if (this.symbolTable.lookupSymbolInScope(member.name, currentScope))
            {
                continue;
            }

            const memberSymbol: Symbol =
            {
                name: member.name,
                type: member.type,
                kind: 'property',
                line: member.line,
                column: member.column,
                length: member.length,
                scope: currentScope,
                isArray: false,
                dimensions: [],
                classParent: className,
                references: []
            };

            this.symbolTable.addSymbol(memberSymbol);
            this.logger?.log(`[SemanticAnalyzer] Added class member '${member.name}' from '${className}' to method scope '${currentScope.name}'`);
        }
    }

    private visitFunctionBody(node: ASTNode): void
    {
        if (!node.children) return;

        let hasSeenReturn = false;

        for (const child of node.children)
        {
            if (hasSeenReturn && child.type !== ASTNodeType.VarDecl)
            {
                const childPos = this.resolvePosition(child);
                this.errorBuilder.unreachableCode(
                    childPos.line,
                    childPos.column,
                    1
                );
            }

            this.visitNode(child);

            if (child.type === ASTNodeType.ReturnStat)
            {
                hasSeenReturn = true;
            }
        }
    }

    private visitVarDecl(node: ASTNode): void
    {
        this.processVarDecl(node, 'variable');
    }

    private processVarDecl(node: ASTNode, kind: Symbol['kind']): Symbol | null
    {
        const typeNode = node.children?.find(c =>
            c.type === ASTNodeType.IntType || c.type === ASTNodeType.FloatType ||
            c.type === ASTNodeType.ClassType || c.type === ASTNodeType.Type
        );

        const idNode = node.children?.find(c => c.type === ASTNodeType.Id);
        const dimListNode = node.children?.find(c => c.type === ASTNodeType.DimList);

        if (!typeNode || !idNode || !idNode.data) return null;

        let varType = '';
        if (typeNode.type === ASTNodeType.IntType)
        {
            varType = 'integer';
        }
        else if (typeNode.type === ASTNodeType.FloatType)
        {
            varType = 'float';
        }
        else if (typeNode.type === ASTNodeType.ClassType)
        {
            const idChild = typeNode.children?.find(c => c.type === ASTNodeType.Id);
            varType = idChild?.data || 'unknown';
        }
        else if (typeNode.data)
        {
            varType = typeNode.data;
        }

        const varName = idNode.data;

        if (typeNode.type === ASTNodeType.ClassType || typeNode.type === ASTNodeType.Type)
            {
            const typePos = this.resolvePosition(typeNode, node);
            if (!this.typeChecker.typeExists(varType))
            {
                this.errorBuilder.undeclaredClass(varType, typePos.line, typePos.column);
            }
            else if (!this.typeChecker.isBuiltInType(varType))
            {
                this.incrementClassReference(varType);
            }
        }

        const dimensions = this.extractDimensions(dimListNode);
        const idPos = this.resolvePosition(idNode, node);
        const symbol: Symbol =
        {
            name: varName,
            type: varType,
            kind,
            line: idPos.line,
            column: idPos.column,
            length: varName.length,
            scope: this.symbolTable.getCurrentScope(),
            isArray: dimensions.length > 0,
            dimensions,
            references: []
        };

        const existing = this.symbolTable.lookupSymbolInScope(varName, this.symbolTable.getCurrentScope());
        if (existing)
        {
            this.errorBuilder.duplicateDeclaration(varName, symbol.line, symbol.column, existing.line);
            return null;
        }

        this.symbolTable.addSymbol(symbol);
        return symbol;
    }

    private visitAssignment(node: ASTNode): void
    {
        if (!node.children || node.children.length < 2) return;

        const leftNode = node.children[0];
        const rightNode = this.normalizeMemberCallExpression(node.children[1]);

        this.logger?.log(`[SemanticAnalyzer] Assignment: target=${leftNode.type}${leftNode.data ? '('+leftNode.data+')' : ''}, value=${rightNode.type}${rightNode.data ? '('+rightNode.data+')' : ''}`);

        const leftType = this.typeChecker.inferType(leftNode);
        const rightType = this.typeChecker.inferType(rightNode);

        if (leftType && rightType)
        {
            const assignmentPos = this.resolvePosition(leftNode, node);
            this.typeChecker.checkAssignment(
                leftType,
                rightType,
                assignmentPos.line,
                assignmentPos.column,
                node.length || 1
            );
        }

        if (leftNode.type === ASTNodeType.Id && leftNode.data)
        {
            const leftPos = this.resolvePosition(leftNode, node);
            this.symbolTable.addReference(
                leftNode.data,
                leftPos.line,
                leftPos.column,
                leftNode.data.length,
                'write' // ! are we sure about that?
            );
        }
    }

    private visitIfStatement(node: ASTNode): void
    {
        if (!node.children) return;

        const condition = node.children[0];
        if (condition)
        {
            this.visitNode(condition);
        }

        if (node.children[1])
        {
            this.symbolTable.enterScope('if-then', 'block', node.line);
            this.visitNode(node.children[1]);
            this.symbolTable.exitScope();
        }

        if (node.children[2])
        {
            this.symbolTable.enterScope('if-else', 'block', node.line);
            this.visitNode(node.children[2]);
            this.symbolTable.exitScope();
        }
    }

    private visitWhileStatement(node: ASTNode): void
    {
        if (!node.children) return;

        if (node.children[0])
        {
            this.visitNode(node.children[0]);
        }

        if (node.children[1])
        {
            this.symbolTable.enterScope('while', 'block', node.line);
            this.visitNode(node.children[1]);
            this.symbolTable.exitScope();
        }
    }

    private visitReturnStatement(node: ASTNode): void
    {
        this.hasReturnStatement = true;

        if (!this.currentFunction) return;

        const funcSignature = this.symbolTable.getFunction(this.currentFunction);
        if (!funcSignature) return;

        const returnExpr = node.children?.[0];
        if (returnExpr)
        {
            this.visitNode(returnExpr);
        }

        let returnType: TypeInfo | null = null;
        if (returnExpr)
        {
            if (returnExpr.type === ASTNodeType.Id && returnExpr.data)
            {
                const symbol = this.symbolTable.lookupSymbol(returnExpr.data, returnExpr.line);
                if (symbol)
                {
                    returnType = {
                        baseType: symbol.type,
                        isArray: symbol.isArray ?? false,
                        dimensions: symbol.dimensions ?? [],
                        isFunction: symbol.kind === 'function' || symbol.kind === 'method',
                        returnType: symbol.returnType,
                        parameterTypes: symbol.parameters?.map((p: ParameterInfo) => p.type)
                    };
                }
            }
            else
            {
                returnType = this.typeChecker.inferType(returnExpr);
            }
        }

        const returnPos = this.resolvePosition(node);
        this.typeChecker.checkReturnType(
            funcSignature.returnType,
            returnType,
            returnPos.line,
            returnPos.column
        );
    }

    private visitIOStatement(node: ASTNode): void
    {
        if (node.children)
        {
            for (const child of node.children)
            {
                const normalized = this.normalizeMemberCallExpression(child);
                this.typeChecker.inferType(normalized);
                if (normalized === child)
                {
                    this.visitNode(child);
                }
            }
        }
    }

    private normalizeMemberCallExpression(node: ASTNode): ASTNode
    {
        if (node.type !== ASTNodeType.StatBlock || !node.children || node.children.length < 2)
        {
            return node;
        }

        const dotNode = node.children.find(c => c.type === ASTNodeType.DotOp);
        const receiverNode = node.children.find(c => c.type === ASTNodeType.Id);

        if (!dotNode || !dotNode.children || dotNode.children.length < 2 || !receiverNode)
        {
            return node;
        }

        const maybeMethod = dotNode.children[0];
        const maybeCall = dotNode.children[1];

        if (maybeMethod.type !== ASTNodeType.Id || maybeCall.type !== ASTNodeType.FuncCall)
        {
            return node;
        }

        return {
            type: ASTNodeType.DotOp,
            line: dotNode.line,
            column: dotNode.column,
            length: dotNode.length,
            children: [receiverNode, maybeMethod, maybeCall]
        };
    }

    private visitFunctionCall(node: ASTNode): void
    {
        this.typeChecker.inferType(node);

        const funcNameNode = node.children?.[0];
        if (funcNameNode?.type === ASTNodeType.Id && funcNameNode.data)
        {
            this.incrementFunctionReference(funcNameNode.data);
            const callPos = this.resolvePosition(funcNameNode, node);
            this.symbolTable.addReference(
                funcNameNode.data,
                callPos.line,
                callPos.column,
                funcNameNode.data.length,
                'call'
            );
        }
    }

    private visitMemberAccess(node: ASTNode): void
    {
        this.typeChecker.inferType(node);

        if (!node.children || node.children.length < 2) return;

        const receiver = node.children[0];
        const member = node.children[1];

        if (receiver.type !== ASTNodeType.Id || !receiver.data || member.type !== ASTNodeType.Id || !member.data)
        {
            return;
        }

        const receiverSymbol = this.symbolTable.lookupSymbol(receiver.data, receiver.line);
        const receiverType = receiverSymbol?.type;
        if (!receiverType) return;

        const classInfo = this.symbolTable.getClass(receiverType);
        if (!classInfo) return;

        const isMethodCall = node.children.length > 2 && node.children[2].type === ASTNodeType.FuncCall;
        if (isMethodCall)
        {
            this.incrementFunctionReference(`${receiverType}::${member.data}`);
            this.incrementMethodReference(classInfo, member.data, receiverType);
        }
    }

    private validateFunctionSignatureTypes(signature: FunctionSignature, node: ASTNode): void
    {
        const signaturePos = this.resolvePosition(node);
        if (!this.typeChecker.isBuiltInType(signature.returnType) && !this.typeChecker.typeExists(signature.returnType))
        {
            this.errorBuilder.undeclaredClass(signature.returnType, signature.line || signaturePos.line, signature.column || signaturePos.column);
        }
        else if (!this.typeChecker.isBuiltInType(signature.returnType))
        {
            this.incrementClassReference(signature.returnType);
        }

        for (const param of signature.parameters)
        {
            if (!this.typeChecker.isBuiltInType(param.type) && !this.typeChecker.typeExists(param.type))
            {
                this.errorBuilder.undeclaredClass(
                    param.type,
                    param.line || signature.line || signaturePos.line,
                    param.column || signature.column || signaturePos.column
                );
            }
            else if (!this.typeChecker.isBuiltInType(param.type))
            {
                this.incrementClassReference(param.type);
            }
        }
    }

    private extractInheritance(node: ASTNode): string[]
    {
        const inheritList = node.children?.find(c => c.type === ASTNodeType.InheritList);
        if (!inheritList?.children) return [];

        return inheritList.children
            .filter(c => c.type === ASTNodeType.Id && !!c.data)
            .map(c => c.data as string);
    }

    private extractFunctionSignature(node: ASTNode): FunctionSignature | null
    {
        let funcName = '';
        const allIds = node.children?.filter(c => c.type === ASTNodeType.Id) || [];
        if (allIds.length > 1)
        {
            funcName = allIds.map(id => id.data).filter(Boolean).join('::');
        }
        else if (allIds.length === 1 && allIds[0].data)
        {
            funcName = allIds[0].data;
        }

        if (!funcName) return null;

        const returnTypeNode = node.children?.find(c =>
            c.type === ASTNodeType.IntType || c.type === ASTNodeType.FloatType ||
            c.type === ASTNodeType.ClassType || c.type === ASTNodeType.VoidType ||
            c.type === ASTNodeType.Type
        );

        let returnType = 'void';
        if (returnTypeNode)
            {
            if (returnTypeNode.type === ASTNodeType.IntType)
            {
                returnType = 'integer';
            }
            else if (returnTypeNode.type === ASTNodeType.FloatType)
            {
                returnType = 'float';
            }
            else if (returnTypeNode.type === ASTNodeType.VoidType)
            {
                returnType = 'void';
            }
            else if (returnTypeNode.type === ASTNodeType.ClassType)
            {
                const idChild = returnTypeNode.children?.find(c => c.type === ASTNodeType.Id);
                returnType = idChild?.data || 'unknown';
            }
            else if (returnTypeNode.data)
            {
                returnType = returnTypeNode.data;
            }
        }

        const paramListNode = node.children?.find(c => c.type === ASTNodeType.ParamList);
        const parameters: ParameterInfo[] = [];
        if (paramListNode?.children)
        {
            for (const paramNode of paramListNode.children)
            {
                const paramInfo = this.extractParameter(paramNode);
                if (paramInfo)
                {
                    parameters.push(paramInfo);
                }
            }
        }

        return {
            name: funcName,
            returnType,
            parameters,
            line: allIds[0]?.line || this.resolvePosition(node).line,
            column: allIds[0]?.column || this.resolvePosition(node).column,
            referenceCount: 0
        };
    }

    private incrementClassReference(className: string): void
    {
        if (!className || this.typeChecker.isBuiltInType(className)) return;
        const classInfo = this.symbolTable.getClass(className);
        if (!classInfo) return;
        classInfo.referenceCount = (classInfo.referenceCount || 0) + 1;
    }

    private incrementFunctionReference(functionName: string): void
    {
        const signature = this.symbolTable.getFunction(functionName);
        if (signature)
        {
            signature.referenceCount = (signature.referenceCount || 0) + 1;
            return;
        }

        const methodMatch = functionName.match(/^([a-zA-Z_][a-zA-Z0-9_]*)::([a-zA-Z_][a-zA-Z0-9_]*)$/);
        if (!methodMatch) return;
        const className = methodMatch[1];
        const methodName = methodMatch[2];
        const classInfo = this.symbolTable.getClass(className);
        if (!classInfo) return;
        this.incrementMethodReference(classInfo, methodName, className);
    }

    private incrementMethodReference(classInfo: ClassInfo, methodName: string, className: string): void
    {
        const methodSignature = classInfo.methods.get(methodName) || classInfo.methods.get(`${className}::${methodName}`);
        if (!methodSignature) return;
        methodSignature.referenceCount = (methodSignature.referenceCount || 0) + 1;
    }

    private extractParameter(node: ASTNode): ParameterInfo | null
    {
        if (node.type !== ASTNodeType.VarDecl) return null;

        const typeNode = node.children?.find(c =>
            c.type === ASTNodeType.IntType || c.type === ASTNodeType.FloatType ||
            c.type === ASTNodeType.ClassType || c.type === ASTNodeType.Type
        );

        const idNode = node.children?.find(c => c.type === ASTNodeType.Id);
        const dimListNode = node.children?.find(c => c.type === ASTNodeType.DimList);

        if (!typeNode || !idNode || !idNode.data) return null;

        let typeName = '';
        if (typeNode.type === ASTNodeType.IntType)
        {
            typeName = 'integer';
        }
        else if (typeNode.type === ASTNodeType.FloatType)
        {
            typeName = 'float';
        }
        else if (typeNode.type === ASTNodeType.ClassType)
        {
            const idChild = typeNode.children?.find(c => c.type === ASTNodeType.Id);
            typeName = idChild?.data || 'unknown';
        }
        else if (typeNode.data)
        {
            typeName = typeNode.data;
        }

        return {
            name: idNode.data,
            type: typeName,
            dimensions: this.extractDimensions(dimListNode),
            line: idNode.line,
            column: idNode.column
        };
    }

    private extractDimensions(dimListNode: ASTNode | undefined): number[]
    {
        if (!dimListNode?.children) return [];

        const dims: number[] = [];
        for (const dimNode of dimListNode.children)
        {
            if (dimNode.type === ASTNodeType.Dim && dimNode.data)
            {
                dims.push(parseInt(dimNode.data, 10) || 0);
            }
        }
        return dims;
    }

    private findChildData(node: ASTNode, type: ASTNodeType): string | null // TODO: synthesize with other parts of the code where we have the same method and similar other parts of the class
    {
        const child = node.children?.find(c => c.type === type);
        return child?.data || null;
    }

    private resolvePosition(node: ASTNode | undefined, fallback?: ASTNode): { line: number; column: number }
    {
        const direct = this.findFirstPosition(node);
        if (direct)
        {
            return direct;
        }

        const fallbackPos = this.findFirstPosition(fallback);
        if (fallbackPos)
        {
            return fallbackPos;
        }

        return { line: 1, column: 1 };
    }

    private findFirstPosition(node: ASTNode | undefined): { line: number; column: number } | null
    {
        if (!node)
        {
            return null;
        }

        if (node.line !== undefined && node.line > 0)
        {
            return { line: node.line, column: (node.column !== undefined && node.column > 0) ? node.column : 1 };
        }

        if (!node.children)
        {
            return null;
        }

        for (const child of node.children)
        {
            const childPos = this.findFirstPosition(child);
            if (childPos)
            {
                return childPos;
            }
        }

        return null;
    }

    private checkPostConditions(): void
    {
        this.checkCircularInheritance();
    }

    private checkCircularInheritance(): void
    {
        const classes = this.symbolTable.getAllClasses();
        for (const [className, classInfo] of classes)
        {
            if (this.hasCircularInheritance(className, new Set()))
            {
                this.errorBuilder.circularInheritance(
                    className,
                    classInfo.line,
                    classInfo.column
                );
            }
        }
    }

    private hasCircularInheritance(className: string, visited: Set<string>): boolean
    {
        if (visited.has(className)) return true;
        visited.add(className);

        const classInfo = this.symbolTable.getClass(className);
        if (!classInfo?.inherits) return false;

        for (const parent of classInfo.inherits)
        {
            if (this.hasCircularInheritance(parent, visited))
            {
                return true;
            }
        }

        visited.delete(className);
        return false;
    }

    getSymbolTable(): SymbolTable
    {
        return this.symbolTable;
    }

    getTypeChecker(): TypeChecker
    {
        return this.typeChecker;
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
