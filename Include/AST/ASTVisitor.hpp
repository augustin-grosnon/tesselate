#ifndef COMPILER_AST_ASTVISITOR_HPP_
#define COMPILER_AST_ASTVISITOR_HPP_

#include <type_traits>

class ASTNode;
// class ProgNode;
// class ClassListNode;
// class ClassDeclNode;
// class FuncDefListNode;
// class FuncDefNode;
// class FuncDeclNode;
// class ScopeSpecNode;
// class FParamListNode;
// class FParamNode;
// class AParamsNode;
// class StatBlockNode;
// class VarDeclNode;
// class TypeNode;
// class IdNode;
// class DimListNode;
// class DimNode;
// class AssignStatNode;
// class IfStatNode;
// class WhileStatNode;
// class GetStatNode;
// class PutStatNode;
// class ReturnStatNode;
// class FCallNode;
// class AddOpNode;
// class MultOpNode;
// class RelExprNode;
// class RelOpNode;
// class NotNode;
// class SignNode;
// class IntLitNode;
// class FloatLitNode;
// class IndexListNode;
// class DotNode;
// class MembListNode;
// class MembDeclNode;
// class InherListNode;
// class DataMemberNode;

class ASTVisitor
{
    public:
        ASTVisitor() = default;
        virtual ~ASTVisitor() = default;
        ASTVisitor(const ASTVisitor&) = delete;
        auto operator=(const ASTVisitor&) -> ASTVisitor & = delete;
        ASTVisitor(ASTVisitor&&) = delete;
        auto operator=(ASTVisitor&&) -> ASTVisitor & = delete;

        virtual void visit(ASTNode &node) = 0;

        // template <typename Node>
        // void visit(Node &node)
        // {
        //     visitGeneric(node);
        // }
};
static_assert(std::is_abstract_v<ASTVisitor>, "ASTVisitor must be abstract");

#endif /* COMPILER_AST_ASTVISITOR_HPP_ */
