import { ASTNode, ClassInfo, FunctionSignature, ParameterInfo } from '../types';
import { SymbolTable, Symbol, Scope } from './symbolTable';
import { TypeChecker, TypeInfo } from './typeChecker';
import { SemanticErrorBuilder, SemanticError } from './semanticErrors';

export class SemanticAnalyzer {
    private symbolTable: SymbolTable;
    private typeChecker: TypeChecker;
    private errorBuilder: SemanticErrorBuilder;
    private currentClass: string | null = null;
    private currentFunction: string | null = null;
    private hasReturnStatement = false;

    constructor(private ast: ASTNode | null) {
        this.symbolTable = new SymbolTable();
        this.errorBuilder = new SemanticErrorBuilder();
        this.typeChecker = new TypeChecker(this.symbolTable, this.errorBuilder);

        if (ast) {
            console.log('[SemanticAnalyzer] AST provided, starting analysis...');
            this.analyze();
            console.log(`[SemanticAnalyzer] Analysis complete: ${this.errorBuilder.getErrors().length} errors`);
        } else {
            console.log('[SemanticAnalyzer] No AST provided, skipping analysis');
        }
    }

    private analyze(): void {
        if (!this.ast) return;
        this.visitNode(this.ast);
        this.checkPostConditions();
    }

    private visitNode(node: ASTNode): void {
        switch (node.type) {
            case 'Prog':
                this.visitProgram(node);
                break;
            case 'Class':
                this.visitClass(node);
                break;
            case 'FuncDef':
                this.visitFunctionDef(node);
                break;
            case 'VarDecl':
                this.visitVarDecl(node);
                break;
            case 'AssignStat':
                this.visitAssignment(node);
                break;
            case 'IfStat':
                this.visitIfStatement(node);
                break;
            case 'WhileStat':
                this.visitWhileStatement(node);
                break;
            case 'ReturnStat':
                this.visitReturnStatement(node);
                break;
            case 'ReadStat':
            case 'WriteStat':
                this.visitIOStatement(node);
                break;
            case 'FuncCall':
                this.visitFunctionCall(node);
                break;
            default:
                if (node.children) {
                    for (const child of node.children) {
                        this.visitNode(child);
                    }
                }
        }
    }

    private visitProgram(node: ASTNode): void {
        if (!node.children) return;

        for (const child of node.children) {
            if (child.type === 'ClassList' && child.children) {
                for (const classNode of child.children) {
                    if (classNode.type === 'Class') {
                        this.preRegisterClass(classNode);
                    }
                }
            }
        }

        for (const child of node.children) {
            this.visitNode(child);
        }
    }

    private preRegisterClass(node: ASTNode): void {
        const className = this.findChildData(node, 'Id');
        if (!className) return;

        const classInfo: ClassInfo = {
            name: className,
            members: new Map(),
            methods: new Map(),
            line: node.line || 0,
            column: node.column || 0
        };

        this.symbolTable.addClass(className, classInfo);
    }

    private visitClass(node: ASTNode): void {
        const className = this.findChildData(node, 'Id');
        if (!className) return;

        this.currentClass = className;
        const classInfo = this.symbolTable.getClass(className);
        if (!classInfo) return;

        this.symbolTable.enterScope(className, 'class', node.line);

        if (node.children) {
            for (const child of node.children) {
                if (child.type === 'VarDecl') {
                    const memberSymbol = this.processVarDecl(child, 'property');
                    if (memberSymbol) {
                        classInfo.members.set(memberSymbol.name, {
                            name: memberSymbol.name,
                            type: memberSymbol.type,
                            kind: 'property',
                            line: memberSymbol.line,
                            column: memberSymbol.column,
                            length: memberSymbol.length
                        });
                    }
                } else if (child.type === 'FuncDef') {
                    const methodSignature = this.extractFunctionSignature(child);
                    if (methodSignature) {
                        classInfo.methods.set(methodSignature.name, methodSignature);
                        this.visitFunctionDef(child);
                    }
                }
            }
        }

        this.symbolTable.exitScope(node.line);
        this.currentClass = null;
    }

