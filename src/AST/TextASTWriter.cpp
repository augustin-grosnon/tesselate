#include "tesselate/AST/TextASTWriter.hpp"

#include "tesselate/AST/ASTNode.hpp"
#include "tesselate/Frontend/SourceMap.hpp"
#include "tesselate/Utils/Ranges/Filters.hpp"

#include <algorithm>
#include <filesystem>
#include <ranges>
#include <string_view>

TextASTWriter::TextASTWriter(
    const std::filesystem::path& path
)
    : output_(path)

{
}

void TextASTWriter::write(
    ASTNode* root
)
{
    if ((root != nullptr) && output_)
    {
        visit(*root);
    }
}

void TextASTWriter::writeIndent()
{
    std::ranges::for_each(std::views::repeat(std::string_view{"| "}, depth_), [&](auto sv) -> auto {
        output_ << sv;
    });
}

void TextASTWriter::writeNode(
    const ASTNode& node
)
{
    writeIndent();
    output_ << node.getName();
    if (!node.getData().empty())
    {
        output_ << "| " << node.getData();
    }
    if (node.getLine() > 0 && !isImportedLine(node.getLine()))
    {
        output_ << " @" << node.getLine() << ':' << node.getColumn();
    }
    output_ << '\n';
}

void TextASTWriter::visitChildren(
    const ASTNode& node
)
{
    ++depth_;
    for (auto* child : node.getChildren() | utils::ranges::nonNull)
    {
        visit(*child);
    }
    --depth_;
}

void TextASTWriter::visit(
    const ASTNode& node
)
{
    writeNode(node);
    visitChildren(node);
}
