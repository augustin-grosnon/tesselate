#ifndef COMPILER_AST_ASTWRITER_HPP_
#define COMPILER_AST_ASTWRITER_HPP_

#include "ASTVisitor.hpp"
#include "ASTNode.hpp"
#include <cstddef>
#include <fstream>
#include <string>

class TextASTWriter : public ASTVisitor
{
    public:
        explicit TextASTWriter(const std::string &filename);
        ~TextASTWriter() override;
        TextASTWriter(const TextASTWriter&) = delete;
        auto operator=(const TextASTWriter&) -> TextASTWriter & = delete;
        TextASTWriter(TextASTWriter&&) = delete;
        auto operator=(TextASTWriter&&) -> TextASTWriter & = delete;

        void write(ASTNode *root);

        void visit(ProgNode &node) override;
        void visit(ClassListNode &node) override;
        void visit(ClassNode &node) override;
        void visit(FuncDefListNode &node) override;
        void visit(FuncDefNode &node) override;
        void visit(ParamListNode &node) override;
        void visit(StatBlockNode &node) override;
        void visit(VarDeclNode &node) override;
        void visit(TypeNode &node) override;
        void visit(IdNode &node) override;
        void visit(DimListNode &node) override;
        void visit(DimNode &node) override;
        void visit(AssignStatNode &node) override;
        void visit(IfStatNode &node) override;
        void visit(WhileStatNode &node) override;
        void visit(ReadStatNode &node) override;
        void visit(WriteStatNode &node) override;
        void visit(ReturnStatNode &node) override;
        void visit(FuncCallNode &node) override;
        void visit(AddOpNode &node) override;
        void visit(MultOpNode &node) override;
        void visit(RelOpNode &node) override;
        void visit(NotOpNode &node) override;
        void visit(IntLitNode &node) override;
        void visit(FloatLitNode &node) override;
        void visit(StringLitNode &node) override;
        void visit(IndexListNode &node) override;
        void visit(DotOpNode &node) override;
        void visit(DataMemberNode &node) override;
        void visit(MemberDeclListNode &node) override;
        void visit(LocalVarsNode &node) override;
        void visit(InheritListNode &node) override;
        void visit(VisibilityNode &node) override;
        void visit(ArrayAccessNode &node) override;
        void visit(ScopeResolutionNode &node) override;
        void visit(MemberFuncDeclNode &node) override;
        void visit(FreeFuncNode &node) override;
        void visit(MemberFuncNode &node) override;
        void visit(FuncHeadNode &node) override;
        void visit(FuncBodyNode &node) override;
        void visit(FuncParamNode &node) override;
        void visit(IntTypeNode &node) override;
        void visit(FloatTypeNode &node) override;
        void visit(VoidTypeNode &node) override;
        void visit(ClassTypeNode &node) override;
        void visit(ArrayTypeNode &node) override;
        void visit(FuncSignatureNode &node) override;
        void visit(MemberVarNode &node) override;
        void visit(LocalVarNode &node) override;

    private:
        std::ofstream output_;
        int depth_;

        void writeIndent();
        void writeNode(const std::string &name, const std::string &data = "");
        void visitChildren(ASTNode &node);

        static const int indentSize_ = 14;
};

class DotASTWriter : public ASTVisitor
{
    public:
        explicit DotASTWriter(const std::string &filename);
        ~DotASTWriter() override;
        DotASTWriter(const DotASTWriter&) = delete;
        auto operator=(const DotASTWriter&) -> DotASTWriter & = delete;
        DotASTWriter(DotASTWriter&&) = delete;
        auto operator=(DotASTWriter&&) -> DotASTWriter & = delete;

        void write(ASTNode *root);

