#ifndef COMPILER_UTILS_STR_VIEWS_HPP_
#define COMPILER_UTILS_STR_VIEWS_HPP_

#include "Utils/Ranges/Adaptors.hpp"
#include <cstddef>
#include <iterator>
#include <ranges>
#include <string_view>

namespace utils::str
{
    // TODO: move all func impl to .cpp
    namespace detail
    {
        [[nodiscard]] constexpr auto chunkToStringView(auto &&chunk) noexcept -> std::string_view
        {
            auto first = std::ranges::begin(chunk);
            auto last  = std::ranges::end(chunk);
            if (first == last) { return {}; }
            return {std::to_address(first),
                    static_cast<std::size_t>(std::ranges::distance(first, last))};
        }
    } /* namespace detail */

    [[nodiscard]] inline auto splitView(std::string_view sv, char delim)
    {
        return sv
            | std::views::split(delim)
            | std::views::transform([](auto &&chunk) noexcept -> std::string_view
              {
                  return detail::chunkToStringView(std::forward<decltype(chunk)>(chunk));
              });
    }

    [[nodiscard]] inline auto splitView(std::string_view sv, std::string_view delim)
    {
        return sv
            | std::views::split(delim)
            | std::views::transform([](auto &&chunk) noexcept -> std::string_view
              {
                  return detail::chunkToStringView(std::forward<decltype(chunk)>(chunk));
              });
    }

    [[nodiscard]] inline auto lineView(std::string_view sv)
    {
        return splitView(sv, '\n');
    }

    [[nodiscard]] inline auto nonEmptySplitView(std::string_view sv, char delim)
    {
        return splitView(sv, delim)
            | std::views::filter([](std::string_view s) noexcept -> bool { return !s.empty(); });
    }

    [[nodiscard]] inline auto nonEmptyLineView(std::string_view sv)
    {
        return lineView(sv)
            | std::views::filter([](std::string_view s) noexcept -> bool { return !s.empty(); });
    }

    [[nodiscard]] constexpr auto splitOn(char delim)
    {
        return utils::ranges::makePipeAdaptor([delim](std::string_view sv)
        {
            return splitView(sv, delim);
        });
    }

    [[nodiscard]] constexpr auto splitOn(std::string_view delim)
    {
        return utils::ranges::makePipeAdaptor([delim](std::string_view sv)
        {
            return splitView(sv, delim);
        });
    }

    inline constexpr auto asLines =
        utils::ranges::makePipeAdaptor([](std::string_view sv)
        {
            return lineView(sv);
        });

} /* namespace utils::str */

// TODO: use accross the codebase and expand with more views as needed

#endif /* COMPILER_UTILS_STR_VIEWS_HPP_ */
