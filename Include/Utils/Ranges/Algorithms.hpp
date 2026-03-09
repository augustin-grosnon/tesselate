#ifndef COMPILER_UTILS_RANGES_ALGORITHMS_HPP_
#define COMPILER_UTILS_RANGES_ALGORITHMS_HPP_

#include <algorithm>
#include <functional>
#include <iterator>
#include <ranges>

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

} /* namespace utils::ranges */

#endif /* COMPILER_UTILS_RANGES_ALGORITHMS_HPP_ */
