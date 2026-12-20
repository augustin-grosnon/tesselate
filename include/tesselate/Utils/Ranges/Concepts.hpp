#ifndef TESSELATE_UTILS_RANGES_CONCEPTS_HPP
#define TESSELATE_UTILS_RANGES_CONCEPTS_HPP

#include <concepts>
#include <cstddef>
#include <functional>
#include <ranges>
#include <string_view>
#include <type_traits>

namespace utils::ranges
{

template <typename T>
concept Pointer = std::is_pointer_v<std::remove_cvref_t<T>>;

template <typename T>
concept SmartPointer = requires(const T& v) {
    typename T::element_type;
    { v.get() } -> std::same_as<typename T::element_type*>;
};

template <typename T>
concept PointerLike = Pointer<T> || SmartPointer<T>;

template <typename T>
concept OptionalLike = requires(const T& v) {
    { v.has_value() } -> std::same_as<bool>;
    { *v };
};

template <typename T>
concept PairLike = requires(const T& v) {
    { std::get<0>(v) };
    { std::get<1>(v) };
} && std::tuple_size_v<std::remove_cvref_t<T>> == 2;

template <typename R>
concept PairRange = std::ranges::input_range<R> && PairLike<std::ranges::range_value_t<R>>;

template <typename T>
concept StrictEnum = std::is_enum_v<std::remove_cvref_t<T>>;

template <typename W>
concept WriterLike = requires(W& w, std::string_view sv, char c) {
    w.append(sv);
    w.append(c);
};

template <typename T>
concept Hashable = requires(const T& v) {
    { std::hash<std::remove_cvref_t<T>>{}(v) } -> std::convertible_to<std::size_t>;
};

} // namespace utils::ranges

#endif // TESSELATE_UTILS_RANGES_CONCEPTS_HPP