        void visit(ProgNode &node) override;
        void visit(ClassListNode &node) override;
        void visit(ClassNode &node) override;
        void visit(FuncDefListNode &node) override;
        void visit(FuncDefNode &node) override;
        void visit(ParamListNode &node) override;
        void visit(StatBlockNode &node) override;
        void visit(VarDeclNode &node) override;
        void visit(TypeNode &node) override;
        void visit(IdNode &node) override;
        void visit(DimListNode &node) override;
        void visit(DimNode &node) override;
        void visit(AssignStatNode &node) override;
        void visit(IfStatNode &node) override;
        void visit(WhileStatNode &node) override;
        void visit(ReadStatNode &node) override;
        void visit(WriteStatNode &node) override;
        void visit(ReturnStatNode &node) override;
        void visit(FuncCallNode &node) override;
        void visit(AddOpNode &node) override;
        void visit(MultOpNode &node) override;
        void visit(RelOpNode &node) override;
        void visit(NotOpNode &node) override;
        void visit(IntLitNode &node) override;
        void visit(FloatLitNode &node) override;
        void visit(StringLitNode &node) override;
        void visit(IndexListNode &node) override;
        void visit(DotOpNode &node) override;
        void visit(DataMemberNode &node) override;
        void visit(MemberDeclListNode &node) override;
        void visit(LocalVarsNode &node) override;
        void visit(InheritListNode &node) override;
        void visit(VisibilityNode &node) override;
        void visit(ArrayAccessNode &node) override;
        void visit(ScopeResolutionNode &node) override;
        void visit(MemberFuncDeclNode &node) override;
        void visit(FreeFuncNode &node) override;
        void visit(MemberFuncNode &node) override;
        void visit(FuncHeadNode &node) override;
        void visit(FuncBodyNode &node) override;
        void visit(FuncParamNode &node) override;
        void visit(IntTypeNode &node) override;
        void visit(FloatTypeNode &node) override;
        void visit(VoidTypeNode &node) override;
        void visit(ClassTypeNode &node) override;
        void visit(ArrayTypeNode &node) override;
        void visit(FuncSignatureNode &node) override;
        void visit(MemberVarNode &node) override;
        void visit(LocalVarNode &node) override;

    private:
        std::ofstream output_;
        int nodeId_;

        void writeHeader();
        void writeFooter();
        auto writeNode(const std::string &name, const std::string &data = "") -> int;
        void writeEdge(int parent, int child);
        void writeEmptyList(int parent);
        void visitChildren(ASTNode &node, int parentId);
        static auto escapeLabel(const std::string &text) -> std::string;
};

class JsonASTWriter : public ASTVisitor
{
    public:
        explicit JsonASTWriter(const std::string &filename);
        ~JsonASTWriter() override;
        JsonASTWriter(const JsonASTWriter&) = delete;
        auto operator=(const JsonASTWriter&) -> JsonASTWriter & = delete;
        JsonASTWriter(JsonASTWriter&&) = delete;
        auto operator=(JsonASTWriter&&) -> JsonASTWriter & = delete;

        void write(ASTNode *root);

        void visit(ProgNode &node) override;
        void visit(ClassListNode &node) override;
        void visit(ClassNode &node) override;
        void visit(FuncDefListNode &node) override;
        void visit(FuncDefNode &node) override;
        void visit(ParamListNode &node) override;
        void visit(StatBlockNode &node) override;
        void visit(VarDeclNode &node) override;
        void visit(TypeNode &node) override;
        void visit(IdNode &node) override;
        void visit(DimListNode &node) override;
        void visit(DimNode &node) override;
        void visit(AssignStatNode &node) override;
        void visit(IfStatNode &node) override;
        void visit(WhileStatNode &node) override;
        void visit(ReadStatNode &node) override;
        void visit(WriteStatNode &node) override;
        void visit(ReturnStatNode &node) override;
        void visit(FuncCallNode &node) override;
        void visit(AddOpNode &node) override;
        void visit(MultOpNode &node) override;
        void visit(RelOpNode &node) override;
        void visit(NotOpNode &node) override;
        void visit(IntLitNode &node) override;
        void visit(FloatLitNode &node) override;
        void visit(StringLitNode &node) override;
        void visit(IndexListNode &node) override;
        void visit(DotOpNode &node) override;
        void visit(DataMemberNode &node) override;
        void visit(MemberDeclListNode &node) override;
        void visit(LocalVarsNode &node) override;
        void visit(InheritListNode &node) override;
        void visit(VisibilityNode &node) override;
        void visit(ArrayAccessNode &node) override;
        void visit(ScopeResolutionNode &node) override;
        void visit(MemberFuncDeclNode &node) override;
        void visit(FreeFuncNode &node) override;
        void visit(MemberFuncNode &node) override;
        void visit(FuncHeadNode &node) override;
        void visit(FuncBodyNode &node) override;
        void visit(FuncParamNode &node) override;
        void visit(IntTypeNode &node) override;
        void visit(FloatTypeNode &node) override;
        void visit(VoidTypeNode &node) override;
        void visit(ClassTypeNode &node) override;
        void visit(ArrayTypeNode &node) override;
        void visit(FuncSignatureNode &node) override;
        void visit(MemberVarNode &node) override;
        void visit(LocalVarNode &node) override;

    private:
        std::ofstream output_;
        int depth_;
        bool isFirstChild_;

        void writeIndent();
        void writeNodeStart(const std::string &name, const std::string &data = "");
        void writeNodeStart(const std::string &name, const std::string &data, size_t line, size_t column);
        void writeNodeEnd();
        void visitChildren(ASTNode &node);
        static auto escapeJsonString(const std::string &str) -> std::string;
};

#endif /* COMPILER_AST_ASTWRITER_HPP_ */
