#ifndef COMPILER_UTILS_RANGES_ADAPTORS_HPP_
#define COMPILER_UTILS_RANGES_ADAPTORS_HPP_

#include <ranges>
#include <type_traits>
#include <utility>

namespace utils::ranges
{

    template<typename Fn>
    struct PipeAdaptor : std::ranges::range_adaptor_closure<PipeAdaptor<Fn>>
    {
        Fn fn;

        explicit constexpr PipeAdaptor(Fn fn_) : fn(std::move(fn_)) {}

        template<std::ranges::viewable_range R>
        [[nodiscard]] constexpr auto operator()(R &&r) const
            noexcept(noexcept(fn(std::declval<R>())))
            -> decltype(fn(std::forward<R>(r)))
        {
            return fn(std::forward<R>(r));
        }
    };

    template<typename Fn>
    PipeAdaptor(Fn) -> PipeAdaptor<Fn>;

    template<typename Fn>
    [[nodiscard]] constexpr auto makePipeAdaptor(Fn &&fn) -> PipeAdaptor<std::decay_t<Fn>>
    {
        return PipeAdaptor<std::decay_t<Fn>>{std::forward<Fn>(fn)};
    }

} /* namespace utils::ranges */

#endif /* COMPILER_UTILS_RANGES_ADAPTORS_HPP_ */
