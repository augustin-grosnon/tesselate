#ifndef COMPILER_UTILS_RANGES_FILTERS_HPP_
#define COMPILER_UTILS_RANGES_FILTERS_HPP_

#include "Concepts.hpp"
#include <functional>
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

    template<typename Pred>
    [[nodiscard]] constexpr auto satisfying(Pred &&pred)
    {
        return std::views::filter(std::forward<Pred>(pred));
    }

    template<typename Pred>
    [[nodiscard]] constexpr auto where(Pred &&pred)
    {
        return std::views::filter(std::forward<Pred>(pred));
    }

    template<typename T>
    [[nodiscard]] constexpr auto ofType()
    {
        return std::views::filter([](const auto &v) -> bool
        {
            return dynamic_cast<const T *>(&v) != nullptr;
        });
    }

    template<auto MemberPtrVal, typename V>
    [[nodiscard]] constexpr auto whereField(V &&value)
    {
        return std::views::filter([val = std::forward<V>(value)](const auto &obj) -> bool
        {
            return obj.*MemberPtrVal == val;
        });
    }

    template<auto MethodPtrVal, typename V>
    [[nodiscard]] constexpr auto whereMethod(V &&value)
    {
        return std::views::filter([val = std::forward<V>(value)](auto &&obj) -> bool
        {
            return std::invoke(MethodPtrVal, std::forward<decltype(obj)>(obj)) == val;
        });
    }

    template<typename Proj, typename V>
    [[nodiscard]] constexpr auto whereProjection(Proj &&proj, V &&value)
    {
        return std::views::filter([p = std::forward<Proj>(proj), val = std::forward<V>(value)](const auto &obj) -> bool
        {
            return std::invoke(p, obj) == val;
        });
    }

    template<typename Proj, typename Pred>
    [[nodiscard]] constexpr auto onProjection(Proj &&proj, Pred &&pred)
    {
        return std::views::filter([p = std::forward<Proj>(proj), f = std::forward<Pred>(pred)](const auto &obj) -> bool
        {
            return std::invoke(f, std::invoke(p, obj));
        });
    }

} /* namespace utils::ranges */

#endif /* COMPILER_UTILS_RANGES_FILTERS_HPP_ */
