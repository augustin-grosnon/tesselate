#include "tesselate/AST/ASTNode.hpp"

#include "tesselate/Memory/Arena.hpp"

#include <cstddef>

ASTNode::ASTNode(
    ASTNodeType type, Arena& arena
)
    : type_(type)
    , children_(arena.resource())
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
