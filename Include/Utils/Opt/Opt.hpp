#ifndef COMPILER_UTILS_OPT_OPT_HPP_
#define COMPILER_UTILS_OPT_OPT_HPP_

#include <concepts>
#include <functional>
#include <optional>
#include <ranges>
#include <type_traits>
#include <utility>

namespace utils::opt
{
    template<typename T, typename F>
        requires std::invocable<F, T &> && (!std::is_void_v<std::invoke_result_t<F, T &>>)
    [[nodiscard]] constexpr auto transform(std::optional<T> opt, F &&fn)
        -> std::optional<std::decay_t<std::invoke_result_t<F, T &>>>
    {
        if (!opt.has_value()) { return std::nullopt; }
        return std::invoke(std::forward<F>(fn), *opt);
    }

    template<typename T, typename F>
        requires std::predicate<F, const T &>
    [[nodiscard]] constexpr auto filter(std::optional<T> opt, F &&pred) -> std::optional<T>
    {
        if (opt.has_value() && std::invoke(std::forward<F>(pred), *opt)) { return opt; }
        return std::nullopt;
    }

    template<typename T, typename F>
        requires std::invocable<F, T &>
    [[nodiscard]] constexpr auto flatMap(std::optional<T> opt, F &&fn)
        -> std::invoke_result_t<F, T &>
    {
        using result_t = std::invoke_result_t<F, T &>;
        if (!opt.has_value()) { return result_t{std::nullopt}; }
        return std::invoke(std::forward<F>(fn), *opt);
    }

    template<typename T>
    [[nodiscard]] constexpr auto orElse(std::optional<T> opt, T fallback) -> T
    {
        return opt.has_value() ? std::move(*opt) : std::move(fallback);
    }

    template<typename T, std::invocable Fallback>
        requires std::same_as<std::invoke_result_t<Fallback>, T>
    [[nodiscard]] constexpr auto orElseWith(std::optional<T> opt, Fallback &&fn) -> T
    {
        return opt.has_value() ? std::move(*opt) : std::invoke(std::forward<Fallback>(fn));
    }

    template<typename T, typename IfSome, typename IfNone>
        requires std::invocable<IfSome, T &> && std::invocable<IfNone>
    [[nodiscard]] constexpr auto match(std::optional<T> &opt, IfSome &&ifSome, IfNone &&ifNone)
        -> std::common_type_t<std::invoke_result_t<IfSome, T &>, std::invoke_result_t<IfNone>>
    {
        if (opt.has_value()) { return std::invoke(std::forward<IfSome>(ifSome), *opt); }
        return std::invoke(std::forward<IfNone>(ifNone));
    }

    template<typename T>
    [[nodiscard]] constexpr auto toRange(std::optional<T> &opt)
        -> std::ranges::subrange<T *, T *>
    {
        if (opt.has_value()) { return {&*opt, &*opt + 1}; }
        return {nullptr, nullptr};
    }

    template<typename T>
    [[nodiscard]] constexpr auto toRange(const std::optional<T> &opt)
        -> std::ranges::subrange<const T *, const T *>
    {
        if (opt.has_value()) { return {&*opt, &*opt + 1}; }
        return {nullptr, nullptr};
    }

    template<typename T>
    auto toRange(std::optional<T> &&opt) -> std::ranges::subrange<T *, T *> = delete;

    template<typename T, typename F>
        requires std::invocable<F, const T &>
    constexpr void ifPresent(const std::optional<T> &opt, F &&fn)
    {
        if (opt.has_value()) { std::invoke(std::forward<F>(fn), *opt); }
    }

    template<typename T, typename F>
        requires std::invocable<F, T &>
    constexpr void ifPresent(std::optional<T> &opt, F &&fn)
    {
        if (opt.has_value()) { std::invoke(std::forward<F>(fn), *opt); }
    }

    template<typename T>
    [[nodiscard]] constexpr auto valueOrDefault(std::optional<T> opt) -> T
    {
        return opt.has_value() ? std::move(*opt) : T{};
    }

    template<typename T, typename F>
        requires std::invocable<F, T &> && std::is_void_v<std::invoke_result_t<F, T &>>
    constexpr auto andThen(std::optional<T> &opt, F &&fn) -> std::optional<T> &
    {
        if (opt.has_value()) { std::invoke(std::forward<F>(fn), *opt); }
        return opt;
    }

    template<typename T>
    [[nodiscard]] constexpr auto flatten(std::optional<std::optional<T>> opt) -> std::optional<T>
    {
        if (!opt.has_value() || !opt->has_value()) { return std::nullopt; }
        return std::move(**opt);
    }

} /* namespace utils::opt */

// TODO: use accross the codebase and expand with more combinators as needed

#endif /* COMPILER_UTILS_OPT_OPT_HPP_ */
