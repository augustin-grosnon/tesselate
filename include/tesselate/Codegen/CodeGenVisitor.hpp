#ifndef TESSELATE_CODEGEN_CODEGENVISITOR_HPP
#define TESSELATE_CODEGEN_CODEGENVISITOR_HPP

#include "tesselate/AST/ASTNode.hpp"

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

#endif // TESSELATE_CODEGEN_CODEGENVISITOR_HPP
