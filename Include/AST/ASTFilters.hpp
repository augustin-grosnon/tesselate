#ifndef COMPILER_AST_ASTFILTERS_HPP_
#define COMPILER_AST_ASTFILTERS_HPP_

#include "AST/ASTNode.hpp"
#include "Utils/Ranges/Adaptors.hpp"
#include "Utils/Ranges/Filters.hpp"
#include "Utils/Str/Str.hpp"
#include <cstddef>
#include <ranges>
#include <span>
#include <string_view>

// TODO: add more filters in other places if useful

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
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        {
            return std::forward<R>(r)
                | std::views::filter([](const ASTNode *n) noexcept -> bool
                  { return !n->getData().empty(); });
        });

    inline constexpr auto withNonEmptyChildren =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        {
            return std::forward<R>(r)
                | std::views::filter([](const ASTNode *n) noexcept -> bool
                  { return !n->getChildren().empty(); });
        });

    inline constexpr auto nodeData =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        {
            return std::forward<R>(r)
                | std::views::transform([](const ASTNode *n) noexcept -> std::string_view
                  { return n->getData(); });
        });

    inline constexpr auto nodeLine =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        {
            return std::forward<R>(r)
                | std::views::transform([](const ASTNode *n) noexcept -> std::size_t
                  { return n->getLine(); });
        });

    inline constexpr auto nodeColumn =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        {
            return std::forward<R>(r)
                | std::views::transform([](const ASTNode *n) noexcept -> std::size_t
                  { return n->getColumn(); });
        });

    inline constexpr auto nodeType =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        {
            return std::forward<R>(r)
                | std::views::transform([](const ASTNode *n) noexcept -> ASTNodeType
                  { return n->getType(); });
        });

    inline constexpr auto dimValue =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        {
            return std::forward<R>(r)
                | std::views::transform([](const ASTNode *n) noexcept -> int
                  {
                      const std::string_view d = n->getData();
                      return d.empty() ? 0 : utils::str::parseUInt(d);
                  });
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
