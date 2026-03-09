#ifndef COMPILER_UTILS_RANGES_TRANSFORMS_HPP_
#define COMPILER_UTILS_RANGES_TRANSFORMS_HPP_

#include <ranges>

namespace utils::ranges
{

    inline constexpr auto deref =
        std::views::transform([](auto const &p) -> decltype(auto)
        {
            return *p;
        });

    inline constexpr auto addressOf =
        std::views::transform([](auto &v)
        -> auto {
            return &v;
        });

} /* namespace utils::ranges */

#endif /* COMPILER_UTILS_RANGES_TRANSFORMS_HPP_ */
