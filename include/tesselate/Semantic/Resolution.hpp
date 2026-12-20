#ifndef TESSELATE_SEMANTIC_RESOLUTION_HPP
#define TESSELATE_SEMANTIC_RESOLUTION_HPP

#include "tesselate/AST/ASTNode.hpp"

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

struct ResolvedType
{
    std::string_view name;
    std::vector<int> dimensions;
};

struct Resolution
{
    std::unordered_map<const ASTNode*, std::string> calls;
    std::unordered_map<const ASTNode*, std::string> fields;
    std::unordered_map<const ASTNode*, ResolvedType> types;
};

#endif // TESSELATE_SEMANTIC_RESOLUTION_HPP
