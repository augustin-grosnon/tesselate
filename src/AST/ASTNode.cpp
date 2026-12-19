#include "tesselate/AST/ASTNode.hpp"

#include "tesselate/Memory/Arena.hpp"

#include <cstddef>
#include <string_view>

ASTNode::ASTNode(
    ASTNodeType type, Arena& arena
)
    : type_(type)
    , children_(arena.resource())
    , arena_(arena)
{
}

auto ASTNode::addChild(
    ASTNode* child
) -> ASTNode*
{
    if (child != nullptr) [[likely]]
    {
        children_.push_back(child);
    }
    return this;
}

auto ASTNode::withData(
    std::string_view data
) -> ASTNode*
{
    setData(data);
    return this;
}

void ASTNode::setData(
    std::string_view data
)
{
    data_ = data;
}

auto ASTNode::setLocation(
    size_t line, size_t column
) -> ASTNode*
{
    line_ = line;
    column_ = column;
    return this;
}

auto ASTNode::findFirstChild(
    ASTNodeType type
) const noexcept -> ASTNode*
{
    for (ASTNode* child : children_)
    {
        if (child != nullptr && child->getType() == type)
        {
            return child;
        }
    }
    return nullptr;
}
