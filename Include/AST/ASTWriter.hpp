#ifndef COMPILER_AST_ASTWRITER_HPP_
#define COMPILER_AST_ASTWRITER_HPP_

#include "ASTVisitor.hpp"
#include "ASTNode.hpp"
#include <fstream>
#include <string>

class TextASTWriter : public ASTVisitor
{
    public:
        TextASTWriter(const std::string &filename);
        ~TextASTWriter();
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
        DotASTWriter(const std::string &filename);
        ~DotASTWriter();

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

    private:
        std::ofstream output_;
        int nodeId_;

        void writeHeader();
        void writeFooter();
        int writeNode(const std::string &name, const std::string &data = "");
        void writeEdge(int parent, int child);
        void writeEmptyList(int parent);
        void visitChildren(ASTNode &node, int parentId);
        static std::string escapeLabel(const std::string &text);
};

class JsonASTWriter : public ASTVisitor
{
    public:
        JsonASTWriter(const std::string &filename);
        ~JsonASTWriter();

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

    private:
        std::ofstream output_;
        int depth_;
        bool isFirstChild_;

        void writeIndent();
        void writeNodeStart(const std::string &name, const std::string &data = "");
        void writeNodeEnd();
        void visitChildren(ASTNode &node);
        static std::string escapeJsonString(const std::string &str);
};

#endif /* COMPILER_AST_ASTWRITER_HPP_ */
