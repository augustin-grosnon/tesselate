#ifndef COMPILER_UTILS_RANGES_GENERATORS_HPP_
#define COMPILER_UTILS_RANGES_GENERATORS_HPP_

#include "Utils/Ranges/Adaptors.hpp"
#include <cstddef>
#include <ranges>
#include <utility>

namespace utils::ranges
{

    template<typename T>
    [[nodiscard]] constexpr auto single(T &&value)
    {
        return std::views::single(std::forward<T>(value));
    }

    template<typename T>
    [[nodiscard]] constexpr auto repeat(T &&value)
    {
        return std::views::repeat(std::forward<T>(value));
    }

    template<typename T>
    [[nodiscard]] constexpr auto repeatN(T &&value, std::ptrdiff_t n)
    {
        return std::views::repeat(std::forward<T>(value), n);
    }

    template<typename T>
    [[nodiscard]] constexpr auto iota(T first, T last)
    {
        return std::views::iota(first, last);
    }

    template<typename T>
    [[nodiscard]] constexpr auto iota(T count)
    {
        return std::views::iota(T{0}, count);
    }

    template<std::ranges::range R1, std::ranges::range R2>
    [[nodiscard]] constexpr auto zip(R1 &&r1, R2 &&r2)
    {
        return std::views::zip(std::forward<R1>(r1), std::forward<R2>(r2));
    }

    template<std::ranges::range... Rs>
    [[nodiscard]] constexpr auto zipAll(Rs &&...rs)
    {
        return std::views::zip(std::forward<Rs>(rs)...);
    }

    template<std::ranges::range R1, std::ranges::range R2>
    [[nodiscard]] constexpr auto cartesian(R1 &&r1, R2 &&r2)
    {
        return std::views::cartesian_product(std::forward<R1>(r1), std::forward<R2>(r2));
    }

    template<std::ranges::range R>
    [[nodiscard]] constexpr auto enumerate(R &&r)
    {
        return std::views::enumerate(std::forward<R>(r));
    }

    inline constexpr auto chunkBy = []<std::ranges::viewable_range R>(R &&r, std::ptrdiff_t n)
    {
        return std::forward<R>(r) | std::views::chunk(n);
    };

    inline constexpr auto slideBy = []<std::ranges::viewable_range R>(R &&r, std::ptrdiff_t n)
    {
        return std::forward<R>(r) | std::views::slide(n);
    };

    inline constexpr auto strideBy = []<std::ranges::viewable_range R>(R &&r, std::ptrdiff_t n)
    {
        return std::forward<R>(r) | std::views::stride(n);
    };

    template<std::ranges::range R>
    [[nodiscard]] constexpr auto reverse(R &&r)
    {
        return std::forward<R>(r) | std::views::reverse;
    }

    template<std::ranges::range R>
    [[nodiscard]] constexpr auto takeFirst(R &&r, std::ptrdiff_t n)
    {
        return std::forward<R>(r) | std::views::take(n);
    }

    template<std::ranges::range R>
    [[nodiscard]] constexpr auto dropFirst(R &&r, std::ptrdiff_t n)
    {
        return std::forward<R>(r) | std::views::drop(n);
    }

    [[nodiscard]] constexpr auto chunk(std::ptrdiff_t n)
    {
        return makePipeAdaptor([n]<std::ranges::viewable_range R>(R &&r)
        {
            return std::forward<R>(r) | std::views::chunk(n);
        });
    }

    [[nodiscard]] constexpr auto slide(std::ptrdiff_t n)
    {
        return makePipeAdaptor([n]<std::ranges::viewable_range R>(R &&r)
        {
            return std::forward<R>(r) | std::views::slide(n);
        });
    }

    [[nodiscard]] constexpr auto stride(std::ptrdiff_t n)
    {
        return makePipeAdaptor([n]<std::ranges::viewable_range R>(R &&r)
        {
            return std::forward<R>(r) | std::views::stride(n);
        });
    }

    [[nodiscard]] constexpr auto take(std::ptrdiff_t n)
    {
        return makePipeAdaptor([n]<std::ranges::viewable_range R>(R &&r)
        {
            return std::forward<R>(r) | std::views::take(n);
        });
    }

    [[nodiscard]] constexpr auto drop(std::ptrdiff_t n)
    {
        return makePipeAdaptor([n]<std::ranges::viewable_range R>(R &&r)
        {
            return std::forward<R>(r) | std::views::drop(n);
        });
    }

} /* namespace utils::ranges */

#endif /* COMPILER_UTILS_RANGES_GENERATORS_HPP_ */
