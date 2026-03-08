#ifndef COMPILER_AST_ASTVISITOR_HPP_
#define COMPILER_AST_ASTVISITOR_HPP_

#include <type_traits>

class ASTNode;
class ProgNode;
class ClassListNode;
class ClassNode;
class FuncDefListNode;
class FuncDefNode;
class ParamListNode;
class StatBlockNode;
class VarDeclNode;
class TypeNode;
class IdNode;
class DimListNode;
class DimNode;
class AssignStatNode;
class IfStatNode;
class WhileStatNode;
class ReadStatNode;
class WriteStatNode;
class ReturnStatNode;
class FuncCallNode;
class AddOpNode;
class MultOpNode;
class RelOpNode;
class NotOpNode;
class IntLitNode;
class FloatLitNode;
class IndexListNode;
class DotOpNode;
class MemberDeclListNode;
class LocalVarsNode;
class InheritListNode;
class VisibilityNode;
class ArrayAccessNode;
class MemberFuncNode;
class IntTypeNode;
class FloatTypeNode;
class VoidTypeNode;
class ClassTypeNode;
class ArrayTypeNode;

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
