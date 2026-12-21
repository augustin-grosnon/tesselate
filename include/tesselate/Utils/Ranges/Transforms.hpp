#ifndef TESSELATE_UTILS_RANGES_TRANSFORMS_HPP
#define TESSELATE_UTILS_RANGES_TRANSFORMS_HPP

#include "tesselate/Utils/Ranges/Concepts.hpp"

#include <ranges>
#include <utility>

namespace utils::ranges

{

inline constexpr auto deref =
    std::views::transform([](auto const& p) -> decltype(auto) { return *p; });

template <typename T> [[nodiscard]] constexpr auto castTo()
{
    return std::views::transform([](auto&& v) -> T { return static_cast<T>(v); });
}

template <auto MemberPtrVal> [[nodiscard]] constexpr auto field()
{
    return std::views::transform([](auto&& obj) -> decltype(auto) {
        return std::forward<decltype(obj)>(obj).*MemberPtrVal;
    });
}

} // namespace utils::ranges

#endif // TESSELATE_UTILS_RANGES_TRANSFORMS_HPP
