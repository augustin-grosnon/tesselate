#ifndef COMPILER_AST_ASTFILTERS_HPP_
#define COMPILER_AST_ASTFILTERS_HPP_

#include "AST/ASTNode.hpp"
#include "Utils/Ranges/Filters.hpp"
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

    namespace detail
    {
        struct WithNonEmptyDataFn
            : std::ranges::range_adaptor_closure<WithNonEmptyDataFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::filter([](const ASTNode *n) noexcept -> bool
                      { return !n->getData().empty(); });
            }
        };

        struct WithNonEmptyChildrenFn
            : std::ranges::range_adaptor_closure<WithNonEmptyChildrenFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::filter([](const ASTNode *n) noexcept -> bool
                      { return !n->getChildren().empty(); });
            }
        };

        struct NodeDataFn
            : std::ranges::range_adaptor_closure<NodeDataFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::transform([](const ASTNode *n) noexcept -> std::string_view
                      { return n->getData(); });
            }
        };

        struct NodeLineFn
            : std::ranges::range_adaptor_closure<NodeLineFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::transform([](const ASTNode *n) noexcept -> std::size_t
                      { return n->getLine(); });
            }
        };

        struct NodeColumnFn
            : std::ranges::range_adaptor_closure<NodeColumnFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::transform([](const ASTNode *n) noexcept -> std::size_t
                      { return n->getColumn(); });
            }
        };

        struct NodeTypeFn
            : std::ranges::range_adaptor_closure<NodeTypeFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::transform([](const ASTNode *n) noexcept -> ASTNodeType
                      { return n->getType(); });
            }
        };

        struct DimValueFn
            : std::ranges::range_adaptor_closure<DimValueFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::transform([](const ASTNode *n) noexcept -> int
                      {
                          const std::string_view d = n->getData();
                          return d.empty() ? 0 : utils::str::parseUInt(d);
                      });
            }
        };
    } /* namespace detail */

    inline constexpr detail::WithNonEmptyDataFn     withNonEmptyData{};
    inline constexpr detail::WithNonEmptyChildrenFn withNonEmptyChildren{};
    inline constexpr detail::NodeDataFn             nodeData{};
    inline constexpr detail::NodeLineFn             nodeLine{};
    inline constexpr detail::NodeColumnFn           nodeColumn{};
    inline constexpr detail::NodeTypeFn             nodeType{};
    inline constexpr detail::DimValueFn             dimValue{};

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
