#ifndef COMPILER_UTILS_RANGES_COLLECTORS_HPP_
#define COMPILER_UTILS_RANGES_COLLECTORS_HPP_

#include "Concepts.hpp"
#include "Filters.hpp"
#include <algorithm>
#include <concepts>
#include <functional>
#include <ranges>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace utils::ranges
{

    template<PairRange R>
    [[nodiscard]] auto collectSortedPairs(R &&range)
    {
        using ref_t    = std::ranges::range_reference_t<std::remove_cvref_t<R>>;
        using first_t  = std::remove_cvref_t<std::tuple_element_t<0, ref_t>>;
        using second_t = std::remove_cvref_t<std::tuple_element_t<1, ref_t>>;
        using value_t  = std::pair<first_t, second_t>;

        std::vector<value_t> result;
        for (auto &&pair : range)
        {
            if (std::get<1>(pair) != nullptr)
            {
                result.emplace_back(std::get<0>(pair), std::get<1>(pair));
            }
        }
        std::ranges::sort(result, {}, [](const auto &p) { return std::get<0>(p); });
        return result;
    }

    template<std::ranges::input_range R, typename Pred>
        requires std::predicate<Pred, std::ranges::range_reference_t<R>>
    [[nodiscard]] auto collectIf(R &&range, Pred &&pred)
    {
        using value_t = std::ranges::range_value_t<std::remove_cvref_t<R>>;
        std::vector<value_t> result;
        for (auto &&elem : range)
        {
            if (std::invoke(std::forward<Pred>(pred), elem))
            {
                result.emplace_back(std::forward<decltype(elem)>(elem));
            }
        }
        return result;
    }

    template<std::ranges::input_range R, typename Pred, typename Proj, typename Comp = std::less<>>
        requires std::predicate<Pred, std::ranges::range_reference_t<R>>
    [[nodiscard]] auto collectSortedIf(R &&range, Pred &&pred, Proj &&proj, Comp comp = {})
    {
        auto result = collectIf(std::forward<R>(range), std::forward<Pred>(pred));
        std::ranges::sort(result, comp, std::forward<Proj>(proj));
        return result;
    }

    template<std::ranges::input_range R, typename Proj, typename Comp = std::less<>>
    [[nodiscard]] auto collectSortedBy(R &&range, Proj &&proj, Comp comp = {})
    {
        using value_t = std::ranges::range_value_t<std::remove_cvref_t<R>>;
        auto result = std::forward<R>(range) | std::ranges::to<std::vector<value_t>>();
        std::ranges::sort(result, comp, std::forward<Proj>(proj));
        return result;
    }

    template<std::ranges::input_range R>
    [[nodiscard]] auto collectNonNull(R &&range)
    {
        using ptr_t = std::ranges::range_value_t<std::remove_cvref_t<R>>;
        std::vector<ptr_t> result;
        for (auto &&ptr : range)
        {
            if (ptr != nullptr)
            {
                result.push_back(std::forward<decltype(ptr)>(ptr));
            }
        }
        return result;
    }

} /* namespace utils::ranges */

#endif /* COMPILER_UTILS_RANGES_COLLECTORS_HPP_ */
