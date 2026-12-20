#include "tesselate/AST/ASTVisitor.hpp"

#include "tesselate/AST/ASTNode.hpp"

void ASTVisitor::visit(
    ASTNode& node
)
{
    (void)node;
}
void ASTVisitor::visit(
    ProgNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    ClassListNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    ClassDeclNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    FuncDefListNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    FuncDefNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    FuncDeclNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    ScopeSpecNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    FParamListNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    FParamNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    AParamsNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    StatBlockNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    VarDeclNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    TypeNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    IdNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    DimListNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    DimNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    AssignStatNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    IfStatNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    WhileStatNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    GetStatNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    PutStatNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    ReturnStatNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    FCallNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    AddOpNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    MultOpNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    LogicOpNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    RelOpNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    NotNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    SignNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    IntLitNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    FloatLitNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    IndexListNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    DotNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    MembListNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    MembDeclNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    InherListNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
void ASTVisitor::visit(
    DataMemberNode& node
)
{
    visit(static_cast<ASTNode&>(node));
}
