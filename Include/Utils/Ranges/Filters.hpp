#ifndef COMPILER_UTILS_RANGES_FILTERS_HPP_
#define COMPILER_UTILS_RANGES_FILTERS_HPP_

#include "Concepts.hpp"
#include <optional>
#include <ranges>
#include <string_view>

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

    inline constexpr auto nonEmptyStr =
        std::views::filter([](std::string_view sv) -> bool
        {
            return !sv.empty();
        });

    inline constexpr auto hasValue =
        std::views::filter([](const auto &opt) -> bool
            requires OptionalLike<decltype(opt)>
        {
            return opt.has_value();
        });

    template<typename T>
    [[nodiscard]] constexpr auto ofType()
    {
        return std::views::filter([](const auto &v) -> bool
        {
            return dynamic_cast<const T *>(&v) != nullptr;
        });
    }

} /* namespace utils::ranges */

#endif /* COMPILER_UTILS_RANGES_FILTERS_HPP_ */
