#ifndef COMPILER_AST_ASTNODE_HPP_
#define COMPILER_AST_ASTNODE_HPP_

#include <cstddef>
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
    Visibility,
    ArrayAccess,
    ScopeResolution,
    MemberFuncDecl,
    FreeFunc,
    MemberFunc,
    FuncHead,
    FuncBody,
    FuncParam,
    IntType,
    FloatType,
    VoidType,
    ClassType,
    ArrayType,
    FuncSignature,
    MemberVar,
    LocalVar,
    // TODO: add and integrate relative operators (currently using RelOp with operator as data)
    // TODO: check AddOp for '-', might not be correct (but that's what we currently do)
    // TODO: removy every single useless/unused node type, and use the ones that are defined and not used but should be used
};

class ASTNode
{
    public:
        ASTNode(ASTNodeType type, Arena &arena);
        virtual ~ASTNode() = default;

        [[nodiscard]] auto getType() const -> ASTNodeType { return type_; }
        [[nodiscard]] auto getChildren() const -> const std::vector<ASTNode*>& { return children_; }
        [[nodiscard]] auto getData() const -> const std::string& { return data_; }
        [[nodiscard]] auto getLine() const -> size_t { return line_; }
        [[nodiscard]] auto getColumn() const -> size_t { return column_; }

        auto addChild(ASTNode *child) -> ASTNode *;

        template<typename... Args>
        auto addChildren(Args*... children) -> ASTNode *;

        auto withData(const std::string &data) -> ASTNode *;
        auto withData(std::string &&data) -> ASTNode *;

        void setData(const std::string &data);
        void setData(std::string &&data);

        auto setLocation(size_t line, size_t column) -> ASTNode *;

        virtual void accept(ASTVisitor &visitor) = 0;

    protected:
        ASTNodeType type_;
        std::vector<ASTNode*> children_;
        std::string data_;
        Arena &arena_;
        size_t line_ = 0;
        size_t column_ = 0;
};

template<typename... Args>
auto ASTNode::addChildren(Args *...children) -> ASTNode *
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

class ArrayAccessNode : public ASTNode
{
    public:
        ArrayAccessNode(Arena &arena) : ASTNode(ASTNodeType::ArrayAccess, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class ScopeResolutionNode : public ASTNode
{
    public:
        ScopeResolutionNode(Arena &arena) : ASTNode(ASTNodeType::ScopeResolution, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class MemberFuncDeclNode : public ASTNode
{
    public:
        MemberFuncDeclNode(Arena &arena) : ASTNode(ASTNodeType::MemberFuncDecl, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FreeFuncNode : public ASTNode
{
    public:
        FreeFuncNode(Arena &arena) : ASTNode(ASTNodeType::FreeFunc, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class MemberFuncNode : public ASTNode
{
    public:
        MemberFuncNode(Arena &arena) : ASTNode(ASTNodeType::MemberFunc, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FuncHeadNode : public ASTNode
{
    public:
        FuncHeadNode(Arena &arena) : ASTNode(ASTNodeType::FuncHead, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FuncBodyNode : public ASTNode
{
    public:
        FuncBodyNode(Arena &arena) : ASTNode(ASTNodeType::FuncBody, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FuncParamNode : public ASTNode
{
    public:
        FuncParamNode(Arena &arena) : ASTNode(ASTNodeType::FuncParam, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class IntTypeNode : public ASTNode
{
    public:
        IntTypeNode(Arena &arena) : ASTNode(ASTNodeType::IntType, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FloatTypeNode : public ASTNode
{
    public:
        FloatTypeNode(Arena &arena) : ASTNode(ASTNodeType::FloatType, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class VoidTypeNode : public ASTNode
{
    public:
        VoidTypeNode(Arena &arena) : ASTNode(ASTNodeType::VoidType, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class ClassTypeNode : public ASTNode
{
    public:
        ClassTypeNode(Arena &arena) : ASTNode(ASTNodeType::ClassType, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class ArrayTypeNode : public ASTNode
{
    public:
        ArrayTypeNode(Arena &arena) : ASTNode(ASTNodeType::ArrayType, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FuncSignatureNode : public ASTNode
{
    public:
        FuncSignatureNode(Arena &arena) : ASTNode(ASTNodeType::FuncSignature, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class MemberVarNode : public ASTNode
{
    public:
        MemberVarNode(Arena &arena) : ASTNode(ASTNodeType::MemberVar, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class LocalVarNode : public ASTNode
{
    public:
        LocalVarNode(Arena &arena) : ASTNode(ASTNodeType::LocalVar, arena) {}
        void accept(ASTVisitor &visitor) override;
};

#endif /* ASTNODE_HPP */
