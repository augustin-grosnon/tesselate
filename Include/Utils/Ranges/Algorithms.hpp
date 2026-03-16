#ifndef COMPILER_UTILS_RANGES_ALGORITHMS_HPP_
#define COMPILER_UTILS_RANGES_ALGORITHMS_HPP_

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
            if (std::invoke(std::forward<Pred>(pred), elem))
            {
                yes.push_back(elem);
            }
            else
            {
                no.push_back(elem);
            }
        }
        return {std::move(yes), std::move(no)};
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
} /* namespace utils::ranges */

// TODO: use accross the codebase and expand with more algorithms as needed

#endif /* COMPILER_UTILS_RANGES_ALGORITHMS_HPP_ */
