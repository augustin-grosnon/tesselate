#ifndef COMPILER_UTILS_RANGES_CONCEPTS_HPP_
#define COMPILER_UTILS_RANGES_CONCEPTS_HPP_

#include <concepts>
#include <cstddef>
#include <format>
#include <functional>
#include <iterator>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>

namespace utils::ranges
{
    template<typename T>
    concept Pointer =
        std::is_pointer_v<std::remove_cvref_t<T>>;

    template<typename T>
    concept SmartPointer =
    requires(const T &v)
    {
        typename T::element_type;
        { v.get() } -> std::same_as<typename T::element_type*>;
    };

    template<typename T>
    concept PointerLike =
        Pointer<T> || SmartPointer<T>;

    template<typename T>
    concept NullablePointer = PointerLike<T> && requires(const T &v)
    {
        { v == nullptr } -> std::same_as<bool>;
    };

    template<typename T>
    concept OptionalLike =
    requires(const T &v)
    {
        { v.has_value() } -> std::same_as<bool>;
        { *v };
    };

    template<typename T>
    concept PairLike =
    requires(const T &v)
    {
        { std::get<0>(v) };
        { std::get<1>(v) };
    } && std::tuple_size_v<std::remove_cvref_t<T>> == 2;

    template<typename R>
    concept PairRange =
        std::ranges::input_range<R> &&
        PairLike<std::ranges::range_value_t<R>>;

    template<typename R, typename T>
    concept RangeOf =
        std::ranges::input_range<R> &&
        std::same_as<std::ranges::range_value_t<R>, T>;

    template<typename R, typename T>
    concept RangeOfCompatible =
        std::ranges::input_range<R> &&
        std::convertible_to<std::ranges::range_value_t<R>, T>;

    template<typename R>
    concept RangeOfPointers =
        std::ranges::input_range<R> &&
        NullablePointer<std::ranges::range_value_t<R>>;

    template<typename C>
    concept Container =
        std::ranges::forward_range<C> &&
        requires(C &c)
        {
            c.size();
            c.empty();
            typename C::value_type;
        };

    template<typename C, typename V>
    concept ContainerOf =
        Container<C> &&
        std::same_as<typename std::remove_cvref_t<C>::value_type, V>;

    template<typename I>
    concept ForwardIteratorOf = std::forward_iterator<I>;

    template<typename T>
    concept StrictEnum = std::is_enum_v<std::remove_cvref_t<T>>;

    template<typename T>
    concept StringLike =
        std::convertible_to<T, std::string_view> ||
        std::same_as<std::remove_cvref_t<T>, std::string>;

    template<typename T>
    concept Formattable = requires(const T &v, std::format_context ctx)
    {
        std::formatter<std::remove_cvref_t<T>>{};
    };

    template<typename W>
    concept WriterLike = requires(W &w, std::string_view sv, char c)
    {
        w.append(sv);
        w.append(c);
    };

    template<typename W>
    concept IntWriterLike = WriterLike<W> && requires(W &w, std::size_t n)
    {
        w.appendInt(n);
    };

    template<typename T>
    concept Hashable = requires(const T &v)
    {
        { std::hash<std::remove_cvref_t<T>>{}(v) } -> std::convertible_to<std::size_t>;
    };

    template<typename T, typename U>
    concept SameBaseType = std::same_as<std::remove_cvref_t<T>, std::remove_cvref_t<U>>;

    template<typename F, typename R, typename... Args>
    concept InvocableReturning = std::invocable<F, Args...> &&
            std::same_as<std::invoke_result_t<F, Args...>, R>;

    template<typename F, typename T>
    concept PredicateFor = std::predicate<F, T>;

    template<typename F, typename T>
    concept ProjectionFor = std::invocable<F, T> &&
        !std::same_as<std::invoke_result_t<F, T>, void>;

    template<typename F, typename T, typename R>
    concept ProjectionReturning = ProjectionFor<F, T> &&
        std::same_as<std::invoke_result_t<F, T>, R>;

    template<typename R, typename Pred>
    concept FilterableRange =
        std::ranges::input_range<R> &&
        std::predicate<Pred, std::ranges::range_reference_t<R>>;

    template<typename R, typename Proj>
    concept ProjectableRange =
        std::ranges::input_range<R> &&
        std::invocable<Proj, std::ranges::range_reference_t<R>>;

    template<typename R>
    concept SizedRange = std::ranges::sized_range<R>;

    template<typename R>
    concept ContiguousRange = std::ranges::contiguous_range<R>;

    template<typename R>
    concept BidirectionalRange = std::ranges::bidirectional_range<R>;

    template<typename R>
    concept RangeOfRanges =
        std::ranges::input_range<R> &&
        std::ranges::input_range<std::ranges::range_value_t<R>>;

    template<typename C>
    concept AssignableContainer =
        Container<C> &&
        requires(C &c, typename C::value_type v)
        {
            c.push_back(std::move(v));
        };

    template<typename C>
    concept InsertableContainer =
        Container<C> &&
        requires(C &c, typename C::value_type v)
        {
            c.insert(c.end(), std::move(v));
        };

    template<typename Opt, typename T>
    concept OptionalOf =
        OptionalLike<Opt> &&
        std::same_as<std::remove_cvref_t<decltype(*std::declval<Opt>())>, T>;

    template<typename R>
    concept RangeOfOptionals =
        std::ranges::input_range<R> &&
        OptionalLike<std::ranges::range_value_t<R>>;

    template<typename F, typename T, typename U>
    concept BinaryInvocable = std::invocable<F, T, U>;

    template<typename F, typename T>
    concept UnaryInvocable = std::invocable<F, T>;

    template<typename T>
    concept Numeric = std::is_arithmetic_v<std::remove_cvref_t<T>>;

    template<typename R>
    concept NumericRange =
        std::ranges::input_range<R> &&
        Numeric<std::ranges::range_value_t<R>>;

} /* namespace utils::ranges */

// TODO: use accross the codebase and expand with more concepts as needed
// TODO: use in static_asserts

#endif /* COMPILER_UTILS_RANGES_CONCEPTS_HPP_ */
