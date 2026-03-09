#ifndef COMPILER_UTILS_RANGES_CONCEPTS_HPP_
#define COMPILER_UTILS_RANGES_CONCEPTS_HPP_

#include <concepts>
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
} /* namespace utils::ranges */

#endif /* COMPILER_UTILS_RANGES_CONCEPTS_HPP_ */
