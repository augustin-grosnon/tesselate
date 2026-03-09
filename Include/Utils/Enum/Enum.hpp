#ifndef COMPILER_UTILS_ENUM_ENUM_HPP_
#define COMPILER_UTILS_ENUM_ENUM_HPP_

#include "Utils/Ranges/Concepts.hpp"
#include <array>
#include <concepts>
#include <cstddef>
#include <string_view>
#include <type_traits>
#include <utility>

// TODO: fix and use

namespace utils::enums
{

    template<ranges::StrictEnum E>
    concept NamedEnum = requires(E e)
    {
        { enumName(e) } -> std::same_as<std::string_view>;
    };

    template<ranges::StrictEnum E>
        requires NamedEnum<E>
    [[nodiscard]] constexpr auto name(E value) noexcept -> std::string_view
    {
        return enumName(value);
    }

    template<ranges::StrictEnum E, E First, E Last>
    [[nodiscard]] consteval auto makeEnumValues()
    {
        constexpr auto kFirst = static_cast<std::size_t>(std::to_underlying(First));
        constexpr auto kLast  = static_cast<std::size_t>(std::to_underlying(Last));
        static_assert(kLast >= kFirst, "Last enum value must be >= First");
        constexpr std::size_t kCount = kLast - kFirst + 1;
        std::array<E, kCount> arr{};
        for (std::size_t i = 0; i < kCount; ++i)
        {
            arr[i] = static_cast<E>(kFirst + i);
        }
        return arr;
    }

    template<ranges::StrictEnum E, std::size_t N>
    struct ArrayNameTraits
    {
        std::array<std::string_view, N> names;

        [[nodiscard]] constexpr auto operator()(E value) const noexcept -> std::string_view
        {
            const auto idx = static_cast<std::size_t>(std::to_underlying(value));
            return (idx < N) ? names[idx] : names[N - 1];
        }
    };

    template<ranges::StrictEnum E, std::size_t N>
    [[nodiscard]] constexpr auto makeArrayTraits(std::array<std::string_view, N> names) noexcept
        -> ArrayNameTraits<E, N>
    {
        return ArrayNameTraits<E, N>{names};
    }

    template<NamedEnum E, E First, E Last>
    [[nodiscard]] consteval auto allNames()
    {
        constexpr auto values = makeEnumValues<E, First, Last>();
        constexpr std::size_t N = values.size();
        std::array<std::string_view, N> names{};
        for (std::size_t i = 0; i < N; ++i)
        {
            names[i] = enumName(values[i]);
        }
        return names;
    }

} /* namespace utils::enums */

#endif /* COMPILER_UTILS_ENUM_ENUM_HPP_ */