    private visitFunctionDef(node: ASTNode): void {
        const funcName = this.findChildData(node, 'Id');
        if (!funcName) return;

        this.currentFunction = funcName;
        this.hasReturnStatement = false;

        const signature = this.extractFunctionSignature(node);
        if (!signature) return;

        this.symbolTable.addFunction(funcName, signature);

        this.symbolTable.enterScope(funcName, 'function', node.line);

        for (const param of signature.parameters) {
            const paramSymbol: Symbol = {
                name: param.name,
                type: param.type,
                kind: 'parameter',
                line: node.line || 0,
                column: node.column || 0,
                length: param.name.length,
                scope: this.symbolTable.getCurrentScope(),
                isArray: (param.dimensions?.length || 0) > 0,
                dimensions: param.dimensions,
                references: []
            };
            this.symbolTable.addSymbol(paramSymbol);
        }

        const statBlock = node.children?.find(c => c.type === 'StatBlock');
        if (statBlock) {
            this.visitNode(statBlock);
        }

        if (signature.returnType !== 'void' && !this.hasReturnStatement) {
            this.errorBuilder.missingReturnStatement(funcName, node.line || 0, node.column || 0);
        }

        this.symbolTable.exitScope(node.line);
        this.currentFunction = null;
    }

    private visitVarDecl(node: ASTNode): void {
        this.processVarDecl(node, 'variable');
    }

    private processVarDecl(node: ASTNode, kind: Symbol['kind']): Symbol | null {
        const typeNode = node.children?.find(c => c.type === 'Type');
        const idNode = node.children?.find(c => c.type === 'Id');
        const dimListNode = node.children?.find(c => c.type === 'DimList');

        if (!typeNode || !idNode || !typeNode.data || !idNode.data) return null;

        const varType = typeNode.data;
        const varName = idNode.data;

        if (!this.typeChecker.typeExists(varType)) {
            this.errorBuilder.undeclaredClass(varType, typeNode.line || 0, typeNode.column || 0);
        }

        const dimensions = this.extractDimensions(dimListNode);
        const symbol: Symbol = {
            name: varName,
            type: varType,
            kind,
            line: idNode.line || 0,
            column: idNode.column || 0,
            length: varName.length,
            scope: this.symbolTable.getCurrentScope(),
            isArray: dimensions.length > 0,
            dimensions,
            references: []
        };

        const existing = this.symbolTable.lookupSymbolInScope(varName, this.symbolTable.getCurrentScope());
        if (existing) {
            this.errorBuilder.duplicateDeclaration(varName, symbol.line, symbol.column, existing.line);
            return null;
        }

        this.symbolTable.addSymbol(symbol);
        return symbol;
    }

    private visitAssignment(node: ASTNode): void {
        if (!node.children || node.children.length < 2) return;

        const rightNode = node.children[0];
        const leftNode = node.children[1];

        console.log(`[SemanticAnalyzer] Assignment: target=${leftNode.type}${leftNode.data ? '('+leftNode.data+')' : ''}, value=${rightNode.type}${rightNode.data ? '('+rightNode.data+')' : ''}`);

        const leftType = this.typeChecker.inferType(leftNode);
        const rightType = this.typeChecker.inferType(rightNode);

        if (leftType && rightType) {
            this.typeChecker.checkAssignment(
                leftType,
                rightType,
                node.line || 0,
                node.column || 0,
                node.length || 1
            );
        }

        if (leftNode.type === 'Id' && leftNode.data) {
            this.symbolTable.addReference(
                leftNode.data,
                leftNode.line || 0,
                leftNode.column || 0,
                leftNode.data.length,
                'write'
            );
        }
    }

    private visitIfStatement(node: ASTNode): void {
        if (!node.children) return;

        const condition = node.children[0];
        if (condition) {
            this.visitNode(condition);
        }

        if (node.children[1]) {
            this.symbolTable.enterScope('if-then', 'block', node.line);
            this.visitNode(node.children[1]);
            this.symbolTable.exitScope();
        }

        if (node.children[2]) {
            this.symbolTable.enterScope('if-else', 'block', node.line);
            this.visitNode(node.children[2]);
            this.symbolTable.exitScope();
        }
    }

    private visitWhileStatement(node: ASTNode): void {
        if (!node.children) return;

        if (node.children[0]) {
            this.visitNode(node.children[0]);
        }

        if (node.children[1]) {
            this.symbolTable.enterScope('while', 'block', node.line);
            this.visitNode(node.children[1]);
            this.symbolTable.exitScope();
        }
    }

    private visitReturnStatement(node: ASTNode): void {
        this.hasReturnStatement = true;

        if (!this.currentFunction) return;

        const funcSignature = this.symbolTable.getFunction(this.currentFunction);
        if (!funcSignature) return;

        const returnExpr = node.children?.[0];
        const returnType = returnExpr ? this.typeChecker.inferType(returnExpr) : null;

        this.typeChecker.checkReturnType(
            funcSignature.returnType,
            returnType,
            node.line || 0,
            node.column || 0
        );
    }

