#ifndef COMPILER_AST_ASTNODE_HPP_
#define COMPILER_AST_ASTNODE_HPP_

#include <cstdint>
#include <vector>
#include <string>
#include "Arena.hpp"

class ASTVisitor;

enum class ASTNodeType : uint8_t
{
    Prog,
    ClassList,
    Class,
    FuncDefList,
    FuncDef,
    ParamList,
    StatBlock,
    VarDecl,
    Type,
    Id,
    DimList,
    Dim,
    AssignStat,
    IfStat,
    WhileStat,
    ReadStat,
    WriteStat,
    ReturnStat,
    FuncCall,
    AddOp,
    MultOp,
    RelOp,
    NotOp,
    IntLit,
    FloatLit,
    StringLit,
    IndexList,
    DotOp,
    DataMember,
    MemberDeclList,
    LocalVars,
    InheritList,
    Visibility
};

class ASTNode
{
    public:
        ASTNode(ASTNodeType type, Arena &arena);
        virtual ~ASTNode() = default;

        ASTNodeType getType() const { return type_; }
        const std::vector<ASTNode*>& getChildren() const { return children_; }
        const std::string& getData() const { return data_; }

        ASTNode *addChild(ASTNode *child);

        template<typename... Args>
        ASTNode *addChildren(Args*... children);

        ASTNode *withData(const std::string &data);
        ASTNode *withData(std::string &&data);

        void setData(const std::string &data);
        void setData(std::string &&data);

        virtual void accept(ASTVisitor &visitor) = 0;

    protected:
        ASTNodeType type_;
        std::vector<ASTNode*> children_;
        std::string data_;
        Arena &arena_;
};

template<typename... Args>
ASTNode *ASTNode::addChildren(Args *...children)
{
    (addChild(children), ...);
    return this;
}

class ProgNode : public ASTNode
{
    public:
        ProgNode(Arena &arena) : ASTNode(ASTNodeType::Prog, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class ClassListNode : public ASTNode
{
    public:
        ClassListNode(Arena &arena) : ASTNode(ASTNodeType::ClassList, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class ClassNode : public ASTNode
{
    public:
        ClassNode(Arena &arena) : ASTNode(ASTNodeType::Class, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FuncDefListNode : public ASTNode
{
    public:
        FuncDefListNode(Arena &arena) : ASTNode(ASTNodeType::FuncDefList, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FuncDefNode : public ASTNode
{
    public:
        FuncDefNode(Arena &arena) : ASTNode(ASTNodeType::FuncDef, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class ParamListNode : public ASTNode
{
    public:
        ParamListNode(Arena &arena) : ASTNode(ASTNodeType::ParamList, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class StatBlockNode : public ASTNode
{
    public:
        StatBlockNode(Arena &arena) : ASTNode(ASTNodeType::StatBlock, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class VarDeclNode : public ASTNode
{
    public:
        VarDeclNode(Arena &arena) : ASTNode(ASTNodeType::VarDecl, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class TypeNode : public ASTNode
{
    public:
        TypeNode(Arena &arena) : ASTNode(ASTNodeType::Type, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class IdNode : public ASTNode
{
    public:
        IdNode(Arena &arena) : ASTNode(ASTNodeType::Id, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class DimListNode : public ASTNode
{
    public:
        DimListNode(Arena &arena) : ASTNode(ASTNodeType::DimList, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class DimNode : public ASTNode
{
    public:
        DimNode(Arena &arena) : ASTNode(ASTNodeType::Dim, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class AssignStatNode : public ASTNode
{
    public:
        AssignStatNode(Arena &arena) : ASTNode(ASTNodeType::AssignStat, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class IfStatNode : public ASTNode
{
    public:
        IfStatNode(Arena &arena) : ASTNode(ASTNodeType::IfStat, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class WhileStatNode : public ASTNode
{
    public:
        WhileStatNode(Arena &arena) : ASTNode(ASTNodeType::WhileStat, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class ReadStatNode : public ASTNode
{
    public:
        ReadStatNode(Arena &arena) : ASTNode(ASTNodeType::ReadStat, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class WriteStatNode : public ASTNode
{
    public:
        WriteStatNode(Arena &arena) : ASTNode(ASTNodeType::WriteStat, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class ReturnStatNode : public ASTNode
{
    public:
        ReturnStatNode(Arena &arena) : ASTNode(ASTNodeType::ReturnStat, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FuncCallNode : public ASTNode
{
    public:
        FuncCallNode(Arena &arena) : ASTNode(ASTNodeType::FuncCall, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class AddOpNode : public ASTNode
{
    public:
        AddOpNode(Arena &arena) : ASTNode(ASTNodeType::AddOp, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class MultOpNode : public ASTNode
{
    public:
        MultOpNode(Arena &arena) : ASTNode(ASTNodeType::MultOp, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class RelOpNode : public ASTNode
{
    public:
        RelOpNode(Arena &arena) : ASTNode(ASTNodeType::RelOp, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class NotOpNode : public ASTNode
{
    public:
        NotOpNode(Arena &arena) : ASTNode(ASTNodeType::NotOp, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class IntLitNode : public ASTNode
{
    public:
        IntLitNode(Arena &arena) : ASTNode(ASTNodeType::IntLit, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FloatLitNode : public ASTNode
{
    public:
        FloatLitNode(Arena &arena) : ASTNode(ASTNodeType::FloatLit, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class StringLitNode : public ASTNode
{
    public:
        StringLitNode(Arena &arena) : ASTNode(ASTNodeType::StringLit, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class IndexListNode : public ASTNode
{
    public:
        IndexListNode(Arena &arena) : ASTNode(ASTNodeType::IndexList, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class DotOpNode : public ASTNode
{
    public:
        DotOpNode(Arena &arena) : ASTNode(ASTNodeType::DotOp, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class DataMemberNode : public ASTNode
{
    public:
        DataMemberNode(Arena &arena) : ASTNode(ASTNodeType::DataMember, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class MemberDeclListNode : public ASTNode
{
    public:
        MemberDeclListNode(Arena &arena) : ASTNode(ASTNodeType::MemberDeclList, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class LocalVarsNode : public ASTNode
{
    public:
        LocalVarsNode(Arena &arena) : ASTNode(ASTNodeType::LocalVars, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class InheritListNode : public ASTNode
{
    public:
        InheritListNode(Arena &arena) : ASTNode(ASTNodeType::InheritList, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class VisibilityNode : public ASTNode
{
    public:
        VisibilityNode(Arena &arena) : ASTNode(ASTNodeType::Visibility, arena) {}
        void accept(ASTVisitor &visitor) override;
};

#endif /* ASTNODE_HPP */
