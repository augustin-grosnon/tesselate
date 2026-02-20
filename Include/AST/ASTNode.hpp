#ifndef COMPILER_AST_ASTNODE_HPP_
#define COMPILER_AST_ASTNODE_HPP_

#include "Arena.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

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
    // TODO(agrosnon): add and integrate relative operators (currently using RelOp with operator as data)
    // TODO(agrosnon): check AddOp for '-', might not be correct (but that's what we currently do)
    // TODO(agrosnon): removy every single useless/unused node type, and use the ones that are defined and not used but should be used
};

class ASTNode
{
    public:
        ASTNode(ASTNodeType type, Arena &arena);
        virtual ~ASTNode() = default;
        ASTNode(const ASTNode&) = delete;
        auto operator=(const ASTNode&) -> ASTNode & = delete;
        ASTNode(ASTNode&&) = delete;
        auto operator=(ASTNode&&) -> ASTNode & = delete;

        [[nodiscard]] auto getType() const -> ASTNodeType { return type_; }
        [[nodiscard]] auto getChildren() const -> const std::vector<ASTNode*>& { return children_; }
        [[nodiscard]] auto getChildren() -> std::vector<ASTNode*>& { return children_; }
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
        explicit ProgNode(Arena &arena) : ASTNode(ASTNodeType::Prog, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class ClassListNode : public ASTNode
{
    public:
        explicit ClassListNode(Arena &arena) : ASTNode(ASTNodeType::ClassList, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class ClassNode : public ASTNode
{
    public:
        explicit ClassNode(Arena &arena) : ASTNode(ASTNodeType::Class, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FuncDefListNode : public ASTNode
{
    public:
        explicit FuncDefListNode(Arena &arena) : ASTNode(ASTNodeType::FuncDefList, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FuncDefNode : public ASTNode
{
    public:
        explicit FuncDefNode(Arena &arena) : ASTNode(ASTNodeType::FuncDef, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class ParamListNode : public ASTNode
{
    public:
        explicit ParamListNode(Arena &arena) : ASTNode(ASTNodeType::ParamList, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class StatBlockNode : public ASTNode
{
    public:
        explicit StatBlockNode(Arena &arena) : ASTNode(ASTNodeType::StatBlock, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class VarDeclNode : public ASTNode
{
    public:
        explicit VarDeclNode(Arena &arena) : ASTNode(ASTNodeType::VarDecl, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class TypeNode : public ASTNode
{
    public:
        explicit TypeNode(Arena &arena) : ASTNode(ASTNodeType::Type, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class IdNode : public ASTNode
{
    public:
        explicit IdNode(Arena &arena) : ASTNode(ASTNodeType::Id, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class DimListNode : public ASTNode
{
    public:
        explicit DimListNode(Arena &arena) : ASTNode(ASTNodeType::DimList, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class DimNode : public ASTNode
{
    public:
        explicit DimNode(Arena &arena) : ASTNode(ASTNodeType::Dim, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class AssignStatNode : public ASTNode
{
    public:
        explicit AssignStatNode(Arena &arena) : ASTNode(ASTNodeType::AssignStat, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class IfStatNode : public ASTNode
{
    public:
        explicit IfStatNode(Arena &arena) : ASTNode(ASTNodeType::IfStat, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class WhileStatNode : public ASTNode
{
    public:
        explicit WhileStatNode(Arena &arena) : ASTNode(ASTNodeType::WhileStat, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class ReadStatNode : public ASTNode
{
    public:
        explicit ReadStatNode(Arena &arena) : ASTNode(ASTNodeType::ReadStat, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class WriteStatNode : public ASTNode
{
    public:
        explicit WriteStatNode(Arena &arena) : ASTNode(ASTNodeType::WriteStat, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class ReturnStatNode : public ASTNode
{
    public:
        explicit ReturnStatNode(Arena &arena) : ASTNode(ASTNodeType::ReturnStat, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FuncCallNode : public ASTNode
{
    public:
        explicit FuncCallNode(Arena &arena) : ASTNode(ASTNodeType::FuncCall, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class AddOpNode : public ASTNode
{
    public:
        explicit AddOpNode(Arena &arena) : ASTNode(ASTNodeType::AddOp, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class MultOpNode : public ASTNode
{
    public:
        explicit MultOpNode(Arena &arena) : ASTNode(ASTNodeType::MultOp, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class RelOpNode : public ASTNode
{
    public:
        explicit RelOpNode(Arena &arena) : ASTNode(ASTNodeType::RelOp, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class NotOpNode : public ASTNode
{
    public:
        explicit NotOpNode(Arena &arena) : ASTNode(ASTNodeType::NotOp, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class IntLitNode : public ASTNode
{
    public:
        explicit IntLitNode(Arena &arena) : ASTNode(ASTNodeType::IntLit, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FloatLitNode : public ASTNode
{
    public:
        explicit FloatLitNode(Arena &arena) : ASTNode(ASTNodeType::FloatLit, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class StringLitNode : public ASTNode
{
    public:
        explicit StringLitNode(Arena &arena) : ASTNode(ASTNodeType::StringLit, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class IndexListNode : public ASTNode
{
    public:
        explicit IndexListNode(Arena &arena) : ASTNode(ASTNodeType::IndexList, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class DotOpNode : public ASTNode
{
    public:
        explicit DotOpNode(Arena &arena) : ASTNode(ASTNodeType::DotOp, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class DataMemberNode : public ASTNode
{
    public:
        explicit DataMemberNode(Arena &arena) : ASTNode(ASTNodeType::DataMember, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class MemberDeclListNode : public ASTNode
{
    public:
        explicit MemberDeclListNode(Arena &arena) : ASTNode(ASTNodeType::MemberDeclList, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class LocalVarsNode : public ASTNode
{
    public:
        explicit LocalVarsNode(Arena &arena) : ASTNode(ASTNodeType::LocalVars, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class InheritListNode : public ASTNode
{
    public:
        explicit InheritListNode(Arena &arena) : ASTNode(ASTNodeType::InheritList, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class VisibilityNode : public ASTNode
{
    public:
        explicit VisibilityNode(Arena &arena) : ASTNode(ASTNodeType::Visibility, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class ArrayAccessNode : public ASTNode
{
    public:
        explicit ArrayAccessNode(Arena &arena) : ASTNode(ASTNodeType::ArrayAccess, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class ScopeResolutionNode : public ASTNode
{
    public:
        explicit ScopeResolutionNode(Arena &arena) : ASTNode(ASTNodeType::ScopeResolution, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class MemberFuncDeclNode : public ASTNode
{
    public:
        explicit MemberFuncDeclNode(Arena &arena) : ASTNode(ASTNodeType::MemberFuncDecl, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FreeFuncNode : public ASTNode
{
    public:
        explicit FreeFuncNode(Arena &arena) : ASTNode(ASTNodeType::FreeFunc, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class MemberFuncNode : public ASTNode
{
    public:
        explicit MemberFuncNode(Arena &arena) : ASTNode(ASTNodeType::MemberFunc, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FuncHeadNode : public ASTNode
{
    public:
        explicit FuncHeadNode(Arena &arena) : ASTNode(ASTNodeType::FuncHead, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FuncBodyNode : public ASTNode
{
    public:
        explicit FuncBodyNode(Arena &arena) : ASTNode(ASTNodeType::FuncBody, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FuncParamNode : public ASTNode
{
    public:
        explicit FuncParamNode(Arena &arena) : ASTNode(ASTNodeType::FuncParam, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class IntTypeNode : public ASTNode
{
    public:
        explicit IntTypeNode(Arena &arena) : ASTNode(ASTNodeType::IntType, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FloatTypeNode : public ASTNode
{
    public:
        explicit FloatTypeNode(Arena &arena) : ASTNode(ASTNodeType::FloatType, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class VoidTypeNode : public ASTNode
{
    public:
        explicit VoidTypeNode(Arena &arena) : ASTNode(ASTNodeType::VoidType, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class ClassTypeNode : public ASTNode
{
    public:
        explicit ClassTypeNode(Arena &arena) : ASTNode(ASTNodeType::ClassType, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class ArrayTypeNode : public ASTNode
{
    public:
        explicit ArrayTypeNode(Arena &arena) : ASTNode(ASTNodeType::ArrayType, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class FuncSignatureNode : public ASTNode
{
    public:
        explicit FuncSignatureNode(Arena &arena) : ASTNode(ASTNodeType::FuncSignature, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class MemberVarNode : public ASTNode
{
    public:
        explicit MemberVarNode(Arena &arena) : ASTNode(ASTNodeType::MemberVar, arena) {}
        void accept(ASTVisitor &visitor) override;
};

class LocalVarNode : public ASTNode
{
    public:
        explicit LocalVarNode(Arena &arena) : ASTNode(ASTNodeType::LocalVar, arena) {}
        void accept(ASTVisitor &visitor) override;
};

#endif /* ASTNODE_HPP */
