#include "tesselate/AST/TextASTWriter.hpp"

#include "tesselate/AST/ASTNode.hpp"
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
        root->accept(*this);
    }
}

void TextASTWriter::writeIndent()
{
    std::ranges::for_each(std::views::repeat(std::string_view{"| "}, depth_), [&](auto sv) -> auto {
        output_ << sv;
    });
}

void TextASTWriter::writeNode(
    std::string_view name, std::string_view data
)
{
    writeIndent();
    output_ << name;
    if (!data.empty())
    {
        output_ << "| " << data;
    }
    output_ << '\n';
}

void TextASTWriter::visitChildren(
    ASTNode& node
)
{
    ++depth_;
    for (auto* child : node.getChildren() | utils::ranges::nonNull)
    {
        child->accept(*this);
    }
    --depth_;
}

void TextASTWriter::visit(
    ASTNode& node
)
{
    writeNode(node.getName(), node.getData());
    visitChildren(node);
}
