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

[[nodiscard]] inline auto withName(
    std::string_view name
)
{
    return std::views::filter([name](const auto* s) -> bool { return s->name == name; });
}

[[nodiscard]] inline auto withScopeName(
    std::string_view name
)
{
    return std::views::filter([name](const Scope* s) -> bool { return s->name == name; });
}

inline constexpr auto qualifiedScopes = std::views::filter([](const Scope* s) noexcept -> bool {
    return utils::str::isQualified(s->name);
});

inline constexpr auto unqualifiedScopes = std::views::filter([](const Scope* s) noexcept -> bool {
    return !utils::str::isQualified(s->name);
});

inline constexpr auto qualifiedFunctions =
    std::views::filter([](const FunctionEntry* f) noexcept -> bool {
        return utils::str::isQualified(f->name);
    });

inline constexpr auto unqualifiedFunctions =
    std::views::filter([](const FunctionEntry* f) noexcept -> bool {
        return !utils::str::isQualified(f->name);
    });

inline constexpr auto isPublic = std::views::filter([](const auto* s) noexcept -> bool {
    return s->visibility == Visibility::Public;
});

inline constexpr auto isPrivate = std::views::filter([](const auto* s) noexcept -> bool {
    return s->visibility == Visibility::Private;
});

inline constexpr auto functionScopes = std::views::filter([](const Scope* s) noexcept -> bool {
    return s->kind == ScopeKind::Function;
});

inline constexpr auto classScopes =
    std::views::filter([](const Scope* s) noexcept -> bool { return s->kind == ScopeKind::Class; });

inline constexpr auto toName =
    std::views::transform([](const auto* s) noexcept -> std::string_view { return s->name; });

inline constexpr auto toScopeInnerWidth =
    std::views::transform([](std::pair<const Scope*, int (*)(const Scope&)> p) noexcept -> int {
        return p.second(*p.first);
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
