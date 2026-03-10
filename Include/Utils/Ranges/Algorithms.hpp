#ifndef COMPILER_UTILS_RANGES_ALGORITHMS_HPP_
#define COMPILER_UTILS_RANGES_ALGORITHMS_HPP_

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <optional>
#include <ranges>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace utils::ranges
{

    template<std::ranges::range R>
    [[nodiscard]] constexpr auto empty(R &&r) -> bool
    {
        return std::ranges::begin(std::forward<R>(r)) == std::ranges::end(std::forward<R>(r));
    }

    template<std::ranges::range R>
    [[nodiscard]] constexpr auto size(R &&r)
    {
        return std::ranges::distance(std::forward<R>(r));
    }

    template<std::ranges::range R, typename T>
    [[nodiscard]] constexpr auto contains(R &&r, const T &value) -> bool
    {
        return std::ranges::find(std::forward<R>(r), value) != std::ranges::end(std::forward<R>(r));
    }

    template<std::ranges::range R, typename Proj, typename T>
    [[nodiscard]] constexpr auto containsBy(R &&r, Proj &&proj, const T &value) -> bool
    {
        return std::ranges::find(std::forward<R>(r), value, std::forward<Proj>(proj)) != std::ranges::end(std::forward<R>(r));
    }

    template<std::ranges::input_range R, typename Pred>
    [[nodiscard]] constexpr auto anyOf(R &&r, Pred &&pred) -> bool
    {
        return std::ranges::any_of(std::forward<R>(r), std::forward<Pred>(pred));
    }

    template<std::ranges::input_range R, typename Pred>
    [[nodiscard]] constexpr auto allOf(R &&r, Pred &&pred) -> bool
    {
        return std::ranges::all_of(std::forward<R>(r), std::forward<Pred>(pred));
    }

    template<std::ranges::input_range R, typename Pred>
    [[nodiscard]] constexpr auto noneOf(R &&r, Pred &&pred) -> bool
    {
        return std::ranges::none_of(std::forward<R>(r), std::forward<Pred>(pred));
    }

    template<std::ranges::input_range R, typename Pred>
    [[nodiscard]] constexpr auto countIf(R &&r, Pred &&pred)
    {
        return std::ranges::count_if(std::forward<R>(r), std::forward<Pred>(pred));
    }

    template<std::ranges::input_range R, typename Pred>
    [[nodiscard]] constexpr auto findFirst(R &&r, Pred pred)
        -> std::optional<std::ranges::range_value_t<std::remove_cvref_t<R>>>
    {
        for (auto &&elem : std::forward<R>(r))
        {
            if (std::invoke(pred, elem)) { return elem; }
        }
        return std::nullopt;
    }

    template<std::ranges::input_range R, typename Proj, typename T>
    [[nodiscard]] constexpr auto findFirstBy(R &&r, Proj proj, const T &value)
        -> std::optional<std::ranges::range_value_t<std::remove_cvref_t<R>>>
    {
        for (auto &&elem : std::forward<R>(r))
        {
            if (std::invoke(proj, elem) == value) { return elem; }
        }
        return std::nullopt;
    }

    template<std::ranges::input_range R>
    [[nodiscard]] constexpr auto firstOrNull(R &&r)
        -> std::optional<std::ranges::range_value_t<std::remove_cvref_t<R>>>
    {
        for (auto &&elem : std::forward<R>(r)) { return elem; }
        return std::nullopt;
    }

    template<std::ranges::input_range R>
    [[nodiscard]] constexpr auto lastOrNull(R &&r)
        -> std::optional<std::ranges::range_value_t<std::remove_cvref_t<R>>>
    {
        std::optional<std::ranges::range_value_t<std::remove_cvref_t<R>>> last;
        for (auto &&elem : std::forward<R>(r)) { last = elem; }
        return last;
    }

    template<std::ranges::input_range R, typename F>
    constexpr void forEach(R &&r, F &&func)
    {
        std::ranges::for_each(std::forward<R>(r), std::forward<F>(func));
    }

    template<std::ranges::input_range R, typename Out>
    constexpr auto copyTo(R &&r, Out out)
    {
        return std::ranges::copy(std::forward<R>(r), out);
    }

    template<std::ranges::forward_range R, typename Comp = std::less<>>
    constexpr void sortInPlace(R &&r, Comp comp = {})
    {
        std::ranges::sort(std::forward<R>(r), comp);
    }

    template<std::ranges::forward_range R, typename Proj, typename Comp = std::less<>>
    constexpr void sortBy(R &&r, Proj &&proj, Comp comp = {})
    {
        std::ranges::sort(std::forward<R>(r), comp, std::forward<Proj>(proj));
    }

    template<std::ranges::input_range R, typename Proj, typename Comp = std::less<>>
    [[nodiscard]] constexpr auto maxBy(R &&r, Proj &&proj, Comp comp = {})
        -> std::optional<std::ranges::range_value_t<std::remove_cvref_t<R>>>
    {
        auto it = std::ranges::max_element(std::forward<R>(r), comp, std::forward<Proj>(proj));
        if (it == std::ranges::end(r)) { return std::nullopt; }
        return *it;
    }

    template<std::ranges::input_range R, typename Proj, typename Comp = std::less<>>
    [[nodiscard]] constexpr auto minBy(R &&r, Proj &&proj, Comp comp = {})
        -> std::optional<std::ranges::range_value_t<std::remove_cvref_t<R>>>
    {
        auto it = std::ranges::min_element(std::forward<R>(r), comp, std::forward<Proj>(proj));
        if (it == std::ranges::end(r)) { return std::nullopt; }
        return *it;
    }

    template<std::ranges::input_range R, typename T, typename BinaryOp>
    [[nodiscard]] constexpr auto fold(R &&r, T init, BinaryOp &&op) -> T
    {
        for (auto &&elem : std::forward<R>(r))
        {
            init = std::invoke(std::forward<BinaryOp>(op), std::move(init), std::forward<decltype(elem)>(elem));
        }
        return init;
    }

    template<std::ranges::input_range R>
    [[nodiscard]] constexpr auto sum(R &&r)
    {
        using value_t = std::ranges::range_value_t<std::remove_cvref_t<R>>;
        value_t total{};
        for (auto &&elem : std::forward<R>(r)) { total += elem; }
        return total;
    }

    template<std::ranges::input_range R, typename Proj>
    [[nodiscard]] constexpr auto sumBy(R &&r, Proj proj)
    {
        using proj_t = std::invoke_result_t<Proj, std::ranges::range_reference_t<R>>;
        proj_t total{};
        for (auto &&elem : std::forward<R>(r)) { total += std::invoke(proj, std::forward<decltype(elem)>(elem)); }
        return total;
    }

    template<std::ranges::input_range R>
    [[nodiscard]] constexpr auto product(R &&r)
    {
        using value_t = std::ranges::range_value_t<std::remove_cvref_t<R>>;
        value_t result{1};
        for (auto &&elem : std::forward<R>(r)) { result *= elem; }
        return result;
    }

    template<std::ranges::input_range R, typename Pred>
    [[nodiscard]] auto partition(R &&r, Pred &&pred)
        -> std::pair<
            std::vector<std::ranges::range_value_t<std::remove_cvref_t<R>>>,
            std::vector<std::ranges::range_value_t<std::remove_cvref_t<R>>>>
    {
        using value_t = std::ranges::range_value_t<std::remove_cvref_t<R>>;
        std::vector<value_t> yes;
        std::vector<value_t> no;
        for (auto &&elem : std::forward<R>(r))
        {
            if (std::invoke(pred, elem)) { yes.push_back(elem); }
            else                          { no.push_back(elem);  }
        }
        return {std::move(yes), std::move(no)};
    }

    template<std::ranges::input_range R1, std::ranges::input_range R2, typename F>
    [[nodiscard]] constexpr auto zipTransform(R1 &&r1, R2 &&r2, F &&fn)
    {
        return std::views::zip_transform(std::forward<F>(fn),
                                         std::forward<R1>(r1),
                                         std::forward<R2>(r2));
    }

    template<std::ranges::input_range R>
    [[nodiscard]] auto frequencies(R &&r)
    {
        using value_t = std::ranges::range_value_t<std::remove_cvref_t<R>>;
        std::unordered_map<value_t, std::size_t> freq;
        for (auto &&elem : std::forward<R>(r)) { ++freq[elem]; }
        return freq;
    }

    template<std::ranges::input_range R, typename Proj>
    [[nodiscard]] auto frequenciesBy(R &&r, Proj &&proj)
    {
        using proj_t = std::invoke_result_t<Proj, std::ranges::range_reference_t<R>>;
        std::unordered_map<proj_t, std::size_t> freq;
        for (auto &&elem : std::forward<R>(r))
        {
            ++freq[std::invoke(std::forward<Proj>(proj), elem)];
        }
        return freq;
    }

    template<std::ranges::input_range R, typename Pred>
    [[nodiscard]] constexpr auto countUnless(R &&r, Pred &&pred)
    {
        return std::ranges::count_if(std::forward<R>(r),
            [p = std::forward<Pred>(pred)](auto &&v) { return !std::invoke(p, v); });
    }

    template<std::ranges::forward_range R, typename Pred>
    [[nodiscard]] constexpr auto isSortedBy(R &&r, Pred &&pred) -> bool
    {
        return std::ranges::is_sorted(std::forward<R>(r), std::forward<Pred>(pred));
    }

    template<std::ranges::input_range R>
    [[nodiscard]] constexpr auto isSorted(R &&r) -> bool
    {
        return std::ranges::is_sorted(std::forward<R>(r));
    }

} /* namespace utils::ranges */

#endif /* COMPILER_UTILS_RANGES_ALGORITHMS_HPP_ */
