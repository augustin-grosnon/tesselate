#ifndef COMPILER_AST_ASTFILTERS_HPP_
#define COMPILER_AST_ASTFILTERS_HPP_

#include "AST/ASTNode.hpp"
#include "Utils/Ranges/Filters.hpp"
#include "Utils/Ranges/Transforms.hpp"
#include "Utils/Str/Str.hpp"
#include <cstddef>
#include <ranges>
#include <span>
#include <string_view>

namespace ast
{
    [[nodiscard]] inline auto ofNodeType(ASTNodeType t)
    {
        return std::views::filter([t](const ASTNode *n) -> bool
        {
            return n->getType() == t;
        });
    }

    [[nodiscard]] inline auto withData(std::string_view sv)
    {
        return std::views::filter([sv](const ASTNode *n) -> bool
        {
            return n->getData() == sv;
        });
    }

    inline constexpr auto withNonEmptyData =
        std::views::filter([](const ASTNode *n) -> bool
        {
            return !n->getData().empty();
        });

    inline constexpr auto withNonEmptyChildren =
        std::views::filter([](const ASTNode *n) -> bool
        {
            return !n->getChildren().empty();
        });

    inline constexpr auto nodeData =
        std::views::transform([](const ASTNode *n) -> std::string_view
        {
            return n->getData();
        });

    inline constexpr auto nodeLine =
        std::views::transform([](const ASTNode *n) -> std::size_t
        {
            return n->getLine();
        });

    inline constexpr auto nodeColumn =
        std::views::transform([](const ASTNode *n) -> std::size_t
        {
            return n->getColumn();
        });

    inline constexpr auto nodeType =
        std::views::transform([](const ASTNode *n) -> ASTNodeType
        {
            return n->getType();
        });

    inline constexpr auto dimValue =
        std::views::transform([](const ASTNode *n) -> int
        {
            const std::string_view d = n->getData();
            return d.empty() ? 0 : utils::str::parseUInt(d);
        });

    [[nodiscard]] inline auto childrenOf(const ASTNode &node)
    {
        return node.getChildren() | utils::ranges::nonNull;
    }

    [[nodiscard]] inline auto childrenOf(ASTNode &node)
    {
        return node.getChildren() | utils::ranges::nonNull;
    }

    [[nodiscard]] inline auto childrenOfType(const ASTNode &node, ASTNodeType t)
    {
        return childrenOf(node) | ofNodeType(t);
    }

    [[nodiscard]] inline auto childrenOfType(ASTNode &node, ASTNodeType t)
    {
        return childrenOf(node) | ofNodeType(t);
    }

    [[nodiscard]] inline auto childrenWithData(const ASTNode &node, std::string_view sv)
    {
        return childrenOf(node) | withData(sv);
    }

    [[nodiscard]] inline auto childrenWithData(ASTNode &node, std::string_view sv)
    {
        return childrenOf(node) | withData(sv);
    }

    [[nodiscard]] inline auto childDataOf(const ASTNode &node, ASTNodeType t)
    {
        return childrenOfType(node, t) | nodeData | utils::ranges::nonEmptyStr;
    }

} /* namespace ast */

#endif /* COMPILER_AST_ASTFILTERS_HPP_ */
