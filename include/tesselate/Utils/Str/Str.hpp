#ifndef TESSELATE_UTILS_STR_STR_HPP
#define TESSELATE_UTILS_STR_STR_HPP

#include "tesselate/Utils/Ranges/Concepts.hpp"

#include <concepts>
#include <cstddef>
#include <functional>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace utils::str

{

inline void appendDimensions(
    std::string& out, std::span<const int> dims
)
{
    for (const int dim : dims)
    {
        out += '[';
        if (dim > 0)
        {
            out += std::to_string(dim);
        }
        out += ']';
    }
}

[[nodiscard]] inline auto withDimensions(
    std::string_view base, std::span<const int> dims
) -> std::string
{
    std::string result{base};
    appendDimensions(result, dims);
    return result;
}

template <ranges::WriterLike W>
void padWrite(
    W& out, std::string_view text, int width
)
{
    out.append(text);
    const int pad = width - static_cast<int>(text.size());
    for (int i = 0; i < pad; ++i)
    {
        out.append(' ');
    }
}

template <ranges::WriterLike W>
void writePadded(
    W& out, std::string_view text, int width
)
{
    padWrite(out, text, width);
}

[[nodiscard]] constexpr auto trimLeft(
    std::string_view sv
) noexcept -> std::string_view
{
    const auto pos = sv.find_first_not_of(" \t\n\r");
    return (pos == std::string_view::npos) ? std::string_view{} : sv.substr(pos);
}

[[nodiscard]] constexpr auto trimRight(
    std::string_view sv
) noexcept -> std::string_view
{
    const auto pos = sv.find_last_not_of(" \t\n\r");
    return (pos == std::string_view::npos) ? std::string_view{} : sv.substr(0, pos + 1);
}

[[nodiscard]] constexpr auto trim(
    std::string_view sv
) noexcept -> std::string_view
{
    return trimRight(trimLeft(sv));
}

[[nodiscard]] inline auto qualifiedName(
    std::string_view scope, std::string_view member
) -> std::string
{
    std::string result;
    result.reserve(scope.size() + 1 + member.size());
    result += scope;
    result += '.';
    result += member;
    return result;
}

[[nodiscard]] constexpr auto parseUInt(
    std::string_view sv
) noexcept -> int
{
    int val = 0;
    for (const char c : sv)
    {
        if (c >= '0' && c <= '9')
        {
            val = (val * 10) + (c - '0');
        }
    }
    return val;
}

[[nodiscard]] constexpr auto isQualified(
    std::string_view name
) noexcept -> bool
{
    return name.contains('.');
}

[[nodiscard]] constexpr auto splitQualified(
    std::string_view name
) noexcept -> std::optional<std::pair<std::string_view, std::string_view>>
{
    const auto pos = name.find('.');
    if (pos == std::string_view::npos)
    {
        return std::nullopt;
    }
    return std::pair{name.substr(0, pos), name.substr(pos + 1)};
}

template <std::ranges::input_range R, typename Proj>
    requires std::invocable<Proj, std::ranges::range_reference_t<R>>
[[nodiscard]] inline auto joinBy(
    R&& range, std::string_view sep, Proj proj
) -> std::string
{
    std::string result;
    bool first = true;
    for (auto&& elem : std::forward<R>(range))
    {
        if (!first)
        {
            result += sep;
        }
        first = false;
        result += std::string_view{std::invoke(proj, std::forward<decltype(elem)>(elem))};
    }
    return result;
}

[[nodiscard]] constexpr auto after(
    std::string_view sv, std::string_view prefix
) noexcept -> std::string_view
{
    return sv.starts_with(prefix) ? sv.substr(prefix.size()) : sv;
}

[[nodiscard]] constexpr auto before(
    std::string_view sv, std::string_view suffix
) noexcept -> std::string_view
{
    return sv.ends_with(suffix) ? sv.substr(0, sv.size() - suffix.size()) : sv;
}

[[nodiscard]] constexpr auto contains(
    std::string_view sv, std::string_view sub
) noexcept -> bool
{
    return sv.contains(sub);
}

[[nodiscard]] inline auto repeat(
    std::string_view sv, std::size_t n
) -> std::string
{
    std::string result;
    result.reserve(sv.size() * n);
    for (std::size_t i = 0; i < n; ++i)
    {
        result += sv;
    }
    return result;
}

} // namespace utils::str

#endif // TESSELATE_UTILS_STR_STR_HPP
