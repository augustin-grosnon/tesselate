#ifndef COMPILER_AST_ASTVISITOR_HPP_
#define COMPILER_AST_ASTVISITOR_HPP_

class ASTNode;
class ProgNode;
class ClassListNode;
class ClassDeclNode;
class FuncDefListNode;
class FuncDefNode;
class FuncDeclNode;
class ScopeSpecNode;
class FParamListNode;
class FParamNode;
class AParamsNode;
class StatBlockNode;
class VarDeclNode;
class TypeNode;
class IdNode;
class DimListNode;
class DimNode;
class AssignStatNode;
class IfStatNode;
class WhileStatNode;
class GetStatNode;
class PutStatNode;
class ReturnStatNode;
class FCallNode;
class AddOpNode;
class MultOpNode;
class RelExprNode;
class RelOpNode;
class NotNode;
class SignNode;
class IntLitNode;
class FloatLitNode;
class IndexListNode;
class DotNode;
class MembListNode;
class MembDeclNode;
class InherListNode;
class DataMemberNode;

class ASTVisitor
{
    public:
        ASTVisitor()                                      = default;
        virtual ~ASTVisitor()                             = default;
        ASTVisitor(const ASTVisitor&)                     = delete;
        auto operator=(const ASTVisitor&) -> ASTVisitor & = delete;
        ASTVisitor(ASTVisitor&&)                          = delete;
        auto operator=(ASTVisitor&&) -> ASTVisitor &      = delete;

        virtual void visit(ASTNode         &node);
        virtual void visit(ProgNode        &node);
        virtual void visit(ClassListNode   &node);
        virtual void visit(ClassDeclNode   &node);
        virtual void visit(FuncDefListNode &node);
        virtual void visit(FuncDefNode     &node);
        virtual void visit(FuncDeclNode    &node);
        virtual void visit(ScopeSpecNode   &node);
        virtual void visit(FParamListNode  &node);
        virtual void visit(FParamNode      &node);
        virtual void visit(AParamsNode     &node);
        virtual void visit(StatBlockNode   &node);
        virtual void visit(VarDeclNode     &node);
        virtual void visit(TypeNode        &node);
        virtual void visit(IdNode          &node);
        virtual void visit(DimListNode     &node);
        virtual void visit(DimNode         &node);
        virtual void visit(AssignStatNode  &node);
        virtual void visit(IfStatNode      &node);
        virtual void visit(WhileStatNode   &node);
        virtual void visit(GetStatNode     &node);
        virtual void visit(PutStatNode     &node);
        virtual void visit(ReturnStatNode  &node);
        virtual void visit(FCallNode       &node);
        virtual void visit(AddOpNode       &node);
        virtual void visit(MultOpNode      &node);
        virtual void visit(RelExprNode     &node);
        virtual void visit(RelOpNode       &node);
        virtual void visit(NotNode         &node);
        virtual void visit(SignNode        &node);
        virtual void visit(IntLitNode      &node);
        virtual void visit(FloatLitNode    &node);
        virtual void visit(IndexListNode   &node);
        virtual void visit(DotNode         &node);
        virtual void visit(MembListNode    &node);
        virtual void visit(MembDeclNode    &node);
        virtual void visit(InherListNode   &node);
        virtual void visit(DataMemberNode  &node);
};

#endif /* COMPILER_AST_ASTVISITOR_HPP_ */
