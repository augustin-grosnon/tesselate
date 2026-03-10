#ifndef COMPILER_UTILS_META_TRAITS_HPP_
#define COMPILER_UTILS_META_TRAITS_HPP_

#include <concepts>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace utils::meta
{

    template<typename>
    inline constexpr bool always_false_v = false;

    template<typename T>
    struct type_identity { using type = T; };

    template<typename T>
    using type_identity_t = typename type_identity<T>::type;

    template<typename T, typename... Ts>
    inline constexpr bool is_one_of_v = (std::is_same_v<T, Ts> || ...);

    template<typename T, typename... Ts>
    concept OneOf = is_one_of_v<std::remove_cvref_t<T>, Ts...>;

    template<typename T>
    using element_type_t = std::remove_pointer_t<std::remove_cvref_t<T>>;

    template<typename T>
    using base_type_t = std::remove_cvref_t<T>;

    template<typename T, template<typename...> typename Tmpl>
    struct is_specialization_of : std::false_type {};

    template<template<typename...> typename Tmpl, typename... Args>
    struct is_specialization_of<Tmpl<Args...>, Tmpl> : std::true_type {};

    template<typename T, template<typename...> typename Tmpl>
    inline constexpr bool is_specialization_of_v = is_specialization_of<base_type_t<T>, Tmpl>::value;

    template<typename T, template<typename...> typename Tmpl>
    concept SpecializationOf = is_specialization_of_v<T, Tmpl>;

    template<typename... Ts>
    struct TypeList
    {
        static constexpr std::size_t size = sizeof...(Ts);
    };

    template<typename T>
    concept Trivial = std::is_trivially_copyable_v<T> && std::is_trivially_destructible_v<T>;

    template<typename T>
    concept NothrowMoveOrCopy = std::is_nothrow_move_constructible_v<T> || std::is_copy_constructible_v<T>;

    template<typename From, typename To>
    concept ExplicitlyConvertibleTo = requires(From &&from)
    {
        static_cast<To>(std::forward<From>(from));
    };

    template<typename T>
    concept Arithmetic = std::is_arithmetic_v<std::remove_cvref_t<T>>;

    template<typename T>
    concept Integral = std::is_integral_v<std::remove_cvref_t<T>>;

    template<typename T>
    concept SignedIntegral = Integral<T> && std::is_signed_v<std::remove_cvref_t<T>>;

    template<typename T>
    concept UnsignedIntegral = Integral<T> && !std::is_signed_v<std::remove_cvref_t<T>>;

    template<typename T>
    concept FloatingPoint = std::is_floating_point_v<std::remove_cvref_t<T>>;

    template<typename T>
    concept DefaultConstructible = std::is_default_constructible_v<std::remove_cvref_t<T>>;

    template<typename T>
    concept Copyable = std::is_copy_constructible_v<std::remove_cvref_t<T>> &&
                       std::is_copy_assignable_v<std::remove_cvref_t<T>>;

    template<typename T>
    concept Movable = std::is_move_constructible_v<std::remove_cvref_t<T>> &&
                      std::is_move_assignable_v<std::remove_cvref_t<T>>;

    template<typename T>
    concept RegularType = DefaultConstructible<T> && Copyable<T> && Movable<T> &&
                          std::equality_comparable<std::remove_cvref_t<T>>;

    template<std::size_t I, typename... Ts>
    struct nth_type;

    template<std::size_t I, typename T, typename... Ts>
    struct nth_type<I, T, Ts...> : nth_type<I - 1, Ts...> {};

    template<typename T, typename... Ts>
    struct nth_type<0, T, Ts...> { using type = T; };

    template<std::size_t I, typename... Ts>
    using nth_type_t = typename nth_type<I, Ts...>::type;

    template<typename T>
    concept Enum = std::is_enum_v<std::remove_cvref_t<T>>;

    template<typename T>
    concept ScopedEnum = Enum<T> && !std::is_convertible_v<std::remove_cvref_t<T>, int>;

} /* namespace utils::meta */

// TODO: use accross the codebase and expand with more traits as needed
// TODO: use in static_asserts

#endif /* COMPILER_UTILS_META_TRAITS_HPP_ */
