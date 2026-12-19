#ifndef COMPILER_AST_JSONASTWRITER_HPP_
#define COMPILER_AST_JSONASTWRITER_HPP_

#include "AST/ASTNode.hpp"
#include "AST/ASTVisitor.hpp"
#include "Utils/IO/FileWriter.hpp"
#include <cstddef>
#include <filesystem>
#include <string_view>

class JsonASTWriter : public ASTVisitor
{
    public:
        explicit JsonASTWriter(const std::filesystem::path &path);
        ~JsonASTWriter() override                               = default;
        JsonASTWriter(const JsonASTWriter&)                     = delete;
        auto operator=(const JsonASTWriter&) -> JsonASTWriter & = delete;
        JsonASTWriter(JsonASTWriter&&)                          = delete;
        auto operator=(JsonASTWriter&&) -> JsonASTWriter &      = delete;

        void write(ASTNode *root);

        void visit(ASTNode &node) override;

    private:
        FileWriter output_;
        int depth_;
        [[maybe_unused]] bool isFirstChild_;

        void writeIndent();
        void writeNodeStart(std::string_view name, std::string_view data = {});
        void writeNodeStart(std::string_view name, std::string_view data, size_t line, size_t column);
        void writeNodeEnd();
        void visitChildren(ASTNode &node);
        void appendJsonEscaped(std::string_view str);
        void writeNodeMetadata(const ASTNode &node);
};

#endif /* COMPILER_AST_JSONASTWRITER_HPP_ */
