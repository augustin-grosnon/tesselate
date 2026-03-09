#include "AST/ASTNode.hpp"
#include "AST/ASTWriter.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <iterator>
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
    std::ranges::for_each(std::views::repeat(std::string_view{"| "}, depth_), [&](auto sv) -> auto { output_.append(sv); });
}

void TextASTWriter::writeNode(std::string_view name, std::string_view data)
{
    writeIndent();
    output_.append(name);
    std::ranges::for_each(std::views::iota(std::ssize(name), static_cast<ptrdiff_t>(indentSize_)), [&](auto) -> auto { output_.append(' '); });
    if (!data.empty())
    {
        output_.append("| ");
        output_.append(data);
    }
    output_.append('\n');
}

void TextASTWriter::visitChildren(ASTNode &node)
{
    ++depth_;
    for (auto *child : node.getChildren() | std::views::filter([](ASTNode *n) -> bool { return n != nullptr; })) // TODO: extract filtering to cleanup this part and related parts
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
    output_.append("digraph AST {\n");
    output_.append("node [shape=record];\n");
    output_.append(" node [fontname=Sans];");
    output_.append("charset=\"UTF-8\" splines=true splines=spline rankdir =LR\n");
}

void DotASTWriter::writeFooter()
{
    output_.append("}\n");
}

void DotASTWriter::appendEscaped(std::string_view text)
{
    for (char chr : text)
    {
        if (chr == '<' || chr == '>' || chr == '{' || chr == '}' || chr == '|' || chr == '"' || chr == '\\')
        {
            output_.append('\\');
        }
        output_.append(chr);
    }
}

auto DotASTWriter::writeNode(std::string_view name, std::string_view data) -> int
{
    int currentId = nodeId_++;
    output_.appendInt(static_cast<size_t>(currentId));
    output_.append("[label=\"");
    appendEscaped(name);
    if (!data.empty())
    {
        output_.append(" | ");
        appendEscaped(data);
    }
    output_.append("\"];\n");
    return currentId;
}

void DotASTWriter::writeEdge(int parent, int child)
{
    output_.appendInt(static_cast<size_t>(parent));
    output_.append('-', '>');
    output_.appendInt(static_cast<size_t>(child));
    output_.append(';', '\n');
}

void DotASTWriter::writeEmptyList(int parent)
{
    nodeId_++;
    output_.append("none");
    output_.appendInt(static_cast<size_t>(parent));
    output_.append("[shape=point];\n");
    output_.appendInt(static_cast<size_t>(parent));
    output_.append("->none");
    output_.appendInt(static_cast<size_t>(parent));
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

    for (auto *child : children | std::views::filter([](ASTNode *n) -> bool { return n != nullptr; }))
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
        output_.append('\n');
    }
}

void JsonASTWriter::writeIndent()
{
    std::ranges::for_each(std::views::repeat(std::string_view{"  "}, depth_), [&](auto sv) -> auto { output_.append(sv); });
}

void JsonASTWriter::appendJsonEscaped(std::string_view str)
{
    for (char chr : str)
    {
        switch (chr)
        {
            case '"':
                output_.append('\\');
                output_.append('"');
                break;
            case '\\':
                output_.append('\\');
                output_.append('\\');
                break;
            case '\b':
                output_.append('\\');
                output_.append('b');
                break;
            case '\f':
                output_.append('\\');
                output_.append('f');
                break;
            case '\n':
                output_.append('\\');
                output_.append('n');
                break;
            case '\r':
                output_.append('\\');
                output_.append('r');
                break;
            case '\t':
                output_.append('\\');
                output_.append('t');
                break;
            default:
                const auto uchr = static_cast<unsigned char>(chr);
                if (uchr < 0x20)
                {
                    std::array<char, 7> buf{};
                    const int n = std::snprintf(buf.data(), sizeof(buf), "\\u%04x", uchr);
                    output_.append(std::string_view{buf.data(), static_cast<size_t>(n)});
                }
                else
                {
                    output_.append(chr);
                }
                break;
        }
    }
}

void JsonASTWriter::writeNodeStart(std::string_view name, std::string_view data)
{
    writeIndent();
    output_.append("{\n", 2);
    ++depth_;

    writeIndent();
    output_.append(R"("type": ")", 9);
    output_.append(name.data(), name.size());
    output_.append('"');

    if (!data.empty())
    {
        output_.append(",\n", 2);
        writeIndent();
        output_.append(R"("data": ")", 9);
        appendJsonEscaped(data);
        output_.append('"');
    }
}

void JsonASTWriter::writeNodeStart(std::string_view name, std::string_view data, size_t line, size_t column)
{
    writeIndent();
    output_.append("{\n", 2);
    ++depth_;

    writeIndent();
    output_.append(R"("type": ")", 9);
    output_.append(name.data(), name.size());
    output_.append('"');

    if (!data.empty())
    {
        output_.append(",\n", 2);
        writeIndent();
        output_.append(R"("data": ")", 9);
        appendJsonEscaped(data);
        output_.append('"');
    }

    if (line > 0)
    {
        output_.append(",\n", 2);
        writeIndent();
        output_.append("\"line\": ", 8);
        output_.appendInt(line);
    }

    if (column > 0)
    {
        output_.append(",\n", 2);
        writeIndent();
        output_.append("\"column\": ", 10);
        output_.appendInt(column);
    }
}

void JsonASTWriter::writeNodeEnd()
{
    output_.append('\n');
    --depth_;
    writeIndent();
    output_.append('}');
}

void JsonASTWriter::visitChildren(ASTNode &node)
{
    auto nonNull = node.getChildren() | std::views::filter([](ASTNode *n) -> bool { return n != nullptr; }); // TODO: add helper to be smarter on the filtering and use it everywhere appropriate

    if (std::ranges::empty(nonNull))
    {
        return;
    }

    output_.append(",\n", 2);
    writeIndent();
    output_.append("\"children\": [\n", 14);
    ++depth_;

    bool first = true;
    for (auto *child : nonNull)
    {
        if (!first)
        {
            output_.append(",\n", 2);
        }
        first = false;
        child->accept(*this);
    }

    output_.append('\n');
    --depth_;
    writeIndent();
    output_.append(']');
}

void JsonASTWriter::visit(ASTNode &node)
{
    writeNodeStart(node.getName(), node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}
