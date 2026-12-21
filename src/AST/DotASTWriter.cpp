#include "tesselate/AST/DotASTWriter.hpp"

#include "tesselate/AST/ASTNode.hpp"
#include "tesselate/Utils/Ranges/Filters.hpp"

#include <cstddef>
#include <filesystem>
#include <string_view>

DotASTWriter::DotASTWriter(
    const std::filesystem::path& path
)
    : output_(path)

{
}

void DotASTWriter::write(
    ASTNode* root
)
{
    if ((root != nullptr) && output_)
    {
        writeHeader();
        visit(*root);
        writeFooter();
    }
}

void DotASTWriter::writeHeader()
{
    output_ << "digraph AST {\n"
            << "node [shape=record];\n"
            << " node [fontname=Sans];"
            << "charset=\"UTF-8\" splines=true splines=spline rankdir =LR\n";
}

void DotASTWriter::writeFooter()
{
    output_ << "}\n";
}

void DotASTWriter::appendEscaped(
    std::string_view text
)
{
    for (const char c : text)
    {
        if (std::string_view{"<>{}|\"\\"}.contains(c))
        {
            output_.append('\\', c);
        }
        else
        {
            output_.append(c);
        }
    }
}

auto DotASTWriter::writeNode(
    std::string_view name, std::string_view data
) -> int
{
    const int currentId = nodeId_++;
    output_ << static_cast<size_t>(currentId) << "[label=\"";
    appendEscaped(name);
    if (!data.empty())
    {
        output_ << " | ";
        appendEscaped(data);
    }
    output_ << "\"];\n";
    return currentId;
}

void DotASTWriter::writeEdge(
    int parent, int child
)
{
    output_ << static_cast<size_t>(parent);
    output_.append('-', '>');
    output_ << static_cast<size_t>(child);
    output_.append(';', '\n');
}

void DotASTWriter::writeEmptyList(
    int parent
)
{
    nodeId_++;
    output_ << "none" << static_cast<size_t>(parent) << "[shape=point];\n"
            << static_cast<size_t>(parent) << "->none" << static_cast<size_t>(parent);
    output_.append(';', '\n');
}

void DotASTWriter::visitChildren(
    const ASTNode& node, int parentId
)
{
    const auto children = node.getChildren();

    if (children.empty() &&
        (node.getType() == ASTNodeType::DimList || node.getType() == ASTNodeType::FParamList ||
         node.getType() == ASTNodeType::AParams || node.getType() == ASTNodeType::ClassList ||
         node.getType() == ASTNodeType::FuncDefList || node.getType() == ASTNodeType::InherList ||
         node.getType() == ASTNodeType::IndexList))
    {
        writeEmptyList(parentId);
        return;
    }

    for (auto* child : children | utils::ranges::nonNull)
    {
        const int oldNodeId = nodeId_;
        visit(*child);
        writeEdge(parentId, oldNodeId);
    }
}

void DotASTWriter::visit(
    const ASTNode& node
)
{
    const int identifier = writeNode(node.getName(), node.getData());
    visitChildren(node, identifier);
}
