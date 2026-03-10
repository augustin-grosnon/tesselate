#include "AST/ASTNode.hpp"
#include "AST/ASTWriter.hpp"
#include "Utils/Ranges/Filters.hpp"
#include "Utils/Str/Str.hpp"
#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <ranges>
#include <string_view>

TextASTWriter::TextASTWriter(const std::filesystem::path &path)
    : output_(path), depth_(0)
{
}

void TextASTWriter::write(ASTNode *root)
{
    if ((root != nullptr) && output_)
    {
        root->accept(*this);
    }
}

void TextASTWriter::writeIndent()
{
    std::ranges::for_each(std::views::repeat(std::string_view{"| "}, depth_), [&](auto sv) -> auto { output_ << sv; });
}

void TextASTWriter::writeNode(std::string_view name, std::string_view data)
{
    writeIndent();
    output_ << name;
    std::ranges::for_each(std::views::iota(std::ssize(name), static_cast<ptrdiff_t>(indentSize_)), [&](auto) -> auto { output_ << ' '; });
    if (!data.empty())
    {
        output_ << "| " << data;
    }
    output_ << '\n';
}

void TextASTWriter::visitChildren(ASTNode &node)
{
    ++depth_;
    for (auto *child : node.getChildren() | utils::ranges::nonNull)
    {
        child->accept(*this);
    }
    --depth_;
}

void TextASTWriter::visit(ASTNode &node)
{
    writeNode(node.getName(), node.getData());
    visitChildren(node);
}

DotASTWriter::DotASTWriter(const std::filesystem::path &path)
    : output_(path), nodeId_(0)
{
}

void DotASTWriter::write(ASTNode *root)
{
    if ((root != nullptr) && output_)
    {
        writeHeader();
        root->accept(*this);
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

void DotASTWriter::appendEscaped(std::string_view text)
{
    utils::str::appendEscaped(output_, text, utils::str::EscapeMode::DotLabel);
}

auto DotASTWriter::writeNode(std::string_view name, std::string_view data) -> int
{
    int currentId = nodeId_++;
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

void DotASTWriter::writeEdge(int parent, int child)
{
    output_ << static_cast<size_t>(parent);
    output_.append('-', '>');
    output_ << static_cast<size_t>(child);
    output_.append(';', '\n');
}

void DotASTWriter::writeEmptyList(int parent)
{
    nodeId_++;
    output_ << "none" << static_cast<size_t>(parent) << "[shape=point];\n"
            << static_cast<size_t>(parent) << "->none" << static_cast<size_t>(parent);
    output_.append(';', '\n');
}

void DotASTWriter::visitChildren(ASTNode &node, int parentId)
{
    const auto children = node.getChildren();

    if (children.empty() && (node.getType() == ASTNodeType::DimList || node.getType() == ASTNodeType::FParamList || node.getType() == ASTNodeType::AParams || node.getType() == ASTNodeType::ClassList || node.getType() == ASTNodeType::FuncDefList || node.getType() == ASTNodeType::InherList || node.getType() == ASTNodeType::IndexList))
    {
        writeEmptyList(parentId);
        return;
    }

    for (auto *child : children | utils::ranges::nonNull)
    {
        int oldNodeId = nodeId_;
        child->accept(*this);
        writeEdge(parentId, oldNodeId);
    }
}

void DotASTWriter::visit(ASTNode &node)
{
    int identifier = writeNode(node.getName(), node.getData());
    visitChildren(node, identifier);
}

JsonASTWriter::JsonASTWriter(const std::filesystem::path &path)
    : output_(path), depth_(0), isFirstChild_(true)
{
}

void JsonASTWriter::write(ASTNode *root)
{
    if ((root != nullptr) && output_)
    {
        root->accept(*this);
        output_ << '\n';
    }
}

void JsonASTWriter::writeIndent()
{
    std::ranges::for_each(std::views::repeat(std::string_view{"  "}, depth_), [&](auto sv) -> auto { output_ << sv; });
}

void JsonASTWriter::appendJsonEscaped(std::string_view str)
{
    utils::str::appendJsonEscaped(output_, str);
}

void JsonASTWriter::writeNodeStart(std::string_view name, std::string_view data)
{
    writeIndent();
    output_ << "{\n";
    ++depth_;

    writeIndent();
    output_ << R"("type": ")" << name << '"';

    if (!data.empty())
    {
        output_ << ",\n";
        writeIndent();
        output_ << R"("data": ")";
        appendJsonEscaped(data);
        output_ << '"';
    }
}

void JsonASTWriter::writeNodeStart(std::string_view name, std::string_view data, size_t line, size_t column)
{
    writeIndent();
    output_ << "{\n";
    ++depth_;

    writeIndent();
    output_ << R"("type": ")" << name << '"';

    if (!data.empty())
    {
        output_ << ",\n";
        writeIndent();
        output_ << R"("data": ")";
        appendJsonEscaped(data);
        output_ << '"';
    }

    if (line > 0)
    {
        output_ << ",\n";
        writeIndent();
        output_ << "\"line\": " << line;
    }

    if (column > 0)
    {
        output_ << ",\n";
        writeIndent();
        output_ << "\"column\": " << column;
    }
}

void JsonASTWriter::writeNodeEnd()
{
    output_ << '\n';
    --depth_;
    writeIndent();
    output_ << '}';
}

void JsonASTWriter::visitChildren(ASTNode &node)
{
    auto nonNullChildrens = node.getChildren() | utils::ranges::nonNull;

    if (std::ranges::empty(nonNullChildrens))
    {
        return;
    }

    output_ << ",\n";
    writeIndent();
    output_ << "\"children\": [\n";
    ++depth_;

    bool first = true;
    for (auto *child : nonNullChildrens)
    {
        if (!first)
        {
            output_ << ",\n";
        }
        first = false;
        child->accept(*this);
    }

    output_ << '\n';
    --depth_;
    writeIndent();
    output_ << ']';
}

void JsonASTWriter::visit(ASTNode &node)
{
    writeNodeStart(node.getName(), node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}
