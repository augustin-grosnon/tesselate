#ifndef COMPILER_UTILS_RANGES_TRANSFORMS_HPP_
#define COMPILER_UTILS_RANGES_TRANSFORMS_HPP_

#include "Concepts.hpp"
#include <ranges>
#include <string_view>
#include <utility>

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

    inline constexpr auto keys =
        std::views::transform([]<PairLike P>(P &&pair) -> decltype(auto)
        {
            return std::get<0>(std::forward<P>(pair));
        });

    inline constexpr auto values =
        std::views::transform([]<PairLike P>(P &&pair) -> decltype(auto)
        {
            return std::get<1>(std::forward<P>(pair));
        });

    inline constexpr auto orElseNull =
        std::views::transform([](auto const &opt) -> decltype(auto)
            requires OptionalLike<decltype(opt)>
        {
            return opt.has_value() ? &*opt : nullptr;
        });

    inline constexpr auto asStringView =
        std::views::transform([](auto const &v) -> std::string_view
        {
            return std::string_view{v};
        });

} /* namespace utils::ranges */

#endif /* COMPILER_UTILS_RANGES_TRANSFORMS_HPP_ */
