#ifndef COMPILER_SEMANTIC_SYMBOLFILTERS_HPP_
#define COMPILER_SEMANTIC_SYMBOLFILTERS_HPP_

#include "Semantic/SymbolTable.hpp"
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

    namespace detail
    {
        struct QualifiedScopesFn
            : std::ranges::range_adaptor_closure<QualifiedScopesFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::filter([](const Scope *s) noexcept -> bool
                      { return utils::str::isQualified(s->name); });
            }
        };

        struct UnqualifiedScopesFn
            : std::ranges::range_adaptor_closure<UnqualifiedScopesFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::filter([](const Scope *s) noexcept -> bool
                      { return !utils::str::isQualified(s->name); });
            }
        };

        struct QualifiedFunctionsFn
            : std::ranges::range_adaptor_closure<QualifiedFunctionsFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::filter([](const FunctionEntry *f) noexcept -> bool
                      { return utils::str::isQualified(f->name); });
            }
        };

        struct UnqualifiedFunctionsFn
            : std::ranges::range_adaptor_closure<UnqualifiedFunctionsFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::filter([](const FunctionEntry *f) noexcept -> bool
                      { return !utils::str::isQualified(f->name); });
            }
        };

        struct IsPublicFn
            : std::ranges::range_adaptor_closure<IsPublicFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::filter([](const auto *s) noexcept -> bool
                      { return s->visibility == Visibility::Public; });
            }
        };

        struct IsPrivateFn
            : std::ranges::range_adaptor_closure<IsPrivateFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::filter([](const auto *s) noexcept -> bool
                      { return s->visibility == Visibility::Private; });
            }
        };

        struct FunctionScopesFn
            : std::ranges::range_adaptor_closure<FunctionScopesFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::filter([](const Scope *s) noexcept -> bool
                      { return s->kind == ScopeKind::Function; });
            }
        };

        struct ClassScopesFn
            : std::ranges::range_adaptor_closure<ClassScopesFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::filter([](const Scope *s) noexcept -> bool
                      { return s->kind == ScopeKind::Class; });
            }
        };

        struct ToNameFn
            : std::ranges::range_adaptor_closure<ToNameFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::transform([](const auto *s) noexcept -> std::string_view
                      { return s->name; });
            }
        };

        struct ToScopeInnerWidthFn
            : std::ranges::range_adaptor_closure<ToScopeInnerWidthFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::transform(
                          [](std::pair<const Scope *, int (*)(const Scope &)> p) noexcept -> int
                          { return p.second(*p.first); });
            }
        };

        struct QualifiedFunctionScopesFn
            : std::ranges::range_adaptor_closure<QualifiedFunctionScopesFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::filter([](const Scope *s) noexcept -> bool
                      { return s->kind == ScopeKind::Function && utils::str::isQualified(s->name); });
            }
        };

        struct UnqualifiedFunctionScopesFn
            : std::ranges::range_adaptor_closure<UnqualifiedFunctionScopesFn>
        {
            template<std::ranges::viewable_range R>
            [[nodiscard]] constexpr auto operator()(R &&r) const noexcept
            {
                return std::forward<R>(r)
                    | std::views::filter([](const Scope *s) noexcept -> bool
                      { return s->kind == ScopeKind::Function && !utils::str::isQualified(s->name); });
            }
        };

        struct ByNameFn
        {
            template<typename T>
            [[nodiscard]] constexpr auto operator()(const T *s) const noexcept -> std::string_view
            {
                return s->name;
            }
        };
    } /* namespace detail */

    inline constexpr detail::QualifiedScopesFn           qualifiedScopes{};
    inline constexpr detail::UnqualifiedScopesFn         unqualifiedScopes{};
    inline constexpr detail::QualifiedFunctionsFn        qualifiedFunctions{};
    inline constexpr detail::UnqualifiedFunctionsFn      unqualifiedFunctions{};
    inline constexpr detail::IsPublicFn                  isPublic{};
    inline constexpr detail::IsPrivateFn                 isPrivate{};
    inline constexpr detail::FunctionScopesFn            functionScopes{};
    inline constexpr detail::ClassScopesFn               classScopes{};
    inline constexpr detail::ToNameFn                    toName{};
    inline constexpr detail::ToScopeInnerWidthFn         toScopeInnerWidth{};
    inline constexpr detail::QualifiedFunctionScopesFn   qualifiedFunctionScopes{};
    inline constexpr detail::UnqualifiedFunctionScopesFn unqualifiedFunctionScopes{};
    inline constexpr detail::ByNameFn                    byName{};

} /* namespace sym */

#endif /* COMPILER_SEMANTIC_SYMBOLFILTERS_HPP_ */
