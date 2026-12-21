#ifndef TESSELATE_SEMANTIC_SYMBOLFILTERS_HPP
#define TESSELATE_SEMANTIC_SYMBOLFILTERS_HPP

#include "tesselate/Semantic/SymbolTable.hpp"
#include "tesselate/Utils/Str/Str.hpp"

#include <ranges>
#include <string_view>
#include <utility>

namespace sym

{

[[nodiscard]] inline auto ofSymbolKind(
    SymbolKind k
)
{
    return std::views::filter([k](const SymbolEntry* s) -> bool { return s->kind == k; });
}

[[nodiscard]] inline auto ofScopeKind(
    ScopeKind k
)
{
    return std::views::filter([k](const Scope* s) -> bool { return s->kind == k; });
}

[[nodiscard]] inline auto withScopeName(
    std::string_view name
)
{
    return std::views::filter([name](const Scope* s) -> bool { return s->name == name; });
}

inline constexpr auto unqualifiedFunctions =
    std::views::filter([](const FunctionEntry* f) noexcept -> bool {
        return !utils::str::isQualified(f->name);
    });

inline constexpr auto isPrivate = std::views::filter([](const auto* s) noexcept -> bool {
    return s->visibility == Visibility::Private;
});

inline constexpr auto qualifiedFunctionScopes =
    std::views::filter([](const Scope* s) noexcept -> bool {
        return s->kind == ScopeKind::Function && utils::str::isQualified(s->name);
    });

inline constexpr auto unqualifiedFunctionScopes =
    std::views::filter([](const Scope* s) noexcept -> bool {
        return s->kind == ScopeKind::Function && !utils::str::isQualified(s->name);
    });

struct ByNameFn
{
    template <typename T>
    [[nodiscard]] constexpr auto operator()(
        const T* s
    ) const noexcept -> std::string_view
    {
        return s->name;
    }
};

inline constexpr ByNameFn byName{};

} // namespace sym

#endif // TESSELATE_SEMANTIC_SYMBOLFILTERS_HPP
