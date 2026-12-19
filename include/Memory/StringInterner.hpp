#ifndef MEMORY_STRINGINTERNER_HPP
#define MEMORY_STRINGINTERNER_HPP

#include "Memory/Arena.hpp"

#include <cstddef>
#include <string_view>
#include <unordered_set>

class StringInterner final
{
public:

    explicit StringInterner(Arena& arena);
    ~StringInterner() = default;
    StringInterner(const StringInterner&) = delete;
    auto operator=(const StringInterner&) -> StringInterner& = delete;
    StringInterner(StringInterner&&) = delete;
    auto operator=(StringInterner&&) -> StringInterner& = delete;

    [[nodiscard]] auto intern(std::string_view sv) -> std::string_view;

    [[nodiscard]] auto size() const noexcept -> std::size_t;

private:

    Arena& arena_;
    std::pmr::unordered_set<std::string_view> table_;
};

#endif // MEMORY_STRINGINTERNER_HPP
