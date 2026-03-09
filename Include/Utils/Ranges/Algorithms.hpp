#ifndef COMPILER_UTILS_RANGES_ALGORITHMS_HPP_
#define COMPILER_UTILS_RANGES_ALGORITHMS_HPP_

#include <iterator>
#include <ranges>

namespace utils::ranges
{

    template<std::ranges::range R>
    constexpr auto empty(R &&r) -> bool
    {
        return std::ranges::begin(r) == std::ranges::end(r);
    }

    template<std::ranges::range R>
    constexpr auto size(R &&r)
    {
        return std::ranges::distance(r);
    }
} /* namespace utils::ranges */

#endif /* COMPILER_UTILS_RANGES_ALGORITHMS_HPP_ */
