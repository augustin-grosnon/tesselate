#ifndef TESSELATE_UTILS_RANGES_ALGORITHMS_HPP
#define TESSELATE_UTILS_RANGES_ALGORITHMS_HPP

#include <algorithm>
#include <cstddef>
#include <functional>
#include <optional>
#include <ranges>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace utils::ranges

{

template <std::ranges::input_range R, typename Pred>
[[nodiscard]] constexpr auto findFirst(
    R&& r, Pred pred
) -> std::optional<std::ranges::range_value_t<std::remove_cvref_t<R>>>
{
    for (auto&& elem : std::forward<R>(r))
    {
        if (std::invoke(pred, elem))
        {
            return elem;
        }
    }
    return std::nullopt;
}

template <std::ranges::input_range R>
[[nodiscard]] constexpr auto firstOrNull(
    R&& r
) -> std::optional<std::ranges::range_value_t<std::remove_cvref_t<R>>>
{
    for (auto&& elem : std::forward<R>(r))
    {
        return elem;
    }
    return std::nullopt;
}

template <std::ranges::input_range R>
[[nodiscard]] constexpr auto product(
    R&& r
)
{
    using Value = std::ranges::range_value_t<std::remove_cvref_t<R>>;
    Value result{1};
    for (auto&& elem : std::forward<R>(r))
    {
        result *= elem;
    }
    return result;
}

} // namespace utils::ranges

#endif // TESSELATE_UTILS_RANGES_ALGORITHMS_HPP
