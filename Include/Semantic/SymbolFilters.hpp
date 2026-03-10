#ifndef COMPILER_SEMANTIC_SYMBOLFILTERS_HPP_
#define COMPILER_SEMANTIC_SYMBOLFILTERS_HPP_

#include "Semantic/SymbolTable.hpp"
#include "Utils/Ranges/Adaptors.hpp"
#include "Utils/Str/Str.hpp"
#include <ranges>
#include <string_view>
#include <utility>

namespace sym
{
    [[nodiscard]] inline auto ofSymbolKind(SymbolKind k)
    {
        return std::views::filter([k](const SymbolEntry *s) -> bool
        {
            return s->kind == k;
        });
    }

    [[nodiscard]] inline auto ofScopeKind(ScopeKind k)
    {
        return std::views::filter([k](const Scope *s) -> bool
        {
            return s->kind == k;
        });
    }

    [[nodiscard]] inline auto withName(std::string_view name)
    {
        return std::views::filter([name](const auto *s) -> bool
        {
            return s->name == name;
        });
    }

    [[nodiscard]] inline auto withScopeName(std::string_view name)
    {
        return std::views::filter([name](const Scope *s) -> bool
        {
            return s->name == name;
        });
    }

    // TODO: fix all warnings (might be removing the check, but need to ensure this is not an actual issue first)

    inline constexpr auto qualifiedScopes =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        -> auto {
            return std::forward<R>(r)
                | std::views::filter([](const Scope *s) noexcept -> bool
                  { return utils::str::isQualified(s->name); });
        });

    inline constexpr auto unqualifiedScopes =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        -> auto {
            return std::forward<R>(r)
                | std::views::filter([](const Scope *s) noexcept -> bool
                  { return !utils::str::isQualified(s->name); });
        });

    inline constexpr auto qualifiedFunctions =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        -> auto {
            return std::forward<R>(r)
                | std::views::filter([](const FunctionEntry *f) noexcept -> bool
                  { return utils::str::isQualified(f->name); });
        });

    inline constexpr auto unqualifiedFunctions =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        -> auto {
            return std::forward<R>(r)
                | std::views::filter([](const FunctionEntry *f) noexcept -> bool
                  { return !utils::str::isQualified(f->name); });
        });

    inline constexpr auto isPublic =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        -> auto {
            return std::forward<R>(r)
                | std::views::filter([](const auto *s) noexcept -> bool
                  { return s->visibility == Visibility::Public; });
        });

    inline constexpr auto isPrivate =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        -> auto {
            return std::forward<R>(r)
                | std::views::filter([](const auto *s) noexcept -> bool
                  { return s->visibility == Visibility::Private; });
        });

    inline constexpr auto functionScopes =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        -> auto {
            return std::forward<R>(r)
                | std::views::filter([](const Scope *s) noexcept -> bool
                  { return s->kind == ScopeKind::Function; });
        });

    inline constexpr auto classScopes =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        -> auto {
            return std::forward<R>(r)
                | std::views::filter([](const Scope *s) noexcept -> bool
                  { return s->kind == ScopeKind::Class; });
        });

    inline constexpr auto toName =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        -> auto {
            return std::forward<R>(r)
                | std::views::transform([](const auto *s) noexcept -> std::string_view
                  { return s->name; });
        });

    inline constexpr auto toScopeInnerWidth =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        -> auto {
            return std::forward<R>(r)
                | std::views::transform(
                      [](std::pair<const Scope *, int (*)(const Scope &)> p) noexcept -> int
                      { return p.second(*p.first); });
        });

    inline constexpr auto qualifiedFunctionScopes =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        -> auto {
            return std::forward<R>(r)
                | std::views::filter([](const Scope *s) noexcept -> bool
                  { return s->kind == ScopeKind::Function && utils::str::isQualified(s->name); });
        });

    inline constexpr auto unqualifiedFunctionScopes =
        utils::ranges::makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r) noexcept
        -> auto {
            return std::forward<R>(r)
                | std::views::filter([](const Scope *s) noexcept -> bool
                  { return s->kind == ScopeKind::Function && !utils::str::isQualified(s->name); });
        });

    struct ByNameFn
    {
        template<typename T>
        [[nodiscard]] constexpr auto operator()(const T *s) const noexcept -> std::string_view
        {
            return s->name;
        }
    };

    inline constexpr ByNameFn byName{};

} /* namespace sym */

#endif /* COMPILER_SEMANTIC_SYMBOLFILTERS_HPP_ */
