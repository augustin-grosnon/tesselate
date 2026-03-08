#ifndef COMPILER_MEMORY_STRING_INTERNER_HPP_
#define COMPILER_MEMORY_STRING_INTERNER_HPP_

#include "Memory/Arena.hpp"
#include <cstddef>
#include <string_view>
#include <unordered_set>

class StringInterner final
{
    public:
        explicit StringInterner(Arena &arena)
            : arena_(arena)
            , table_(arena.resource())
        {}
        ~StringInterner() = default;

        StringInterner(const StringInterner &) = delete;
        auto operator=(const StringInterner &) -> StringInterner & = delete;
        StringInterner(StringInterner &&) = delete;
        auto operator=(StringInterner &&) -> StringInterner & = delete;

        [[nodiscard]] auto intern(std::string_view sv) -> std::string_view // TODO: move `intern` and `size` to .cpp
        {
            const auto it = table_.find(sv);
            if (it != table_.end())
            {
                return *it;
            }
            const std::string_view stored = arena_.copyStr(sv);
            table_.insert(stored);
            return stored;
        }

        [[nodiscard]] auto size() const noexcept -> size_t
        {
            return table_.size();
        }

    private:
        Arena &arena_;
        std::pmr::unordered_set<std::string_view> table_;
};

// TODO: use anywhere useful

#endif  /* COMPILER_MEMORY_STRING_INTERNER_HPP_ */
