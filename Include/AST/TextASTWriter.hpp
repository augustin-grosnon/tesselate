#ifndef COMPILER_AST_TEXTASTWRITER_HPP_
#define COMPILER_AST_TEXTASTWRITER_HPP_

#include "AST/ASTNode.hpp"
#include "AST/ASTVisitor.hpp"
#include "Utils/IO/FileWriter.hpp"
#include <filesystem>
#include <string_view>

class TextASTWriter : public ASTVisitor
{
    public:
        explicit TextASTWriter(const std::filesystem::path &path);
        ~TextASTWriter() override                               = default;
        TextASTWriter(const TextASTWriter&)                     = delete;
        auto operator=(const TextASTWriter&) -> TextASTWriter & = delete;
        TextASTWriter(TextASTWriter&&)                          = delete;
        auto operator=(TextASTWriter&&) -> TextASTWriter &      = delete;

        void write(ASTNode *root);

        void visit(ASTNode &node) override;

    private:
        FileWriter output_;
        int depth_;

        void writeIndent();
        void writeNode(std::string_view name, std::string_view data = {});
        void visitChildren(ASTNode &node);

        static constexpr int indentSize_ = 14;
};

#endif /* COMPILER_AST_TEXTASTWRITER_HPP_ */
