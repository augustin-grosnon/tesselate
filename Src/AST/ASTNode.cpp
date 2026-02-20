#include "ASTNode.hpp"
#include "ASTVisitor.hpp"
#include "Arena.hpp"
#include <cstddef>
#include <string>
#include <utility>

ASTNode::ASTNode(ASTNodeType type, Arena &arena)
    : type_(type), arena_(arena)
{
}

auto ASTNode::addChild(ASTNode *child) -> ASTNode *
{
    if (child != nullptr)
    {
        children_.push_back(child);
    }
    return this;
}

auto ASTNode::withData(const std::string &data) -> ASTNode *
{
    data_ = data;
    return this;
}

auto ASTNode::withData(std::string &&data) -> ASTNode *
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

auto ASTNode::setLocation(size_t line, size_t column) -> ASTNode *
{
    line_ = line;
    column_ = column;
    return this;
}

// TODO(agrosnon): check if this is necessary as we basically have the exact same for eveything, might use an abstract class implementing this method instead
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
void ScopeResolutionNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void MemberFuncDeclNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void FreeFuncNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void MemberFuncNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void FuncHeadNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void FuncBodyNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void FuncParamNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void IntTypeNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void FloatTypeNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void VoidTypeNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void ClassTypeNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void ArrayTypeNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void FuncSignatureNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void MemberVarNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
void LocalVarNode::accept(ASTVisitor &visitor) { visitor.visit(*this); }
