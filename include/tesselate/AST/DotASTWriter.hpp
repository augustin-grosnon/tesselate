#ifndef TESSELATE_AST_DOTASTWRITER_HPP
#define TESSELATE_AST_DOTASTWRITER_HPP

#include "tesselate/AST/ASTNode.hpp"
#include "tesselate/AST/ASTVisitor.hpp"
#include "tesselate/Utils/IO/FileWriter.hpp"

#include <filesystem>
#include <string_view>

class DotASTWriter : public ASTVisitor
{
public:

    explicit DotASTWriter(const std::filesystem::path& path);
    ~DotASTWriter() override = default;
    DotASTWriter(const DotASTWriter&) = delete;
    auto operator=(const DotASTWriter&) -> DotASTWriter& = delete;
    DotASTWriter(DotASTWriter&&) = delete;
    auto operator=(DotASTWriter&&) -> DotASTWriter& = delete;

    void write(ASTNode* root);

    void visit(ASTNode& node) override;

private:

    FileWriter output_;
    int nodeId_{0};

    void writeHeader();
    void writeFooter();
    [[nodiscard]] auto writeNode(std::string_view name, std::string_view data = {}) -> int;
    void writeEdge(int parent, int child);
    void writeEmptyList(int parent);
    void visitChildren(ASTNode& node, int parentId);
    void appendEscaped(std::string_view text);

    static constexpr std::string_view escapedChars_ = "<>{}|\"\\";
};

#endif // TESSELATE_AST_DOTASTWRITER_HPP
