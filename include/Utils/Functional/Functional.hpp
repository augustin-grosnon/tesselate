#ifndef COMPILER_UTILS_FUNCTIONAL_FUNCTIONAL_HPP_
#define COMPILER_UTILS_FUNCTIONAL_FUNCTIONAL_HPP_

#include <concepts>
#include <functional>
#include <type_traits>
#include <utility>

namespace utils::functional
{
    template<typename Pred>
    [[nodiscard]] constexpr auto negate(Pred &&pred)
    {
        return [p = std::forward<Pred>(pred)](auto &&...args) mutable
            noexcept(noexcept(!std::invoke(p, std::forward<decltype(args)>(args)...))) -> bool
        {
            return !std::invoke(p, std::forward<decltype(args)>(args)...);
        };
    }

    template<typename Proj, typename Pred>
    [[nodiscard]] constexpr auto on(Proj &&proj, Pred &&pred)
    {
        return [p = std::forward<Proj>(proj), f = std::forward<Pred>(pred)](auto &&v) mutable
            noexcept(noexcept(std::invoke(f, std::invoke(p, std::forward<decltype(v)>(v))))) -> bool
        {
            return std::invoke(f, std::invoke(p, std::forward<decltype(v)>(v)));
        };
    }

    template<typename F, typename G>
    [[nodiscard]] constexpr auto compose(F &&f, G &&g)
    {
        return [fFn = std::forward<F>(f), gFn = std::forward<G>(g)](auto &&...args) mutable
            noexcept(noexcept(std::invoke(fFn, std::invoke(gFn, std::forward<decltype(args)>(args)...))))
            -> decltype(auto)
        {
            return std::invoke(fFn, std::invoke(gFn, std::forward<decltype(args)>(args)...));
        };
    }

    template<typename F, typename G>
    [[nodiscard]] constexpr auto andThen(F &&f, G &&g)
    {
        return [fFn = std::forward<F>(f), gFn = std::forward<G>(g)](auto &&...args) mutable -> bool
        {
            return std::invoke(fFn, std::forward<decltype(args)>(args)...) &&
                   std::invoke(gFn, std::forward<decltype(args)>(args)...);
        };
    }

    template<typename F, typename G>
    [[nodiscard]] constexpr auto orElse(F &&f, G &&g)
    {
        return [fFn = std::forward<F>(f), gFn = std::forward<G>(g)](auto &&...args) mutable -> bool
        {
            return std::invoke(fFn, std::forward<decltype(args)>(args)...) ||
                   std::invoke(gFn, std::forward<decltype(args)>(args)...);
        };
    }

    struct identity_fn
    {
        template<typename T>
        [[nodiscard]] constexpr auto operator()(T &&v) const noexcept -> T &&
        {
            return std::forward<T>(v);
        }
    };

    inline constexpr identity_fn identity{};

    template<bool V>
    struct constant_pred
    {
        template<typename... Args>
        [[nodiscard]] constexpr auto operator()(Args &&... /*unused*/) const noexcept -> bool { return V; }
    };

    inline constexpr constant_pred<true>  alwaysTrue{};
    inline constexpr constant_pred<false> alwaysFalse{};

    template<typename T>
    struct always_return
    {
        T value;

        template<typename... Args>
        [[nodiscard]] constexpr auto operator()(Args &&... /*unused*/) const noexcept -> const T &
        {
            return value;
        }
    };

    template<auto MemberPtr>
    [[nodiscard]] constexpr auto field()
    {
        return [](auto &&obj) noexcept -> decltype(auto)
        {
            return std::forward<decltype(obj)>(obj).*MemberPtr;
        };
    }

    template<typename MemberFn>
    [[nodiscard]] constexpr auto method(MemberFn &&fn)
    {
        return [fn = std::forward<MemberFn>(fn)](auto &&obj) -> decltype(auto)
        {
            return std::invoke(fn, std::forward<decltype(obj)>(obj));
        };
    }

    template<std::invocable F>
    struct [[nodiscard]] ScopeGuard
    {
        explicit ScopeGuard(F fn) : fn_(std::move(fn)) {}

        ScopeGuard(const ScopeGuard &)                     = delete;
        auto operator=(const ScopeGuard &) -> ScopeGuard & = delete;
        ScopeGuard(ScopeGuard &&other) noexcept
            : fn_(std::move(other.fn_)), active_(std::exchange(other.active_, false))
        {}
        auto operator=(ScopeGuard &&) -> ScopeGuard &       = delete;

        ~ScopeGuard() noexcept(std::is_nothrow_invocable_v<F>)
        {
            if (active_) { std::invoke(fn_); }
        }

        void dismiss() noexcept { active_ = false; }

    private:
        F    fn_;
        bool active_ = true;
    };

    template<std::invocable F>
    [[nodiscard]] auto scopeExit(F &&fn) -> ScopeGuard<std::decay_t<F>>
    {
        return ScopeGuard<std::decay_t<F>>{std::forward<F>(fn)};
    }

    template<typename... Fs>
    struct overload : Fs...
    {
        using Fs::operator()...;
    };

    template<typename... Fs>
    overload(Fs...) -> overload<Fs...>;

    template<typename T>
    [[nodiscard]] constexpr auto pipe(T &&val) -> T &&
    {
        return std::forward<T>(val);
    }

    template<typename T, typename F, typename... Rest>
    [[nodiscard]] constexpr auto pipe(T &&val, F &&fn, Rest &&...rest) -> decltype(auto)
    {
        return pipe(std::invoke(std::forward<F>(fn), std::forward<T>(val)),
                    std::forward<Rest>(rest)...);
    }

    template<typename F>
    [[nodiscard]] constexpr auto flip(F &&fn)
    {
        return [fn = std::forward<F>(fn)](auto &&a, auto &&b) mutable -> decltype(auto)
        {
            return std::invoke(fn,
                               std::forward<decltype(b)>(b),
                               std::forward<decltype(a)>(a));
        };
    }

    template<typename F, typename... Args>
    [[nodiscard]] constexpr auto partial(F &&fn, Args &&...args)
    {
        return std::bind_front(std::forward<F>(fn), std::forward<Args>(args)...);
    }

    template<typename F, typename... Args>
    [[nodiscard]] constexpr auto partialBack(F &&fn, Args &&...args)
    {
        return std::bind_back(std::forward<F>(fn), std::forward<Args>(args)...);
    }

    template<typename T, typename F>
        requires std::invocable<F, T &>
    [[nodiscard]] constexpr auto tap(T &&val, F &&fn) -> T &&
    {
        std::invoke(std::forward<F>(fn), val);
        return std::forward<T>(val);
    }

} /* namespace utils::functional */

#endif /* COMPILER_UTILS_FUNCTIONAL_FUNCTIONAL_HPP_ */
