#include "ASTNode.hpp"
#include "ASTVisitor.hpp"
#include "Arena.hpp"
#include <string>
#include <utility>

ASTNode::ASTNode(ASTNodeType type, Arena &arena)
    : type_(type), arena_(arena)
{
}

ASTNode *ASTNode::addChild(ASTNode *child)
{
    if (child != nullptr)
    {
        children_.push_back(child);
    }
    return this;
}

ASTNode *ASTNode::withData(const std::string &data)
{
    data_ = data;
    return this;
}

ASTNode *ASTNode::withData(std::string &&data)
{
    data_ = std::move(data);
    return this;
}

void ASTNode::setData(const std::string &data)
{
    data_ = data;
}

void ASTNode::setData(std::string &&data)
{
    data_ = std::move(data);
}

// TODO: check if this is necessary as we basically have the exact same for eveything, might use an abstract class implementing this method instead
void ProgNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void ClassListNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void ClassNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void FuncDefListNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void FuncDefNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void ParamListNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void StatBlockNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void VarDeclNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void TypeNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void IdNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void DimListNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void DimNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void AssignStatNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void IfStatNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void WhileStatNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void ReadStatNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void WriteStatNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void ReturnStatNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void FuncCallNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void AddOpNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void MultOpNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void RelOpNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void NotOpNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void IntLitNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void FloatLitNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void StringLitNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void IndexListNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void DotOpNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void DataMemberNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void MemberDeclListNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void LocalVarsNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void InheritListNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void VisibilityNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void ArrayAccessNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
