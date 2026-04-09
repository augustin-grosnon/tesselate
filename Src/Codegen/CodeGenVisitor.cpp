#include "Codegen/CodeGenVisitor.hpp"
#include "AST/ASTNode.hpp"
#include "Codegen/CodeGenerator.hpp"
#include "Codegen/CodegenExprText.hpp"
#include <format>
#include <string>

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

    codeGen_.emitIntentComment(std::format("Set {} to {}", codegen::exprtext::describeExpr(*children[0]), codegen::exprtext::describeExpr(*children[1])));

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

    const std::string conditionText = codegen::exprtext::describeExpr(*children[0]);
    if (children.size() > 2 && children[2] != nullptr)
    {
        codeGen_.emitIntentComment(std::format("Branch on {} (then-block or else-block)", conditionText));
    }
    else
    {
        codeGen_.emitIntentComment(std::format("Execute then-block only when {}", conditionText));
    }

    codeGen_.emitEvalExpr(*children[0], "r1");
    codeGen_.emitText(std::format("          bz   r1,{}", elseLabel));

    if (children.size() > 1 && children[1] != nullptr)
    {
        codeGen_.emitIntentComment("Then-block");
        codeGen_.generateStatement(*children[1]);
    }

    codeGen_.emitText(std::format("          j    {}", endLabel));
    codeGen_.emitText(std::format("{} nop", elseLabel));

    if (children.size() > 2 && children[2] != nullptr)
    {
        codeGen_.emitIntentComment("Else-block");
        codeGen_.generateStatement(*children[2]);
    }

    codeGen_.emitText(std::format("{} nop", endLabel));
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

    codeGen_.emitIntentComment(std::format("Repeat loop body while {}", codegen::exprtext::describeExpr(*children[0])));

    codeGen_.emitText(std::format("{} nop", startLabel));
    codeGen_.emitEvalExpr(*children[0], "r1");
    codeGen_.emitText(std::format("          bz   r1,{}", endLabel));

    if (children.size() > 1 && children[1] != nullptr)
    {
        codeGen_.emitIntentComment("Loop body");
        codeGen_.generateStatement(*children[1]);
    }

    codeGen_.emitText(std::format("          j    {}", startLabel));
    codeGen_.emitText(std::format("{} nop", endLabel));
}

void CodeGenVisitor::visitRead(ASTNode &node)
{
    ASTNode *target = nullptr;
    if (ASTNode *dataMemberTarget = node.findFirstChild(ASTNodeType::DataMember); dataMemberTarget != nullptr)
    {
        target = dataMemberTarget;
    }
    else if (ASTNode *dotTarget = node.findFirstChild(ASTNodeType::Dot); dotTarget != nullptr)
    {
        target = dotTarget;
    }
    else if (ASTNode *idTarget = node.findFirstChild(ASTNodeType::Id); idTarget != nullptr)
    {
        target = idTarget;
    }

    if (target != nullptr)
    {
        codeGen_.emitIntentComment(std::format("Read input into {}", codegen::exprtext::describeExpr(*target)));
    }
    else
    {
        codeGen_.emitIntentComment("Read input value");
    }

    codeGen_.generateRead(node);
}

void CodeGenVisitor::visitWrite(ASTNode &node)
{
    const auto children = node.getChildren();
    if (!children.empty() && children[0] != nullptr)
    {
        codeGen_.emitIntentComment(std::format("Write {}", codegen::exprtext::describeExpr(*children[0])));
    }
    else
    {
        codeGen_.emitIntentComment("Write output value");
    }

    codeGen_.generateWrite(node);
}

void CodeGenVisitor::visitReturn(ASTNode &node)
{
    const auto children = node.getChildren();
    if (children.empty() || children[0] == nullptr)
    {
        codeGen_.emitIntentComment("Return without value");
        codeGen_.emitText("          add  r13,r0,r0");
    }
    else
    {
        codeGen_.emitIntentComment(std::format("Return {}", codegen::exprtext::describeExpr(*children[0])));
        codeGen_.emitEvalExpr(*children[0], "r1");
        codeGen_.emitText("          add  r13,r1,r0");
    }
    codeGen_.emitText("          lw   r15,-4(r14)");
    codeGen_.emitText("          jr   r15");
}

void CodeGenVisitor::visitFuncCall(ASTNode &node)
{
    codeGen_.emitIntentComment(std::format("Call {}", codegen::exprtext::describeExpr(node)));
    codeGen_.generateFunctionCall(node, "r1");
}
