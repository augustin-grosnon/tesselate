#ifndef TESSELATE_UTILS_RANGES_FILTERS_HPP
#define TESSELATE_UTILS_RANGES_FILTERS_HPP

#include "tesselate/Utils/Ranges/Concepts.hpp"

#include <functional>
#include <ranges>
#include <string_view>

namespace utils::ranges

{

inline constexpr auto nonNull = std::views::filter(
    []<typename T>(const T& p) -> bool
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
    }
    );

inline constexpr auto nonEmptyStr =
    std::views::filter([](std::string_view sv) -> bool { return !sv.empty(); });

template <typename T> [[nodiscard]] constexpr auto ofType()
{
    return std::views::filter([](const auto& v) -> bool {
        return dynamic_cast<const T*>(&v) != nullptr;
    });
}

} // namespace utils::ranges

#endif // TESSELATE_UTILS_RANGES_FILTERS_HPP