    private visitIOStatement(node: ASTNode): void {
        if (node.children) {
            for (const child of node.children) {
                this.visitNode(child);
            }
        }
    }

    private visitFunctionCall(node: ASTNode): void {
        this.typeChecker.inferType(node);

        const funcNameNode = node.children?.[0];
        if (funcNameNode?.type === 'Id' && funcNameNode.data) {
            this.symbolTable.addReference(
                funcNameNode.data,
                funcNameNode.line || 0,
                funcNameNode.column || 0,
                funcNameNode.data.length,
                'call'
            );
        }
    }

    private extractFunctionSignature(node: ASTNode): FunctionSignature | null {
        const returnTypeNode = node.children?.find(c => c.type === 'Type');
        const idNode = node.children?.find(c => c.type === 'Id');
        const paramListNode = node.children?.find(c => c.type === 'ParamList');

        if (!idNode || !idNode.data) return null;

        const parameters: ParameterInfo[] = [];
        if (paramListNode?.children) {
            for (const paramNode of paramListNode.children) {
                const paramInfo = this.extractParameter(paramNode);
                if (paramInfo) {
                    parameters.push(paramInfo);
                }
            }
        }

        return {
            name: idNode.data,
            returnType: returnTypeNode?.data || 'void',
            parameters,
            line: idNode.line || 0,
            column: idNode.column || 0
        };
    }

    private extractParameter(node: ASTNode): ParameterInfo | null {
        if (node.type !== 'VarDecl') return null;

        const typeNode = node.children?.find(c => c.type === 'Type');
        const idNode = node.children?.find(c => c.type === 'Id');
        const dimListNode = node.children?.find(c => c.type === 'DimList');

        if (!typeNode || !idNode || !typeNode.data || !idNode.data) return null;

        return {
            name: idNode.data,
            type: typeNode.data,
            dimensions: this.extractDimensions(dimListNode)
        };
    }

    private extractDimensions(dimListNode: ASTNode | undefined): number[] {
        if (!dimListNode?.children) return [];

        const dims: number[] = [];
        for (const dimNode of dimListNode.children) {
            if (dimNode.type === 'Dim' && dimNode.data) {
                dims.push(parseInt(dimNode.data, 10) || 0);
            }
        }
        return dims;
    }

    private findChildData(node: ASTNode, type: string): string | null {
        const child = node.children?.find(c => c.type === type);
        return child?.data || null;
    }

    private checkPostConditions(): void {
        this.checkCircularInheritance();
    }

    private checkCircularInheritance(): void {
        const classes = this.symbolTable.getAllClasses();
        for (const [className, classInfo] of classes) {
            if (this.hasCircularInheritance(className, new Set())) {
                this.errorBuilder.circularInheritance(
                    className,
                    classInfo.line,
                    classInfo.column
                );
            }
        }
    }

    private hasCircularInheritance(className: string, visited: Set<string>): boolean {
        if (visited.has(className)) return true;
        visited.add(className);

        const classInfo = this.symbolTable.getClass(className);
        if (!classInfo?.inherits) return false;

        for (const parent of classInfo.inherits) {
            if (this.hasCircularInheritance(parent, visited)) {
                return true;
            }
        }

        visited.delete(className);
        return false;
    }

    getSymbolTable(): SymbolTable {
        return this.symbolTable;
    }

    getTypeChecker(): TypeChecker {
        return this.typeChecker;
    }

    getErrors(): SemanticError[] {
        return this.errorBuilder.getErrors();
    }

    hasErrors(): boolean {
        return this.errorBuilder.hasErrors();
    }

    getSymbol(name: string, line?: number): Symbol | null {
        return this.symbolTable.lookupSymbol(name, line);
    }

    getClass(name: string): ClassInfo | undefined {
        return this.symbolTable.getClass(name);
    }

    getFunction(name: string): FunctionSignature | undefined {
        return this.symbolTable.getFunction(name);
    }

    getAllSymbols(): Symbol[] {
        return this.symbolTable.getAllSymbols();
    }

    getAllClasses(): Map<string, ClassInfo> {
        return this.symbolTable.getAllClasses();
    }

    getAllFunctions(): Map<string, FunctionSignature> {
        return this.symbolTable.getAllFunctions();
    }

    getScopeAtLine(line: number): Scope {
        return this.symbolTable.getScopeAtLine(line);
    }
}
