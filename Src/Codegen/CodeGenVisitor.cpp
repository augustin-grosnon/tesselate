#include "Codegen/CodeGenVisitor.hpp"
#include "Codegen/CodeGenerator.hpp"
#include <format>

void CodeGenVisitor::visitProgram(ASTNode &/*node*/)
{
    codeGen_.generateProgram();
}

void CodeGenVisitor::visitFuncDef(ASTNode &node)
{
    codeGen_.generateFunction(node);
}

void CodeGenVisitor::visitStatBlock(ASTNode &node)
{
    codeGen_.generateStatBlock(node);
}

void CodeGenVisitor::visitAssignment(ASTNode &node)
{
    const auto children = node.getChildren();
    if (children.size() < 2 || children[0] == nullptr || children[1] == nullptr)
    {
        return;
    }

    codeGen_.emitEvalExpr(*children[1], "r1");
    codeGen_.emitStoreToLValue(*children[0], "r1");
}

void CodeGenVisitor::visitIfStat(ASTNode &node)
{
    const auto children = node.getChildren();
    if (children.empty() || children[0] == nullptr)
    {
        return;
    }

    const std::string elseLabel = codeGen_.allocLabel("if_else");
    const std::string endLabel = codeGen_.allocLabel("if_end");

    codeGen_.emitEvalExpr(*children[0], "r1");
    codeGen_.emitText(std::format("          bz   r1,{}", elseLabel));

    if (children.size() > 1 && children[1] != nullptr)
    {
        codeGen_.generateStatement(*children[1]);
    }

    codeGen_.emitText(std::format("          j    {}", endLabel));
    codeGen_.emitText(std::format("{:<10} nop", elseLabel));

    if (children.size() > 2 && children[2] != nullptr)
    {
        codeGen_.generateStatement(*children[2]);
    }

    codeGen_.emitText(std::format("{:<10} nop", endLabel));
}

void CodeGenVisitor::visitWhileStat(ASTNode &node)
{
    const auto children = node.getChildren();
    if (children.empty() || children[0] == nullptr)
    {
        return;
    }

    const std::string startLabel = codeGen_.allocLabel("while_start");
    const std::string endLabel = codeGen_.allocLabel("while_end");

    codeGen_.emitText(std::format("{:<10} nop", startLabel));
    codeGen_.emitEvalExpr(*children[0], "r1");
    codeGen_.emitText(std::format("          bz   r1,{}", endLabel));

    if (children.size() > 1 && children[1] != nullptr)
    {
        codeGen_.generateStatement(*children[1]);
    }

    codeGen_.emitText(std::format("          j    {}", startLabel));
    codeGen_.emitText(std::format("{:<10} nop", endLabel));
}

void CodeGenVisitor::visitWrite(ASTNode &node)
{
    ASTNode *expr = node.findFirstChild(ASTNodeType::Id);
    if (expr == nullptr)
    {
        const auto children = node.getChildren();
        if (!children.empty())
        {
            expr = children[0];
        }
    }

    if (expr == nullptr)
    {
        return;
    }

    codeGen_.emitEvalExpr(*expr, "r1");
    codeGen_.emitText("          sw   -8(r14),r1");
    codeGen_.emitText("          addi r2,r0,cg_out_buf");
    codeGen_.emitText("          sw   -12(r14),r2");
    codeGen_.emitText("          jl   r15,intstr");
    codeGen_.emitText("          sw   -8(r14),r13");
    codeGen_.emitText("          jl   r15,putstr");
    codeGen_.emitText("          addi r1,r0,cg_newline");
    codeGen_.emitText("          sw   -8(r14),r1");
    codeGen_.emitText("          jl   r15,putstr");
}

void CodeGenVisitor::visitReturn(ASTNode &node)
{
    const auto children = node.getChildren();
    if (children.empty() || children[0] == nullptr)
    {
        codeGen_.emitText("          add  r13,r0,r0");
    }
    else
    {
        codeGen_.emitEvalExpr(*children[0], "r1");
        codeGen_.emitText("          add  r13,r1,r0");
    }
    codeGen_.emitText("          lw   r15,-4(r14)");
    codeGen_.emitText("          jr   r15");
}

void CodeGenVisitor::visitFuncCall(ASTNode &node)
{
    codeGen_.generateFunctionCall(node, "r1");
}
