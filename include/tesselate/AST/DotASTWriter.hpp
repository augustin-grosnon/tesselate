#ifndef TESSELATE_AST_DOTASTWRITER_HPP
#define TESSELATE_AST_DOTASTWRITER_HPP

#include "tesselate/AST/ASTNode.hpp"
#include "tesselate/Utils/IO/FileWriter.hpp"

#include <filesystem>
#include <string_view>

class DotASTWriter
{
public:

    explicit DotASTWriter(const std::filesystem::path& path);
    ~DotASTWriter() = default;
    DotASTWriter(const DotASTWriter&) = delete;
    auto operator=(const DotASTWriter&) -> DotASTWriter& = delete;
    DotASTWriter(DotASTWriter&&) = delete;
    auto operator=(DotASTWriter&&) -> DotASTWriter& = delete;

    void write(ASTNode* root);

private:

    void visit(const ASTNode& node);
    FileWriter output_;
    int nodeId_{0};

    void writeHeader();
    void writeFooter();
    [[nodiscard]] auto writeNode(std::string_view name, std::string_view data = {}) -> int;
    void writeEdge(int parent, int child);
    void writeEmptyList(int parent);
    void visitChildren(const ASTNode& node, int parentId);
    void appendEscaped(std::string_view text);
};

#endif // TESSELATE_AST_DOTASTWRITER_HPP
