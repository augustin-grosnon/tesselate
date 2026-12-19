#ifndef CODEGEN_CODEGENVISITOR_HPP
#define CODEGEN_CODEGENVISITOR_HPP

#include "AST/ASTNode.hpp"

class CodeGenerator;

class CodeGenVisitor
{
public:

    explicit CodeGenVisitor(
        CodeGenerator& codeGen
    )
        : codeGen_(codeGen)
    {
    }

    // TODO: improve, and try to merge with the original ASTVisitor if possible (low priority)
    void visitProgram(ASTNode& node);
    void visitFuncDef(ASTNode& node);
    void visitStatBlock(ASTNode& node);
    void visitAssignment(ASTNode& node);
    void visitIfStat(ASTNode& node);
    void visitWhileStat(ASTNode& node);
    void visitRead(ASTNode& node);
    void visitWrite(ASTNode& node);
    void visitReturn(ASTNode& node);
    void visitFuncCall(ASTNode& node);

private:

    CodeGenerator& codeGen_;
};

#endif // CODEGEN_CODEGENVISITOR_HPP
