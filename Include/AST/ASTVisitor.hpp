#ifndef COMPILER_AST_ASTVISITOR_HPP_
#define COMPILER_AST_ASTVISITOR_HPP_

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

        virtual void visit(ProgNode &node) = 0;
        virtual void visit(ClassListNode &node) = 0;
        virtual void visit(ClassNode &node) = 0;
        virtual void visit(FuncDefListNode &node) = 0;
        virtual void visit(FuncDefNode &node) = 0;
        virtual void visit(ParamListNode &node) = 0;
        virtual void visit(StatBlockNode &node) = 0;
        virtual void visit(VarDeclNode &node) = 0;
        virtual void visit(TypeNode &node) = 0;
        virtual void visit(IdNode &node) = 0;
        virtual void visit(DimListNode &node) = 0;
        virtual void visit(DimNode &node) = 0;
        virtual void visit(AssignStatNode &node) = 0;
        virtual void visit(IfStatNode &node) = 0;
        virtual void visit(WhileStatNode &node) = 0;
        virtual void visit(ReadStatNode &node) = 0;
        virtual void visit(WriteStatNode &node) = 0;
        virtual void visit(ReturnStatNode &node) = 0;
        virtual void visit(FuncCallNode &node) = 0;
        virtual void visit(AddOpNode &node) = 0;
        virtual void visit(MultOpNode &node) = 0;
        virtual void visit(RelOpNode &node) = 0;
        virtual void visit(NotOpNode &node) = 0;
        virtual void visit(IntLitNode &node) = 0;
        virtual void visit(FloatLitNode &node) = 0;
        virtual void visit(IndexListNode &node) = 0;
        virtual void visit(DotOpNode &node) = 0;
        virtual void visit(MemberDeclListNode &node) = 0;
        virtual void visit(LocalVarsNode &node) = 0;
        virtual void visit(InheritListNode &node) = 0;
        virtual void visit(VisibilityNode &node) = 0;
        virtual void visit(ArrayAccessNode &node) = 0;
        virtual void visit(MemberFuncNode &node) = 0;
        virtual void visit(IntTypeNode &node) = 0;
        virtual void visit(FloatTypeNode &node) = 0;
        virtual void visit(VoidTypeNode &node) = 0;
        virtual void visit(ClassTypeNode &node) = 0;
        virtual void visit(ArrayTypeNode &node) = 0;
};

#endif /* COMPILER_AST_ASTVISITOR_HPP_ */
