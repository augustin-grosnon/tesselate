#ifndef COMPILER_UTILS_RANGES_TRANSFORMS_HPP_
#define COMPILER_UTILS_RANGES_TRANSFORMS_HPP_

#include "Adaptors.hpp"
#include "Concepts.hpp"
#include <ranges>
#include <type_traits>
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

    inline constexpr auto orElseNull =
        std::views::transform([](auto const &opt) -> decltype(auto)
            requires OptionalLike<decltype(opt)>
        {
            return opt.has_value() ? &*opt : nullptr;
        });

    inline constexpr auto asConst =
        std::views::transform([](auto &v) -> const auto &
        {
            return v;
        });

    template<typename T>
    [[nodiscard]] constexpr auto castTo()
    {
        return std::views::transform([](auto &&v) -> T
        {
            return static_cast<T>(v);
        });
    }

    template<auto MemberPtrVal>
    [[nodiscard]] constexpr auto field()
    {
        return std::views::transform([](auto &&obj) -> decltype(auto)
        {
            return std::forward<decltype(obj)>(obj).*MemberPtrVal;
        });
    }

    inline constexpr auto unwrapOpt =
        makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r)
            -> auto requires RangeOfOptionals<std::remove_cvref_t<R>>
        {
            return std::forward<R>(r)
                | std::views::filter([](const auto &opt) noexcept -> bool { return opt.has_value(); })
                | std::views::transform([](auto &&opt) -> decltype(auto) { return *std::forward<decltype(opt)>(opt); });
        });

} /* namespace utils::ranges */

// TODO: use accross the codebase and expand with more transforms as needed

#endif /* COMPILER_UTILS_RANGES_TRANSFORMS_HPP_ */
