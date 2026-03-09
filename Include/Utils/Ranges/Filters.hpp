#ifndef COMPILER_UTILS_RANGES_FILTERS_HPP_
#define COMPILER_UTILS_RANGES_FILTERS_HPP_

#include "Concepts.hpp"
#include <ranges>

namespace utils::ranges
{

    inline constexpr auto nonNull =
        std::views::filter([]<typename T>(const T &p) -> bool
            requires PointerLike<T>
        {
            if constexpr (Pointer<T>)
            {
                return p != nullptr;
            }
            else
            {
                return p.get() != nullptr;
            }
        });

    inline constexpr auto nonZero =
        std::views::filter([](auto const &v) -> bool
        {
            return v != 0;
        });

    inline constexpr auto nonEmpty =
        std::views::filter([](auto const &v) -> bool
        {
            return !v.empty();
        });

} /* namespace utils::ranges */

#endif /* COMPILER_UTILS_RANGES_FILTERS_HPP_ */
