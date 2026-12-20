#include "tesselate/AST/JsonASTWriter.hpp"

#include "tesselate/AST/ASTNode.hpp"
#include "tesselate/Utils/Ranges/Filters.hpp"
#include "tesselate/Utils/Str/Str.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <ranges>
#include <string_view>

JsonASTWriter::JsonASTWriter(
    const std::filesystem::path& path
)
    : output_(path)

{
}

void JsonASTWriter::write(
    ASTNode* root
)
{
    if ((root != nullptr) && output_)
    {
        root->accept(*this);
        output_ << '\n';
    }
}

void JsonASTWriter::writeIndent()
{
    std::ranges::for_each(std::views::repeat(std::string_view{"  "}, depth_), [&](auto sv) -> auto {
        output_ << sv;
    });
}

void JsonASTWriter::appendJsonEscaped(
    std::string_view str
)
{
    utils::str::appendJsonEscaped(output_, str);
}

void JsonASTWriter::writeNodeStart(
    std::string_view name, std::string_view data
)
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

void JsonASTWriter::writeNodeStart(
    std::string_view name, std::string_view data, size_t line, size_t column
)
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

void JsonASTWriter::visitChildren(
    ASTNode& node
)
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
    for (auto* child : nonNullChildrens)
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

void JsonASTWriter::writeNodeMetadata(
    const ASTNode& node
)
{
    auto writeStringField = [&](std::string_view key, std::string_view value) -> void {
        if (value.empty())
        {
            return;
        }

        output_ << ",\n";
        writeIndent();
        output_ << '"' << key << R"(": ")";
        appendJsonEscaped(value);
        output_ << '"';
    };

    switch (node.getType())
    {
    case ASTNodeType::AddOp:
        writeStringField("addOpKind", enumName(node.getAddOp()));
        break;
    case ASTNodeType::MultOp:
        writeStringField("multOpKind", enumName(node.getMultOp()));
        break;
    case ASTNodeType::LogicOp:
        writeStringField("logicOpKind", enumName(node.getLogicOp()));
        break;
    case ASTNodeType::RelOp:
        writeStringField("relOpKind", enumName(node.getRelOp()));
        break;
    case ASTNodeType::Sign:
        writeStringField("signKind", enumName(node.getSign()));
        break;
    case ASTNodeType::Type:
        writeStringField("typeKind", enumName(node.getTypeKind()));
        break;
    case ASTNodeType::MembDecl:
        writeStringField("visibilityKind", enumName(node.getVisibility()));
        break;
    default:
        break;
    }
}

void JsonASTWriter::visit(
    ASTNode& node
)
{
    writeNodeStart(node.getName(), node.getData(), node.getLine(), node.getColumn());
    writeNodeMetadata(node);
    visitChildren(node);
    writeNodeEnd();
}
