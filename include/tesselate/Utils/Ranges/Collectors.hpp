#ifndef TESSELATE_UTILS_RANGES_COLLECTORS_HPP
#define TESSELATE_UTILS_RANGES_COLLECTORS_HPP

#include "tesselate/Utils/Ranges/Concepts.hpp"

#include <algorithm>
#include <concepts>
#include <functional>
#include <ranges>
#include <tuple>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

namespace utils::ranges

{

template <std::ranges::input_range R>
[[nodiscard]] auto toVector(
    R&& r
)
{
    using Value = std::ranges::range_value_t<std::remove_cvref_t<R>>;
    std::vector<Value> result;
    for (auto&& elem : std::forward<R>(r))
    {
        result.push_back(std::forward<decltype(elem)>(elem));
    }
    return result;
}

template <std::ranges::input_range R, typename Proj, typename Comp = std::less<>>
[[nodiscard]] auto toSortedVectorBy(
    R&& r, Proj&& proj, Comp comp = {}
)
{
    auto result = toVector(std::forward<R>(r));
    std::ranges::sort(result, comp, std::forward<Proj>(proj));
    return result;
}

template <PairRange R>
[[nodiscard]] auto collectSortedPairs(
    R&& range
)
{
    using Reference = std::ranges::range_reference_t<std::remove_cvref_t<R>>;
    using First = std::remove_cvref_t<std::tuple_element_t<0, std::remove_cvref_t<Reference>>>;
    using Second = std::remove_cvref_t<std::tuple_element_t<1, std::remove_cvref_t<Reference>>>;
    using Value = std::pair<First, Second>;

    std::vector<Value> result;
    for (auto&& p : std::forward<R>(range))
    {
        if (std::get<1>(p) != nullptr)
        {
            result.emplace_back(std::get<0>(p), std::get<1>(p));
        }
    }

    std::ranges::sort(result, {}, [](const auto& p) -> decltype(auto) { return std::get<0>(p); });
    return result;
}

template <std::ranges::input_range R, typename Pred>
    requires std::predicate<Pred, std::ranges::range_reference_t<R>>
[[nodiscard]] auto collectIf(
    R&& range, Pred&& pred
)
{
    using Value = std::ranges::range_value_t<std::remove_cvref_t<R>>;
    return std::forward<R>(range) | std::views::filter(std::forward<Pred>(pred)) |
           std::ranges::to<std::vector<Value>>();
}

} // namespace utils::ranges

#endif // TESSELATE_UTILS_RANGES_COLLECTORS_HPP
