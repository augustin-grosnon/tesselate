#ifndef COMPILER_MEMORY_STRING_INTERNER_HPP_
#define COMPILER_MEMORY_STRING_INTERNER_HPP_

#include "Memory/Arena.hpp"
#include <cstddef>
#include <string_view>
#include <unordered_set>

class StringInterner final
{
    public:
        explicit StringInterner(Arena &arena) // TODO: move ctor to .cpp
            : arena_(arena)
            , table_(arena.resource())
        {}
        ~StringInterner() = default;

        StringInterner(const StringInterner &)                     = delete;
        auto operator=(const StringInterner &) -> StringInterner & = delete;
        StringInterner(StringInterner &&)                          = delete;
        auto operator=(StringInterner &&) -> StringInterner &      = delete;

        [[nodiscard]] auto intern(std::string_view sv) -> std::string_view;

        [[nodiscard]] auto size() const noexcept -> std::size_t;

    private:
        Arena &arena_;
        std::pmr::unordered_set<std::string_view> table_;
};

#endif  /* COMPILER_MEMORY_STRING_INTERNER_HPP_ */
