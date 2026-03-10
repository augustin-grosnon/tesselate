#ifndef COMPILER_UTILS_RANGES_TRANSFORMS_HPP_
#define COMPILER_UTILS_RANGES_TRANSFORMS_HPP_

#include "Adaptors.hpp"
#include "Concepts.hpp"
#include <ranges>
#include <string_view>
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

    template<typename MemberPtr>
    [[nodiscard]] constexpr auto via(MemberPtr &&proj)
    {
        return std::views::transform(std::forward<MemberPtr>(proj));
    }

    template<auto MemberPtrVal>
    [[nodiscard]] constexpr auto field()
    {
        return std::views::transform([](auto &&obj) -> decltype(auto)
        {
            return std::forward<decltype(obj)>(obj).*MemberPtrVal;
        });
    }

    [[nodiscard]] constexpr auto withIndex()
    {
        return std::views::enumerate;
    }

    template<typename F>
    [[nodiscard]] constexpr auto transformWith(F &&fn)
    {
        return std::views::transform(std::forward<F>(fn));
    }

    inline constexpr auto unwrapOpt =
        makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r)
            -> auto requires RangeOfOptionals<std::remove_cvref_t<R>>
        {
            return std::forward<R>(r)
                | std::views::filter([](const auto &opt) noexcept -> bool { return opt.has_value(); })
                | std::views::transform([](auto &&opt) -> decltype(auto) { return *std::forward<decltype(opt)>(opt); });
        });

    inline constexpr auto flatten =
        makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r)
            -> auto requires RangeOfRanges<std::remove_cvref_t<R>>
        {
            return std::forward<R>(r) | std::views::join;
        });

    inline constexpr auto pairwise =
        makePipeAdaptor([]<std::ranges::viewable_range R>(R &&r)
        -> auto {
            return std::forward<R>(r) | std::views::pairwise;
        });

    template<typename T>
    [[nodiscard]] constexpr auto narrow()
    {
        return std::views::transform([](auto &&v) -> T
        {
            return static_cast<T>(std::forward<decltype(v)>(v));
        });
    }

    inline constexpr auto toStringView =
        std::views::transform([](const auto &v) -> std::string_view { return std::string_view{v}; });

} /* namespace utils::ranges */

#endif /* COMPILER_UTILS_RANGES_TRANSFORMS_HPP_ */
