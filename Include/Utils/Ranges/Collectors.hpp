#ifndef COMPILER_UTILS_RANGES_COLLECTORS_HPP_
#define COMPILER_UTILS_RANGES_COLLECTORS_HPP_

#include "Concepts.hpp"
#include "Filters.hpp"
#include "Transforms.hpp"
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

    template<std::ranges::input_range R>
    [[nodiscard]] auto toVector(R &&r)
    {
        using value_t = std::ranges::range_value_t<std::remove_cvref_t<R>>;
        std::vector<value_t> result;
        for (auto &&elem : std::forward<R>(r)) { result.push_back(std::forward<decltype(elem)>(elem)); }
        return result;
    }

    template<std::ranges::input_range R>
    [[nodiscard]] auto toSortedVector(R &&r)
    {
        auto result = toVector(std::forward<R>(r));
        std::ranges::sort(result);
        return result;
    }

    template<std::ranges::input_range R, typename Proj, typename Comp = std::less<>>
    [[nodiscard]] auto toSortedVectorBy(R &&r, Proj &&proj, Comp comp = {})
    {
        auto result = toVector(std::forward<R>(r));
        std::ranges::sort(result, comp, std::forward<Proj>(proj));
        return result;
    }

    template<Hashable V, std::ranges::input_range R>
        requires std::same_as<std::ranges::range_value_t<std::remove_cvref_t<R>>, V>
    [[nodiscard]] auto toSet(R &&r) -> std::unordered_set<V>
    {
        std::unordered_set<V> result;
        for (auto &&elem : std::forward<R>(r)) { result.insert(std::forward<decltype(elem)>(elem)); }
        return result;
    }

    template<PairRange R>
    [[nodiscard]] auto collectSortedPairs(R &&range)
    {
        using ref_t    = std::ranges::range_reference_t<std::remove_cvref_t<R>>;
        using first_t  = std::remove_cvref_t<std::tuple_element_t<0, std::remove_cvref_t<ref_t>>>;
        using second_t = std::remove_cvref_t<std::tuple_element_t<1, std::remove_cvref_t<ref_t>>>;
        using value_t  = std::pair<first_t, second_t>;

        auto result = std::forward<R>(range)
            | std::views::filter([](const auto &p) -> auto { return std::get<1>(p) != nullptr; })
            | std::views::transform([](auto &&p) -> value_t { return {std::get<0>(p), std::get<1>(p)}; })
            | std::ranges::to<std::vector<value_t>>();

        std::ranges::sort(result, {}, [](const auto &p) -> decltype(auto) { return std::get<0>(p); });
        return result;
    }

    template<std::ranges::input_range R, typename Pred>
        requires std::predicate<Pred, std::ranges::range_reference_t<R>>
    [[nodiscard]] auto collectIf(R &&range, Pred &&pred)
    {
        using value_t = std::ranges::range_value_t<std::remove_cvref_t<R>>;
        return std::forward<R>(range)
            | std::views::filter(std::forward<Pred>(pred))
            | std::ranges::to<std::vector<value_t>>();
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
        auto result = toVector(std::forward<R>(range));
        std::ranges::sort(result, comp, std::forward<Proj>(proj));
        return result;
    }

    template<RangeOfPointers R>
    [[nodiscard]] auto collectNonNull(R &&range)
    {
        using ptr_t = std::ranges::range_value_t<std::remove_cvref_t<R>>;
        return std::forward<R>(range)
            | nonNull
            | std::ranges::to<std::vector<ptr_t>>();
    }

    template<RangeOfPointers R>
    [[nodiscard]] auto collectNonNullDeref(R &&range)
    {
        using elem_t = std::remove_pointer_t<std::ranges::range_value_t<std::remove_cvref_t<R>>>;
        return std::forward<R>(range)
            | nonNull
            | deref
            | std::ranges::to<std::vector<std::reference_wrapper<elem_t>>>();
    }

    template<std::ranges::input_range R, typename F>
    [[nodiscard]] auto transformToVector(R &&range, F &&fn)
    {
        using result_t = std::invoke_result_t<F, std::ranges::range_reference_t<R>>;
        return std::forward<R>(range)
            | std::views::transform(std::forward<F>(fn))
            | std::ranges::to<std::vector<result_t>>();
    }

    template<std::ranges::input_range R, typename F, typename Proj, typename Comp = std::less<>>
    [[nodiscard]] auto transformSortedBy(R &&range, F &&fn, Proj &&proj, Comp comp = {})
    {
        auto result = transformToVector(std::forward<R>(range), std::forward<F>(fn));
        std::ranges::sort(result, comp, std::forward<Proj>(proj));
        return result;
    }

} /* namespace utils::ranges */

#endif /* COMPILER_UTILS_RANGES_COLLECTORS_HPP_ */
