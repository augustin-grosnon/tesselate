#ifndef TESSELATE_AST_TEXTASTWRITER_HPP
#define TESSELATE_AST_TEXTASTWRITER_HPP

#include "tesselate/AST/ASTNode.hpp"
#include "tesselate/Utils/IO/FileWriter.hpp"

#include <filesystem>
#include <string_view>

class TextASTWriter
{
public:

    explicit TextASTWriter(const std::filesystem::path& path);
    ~TextASTWriter() = default;
    TextASTWriter(const TextASTWriter&) = delete;
    auto operator=(const TextASTWriter&) -> TextASTWriter& = delete;
    TextASTWriter(TextASTWriter&&) = delete;
    auto operator=(TextASTWriter&&) -> TextASTWriter& = delete;

    void write(ASTNode* root);

private:

    void visit(const ASTNode& node);
    FileWriter output_;
    int depth_{0};

    void writeIndent();
    void writeNode(std::string_view name, std::string_view data = {});
    void visitChildren(const ASTNode& node);
};

#endif // TESSELATE_AST_TEXTASTWRITER_HPP
